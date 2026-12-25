#include "Space/PFSpaceSubsystem.h"
#include "Core/PFText.h"
#include "Space/PFSpaceBuildables.h"
#include "Space/PFLandedCapsule.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Camera/PlayerCameraManager.h"
#include "Machines/PFDrillModule.h"
#include "Machines/PFBuildables.h"
#include "Content/PFCodex.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "Core/PFBalance.h"
#include "FGBuildableSubsystem.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGBuildableConveyorAttachment.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Resources/FGResourceDescriptor.h"
#include "Resources/FGResourceNode.h"
#include "Resources/FGResourceDeposit.h"
#include "FGCharacterPlayer.h"
#include "FGHealthComponent.h"
#include "FGInventoryComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGChatManager.h"
#include "FGRecipeManager.h"
#include "FGCrate.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "Subsystem/SubsystemActorManager.h"

TMap<TWeakObjectPtr<const AFGBuildableFactory>, FPFLaserInfo> APFSpaceSubsystem::LaserInfos;

namespace
{
	/** Accès à la fonction protégée qui recalcule la durée d'un cycle d'extraction (après un changement de mExtractCycleTime). */
	struct FPFExtractorAccess : public AFGBuildableResourceExtractor
	{
		static void Recalculate(AFGBuildableResourceExtractor* Extractor)
		{
			(Extractor->*(&FPFExtractorAccess::OnRep_CurrentPotential))();
		}
	};

	constexpr float UpdateInterval = 0.5f;

	bool IsMagneticBelt(const AActor* Actor)
	{
		if (!Actor || !Actor->IsA<AFGBuildableConveyorBase>()) { return false; }
		// Une réponse par classe : le nom n'est lu qu'une fois, pas pour chaque tapis de la carte.
		static TMap<TWeakObjectPtr<const UClass>, bool> Known;
		const TWeakObjectPtr<const UClass> Class(Actor->GetClass());
		if (const bool* Found = Known.Find(Class)) { return *Found; }
		return Known.Add(Class, Actor->GetClass()->GetName().Contains(TEXT("ConvoyeurMagnetique")));
	}

	/** Ce qui peut recevoir de l'antimatière sans exploser : convoyeur magnétique, piège, machine. */
	bool IsSafeAntimatterReceiver(const AActor* Actor)
	{
		return IsMagneticBelt(Actor) || (Actor && (Actor->IsA<APFMagneticTrap>() || Actor->IsA<AFGBuildableManufacturer>()));
	}

	/** Vrai si une sortie tapis de ce bâtiment donne sur autre chose qu'un récepteur sûr. */
	bool HasUnsafeOutput(const AActor* Building)
	{
		TArray<UFGFactoryConnectionComponent*> Connections;
		Building->GetComponents<UFGFactoryConnectionComponent>(Connections);
		for (const UFGFactoryConnectionComponent* Connection : Connections)
		{
			if (!Connection || Connection->GetDirection() != EFactoryConnectionDirection::FCD_OUTPUT || !Connection->IsConnected()) { continue; }
			const UFGFactoryConnectionComponent* Other = Connection->GetConnection();
			if (Other && !IsSafeAntimatterReceiver(Other->GetOwner())) { return true; }
		}
		return false;
	}

	/** Retire toute l'antimatière d'un inventaire ; renvoie la quantité retirée. */
	int32 RemoveAntimatter(UFGInventoryComponent* Inventory)
	{
		if (!Inventory || Inventory->GetSizeLinear() <= 0) { return 0; }   // inventaire pas encore créé (voir PFSitesSubsystem)
		const TSubclassOf<UFGItemDescriptor> Antimatter = UPFDesc_Antimatiere::StaticClass();
		const int32 Count = Inventory->GetNumItems(Antimatter);
		if (Count > 0) { Inventory->Remove(Antimatter, Count); }
		return Count;
	}

	TSubclassOf<UFGItemDescriptor> LoadGameItem(const TCHAR* Path)
	{
		return LoadClass<UFGItemDescriptor>(nullptr, Path);
	}
}

APFSpaceSubsystem::APFSpaceSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer;
}

APFSpaceSubsystem* APFSpaceSubsystem::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
	return Manager ? Manager->GetSubsystemActor<APFSpaceSubsystem>() : nullptr;
}

void APFSpaceSubsystem::BeginPlay()
{
	Super::BeginPlay();
	LaserInfos.Reset();
	if (!HasAuthority()) { return; }
	StartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(Timer, this, &APFSpaceSubsystem::Update, UpdateInterval, true);
}

void APFSpaceSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Timer);
	APFMagneticTrap::SetServedAccumulators({});
	LaserInfos.Reset();
	Super::EndPlay(Reason);
}

float APFSpaceSubsystem::GetLaserHeatLoad(const AFGBuildableFactory* Factory)
{
	const FPFLaserInfo* Info = LaserInfos.Find(TWeakObjectPtr<const AFGBuildableFactory>(Factory));
	if (!Info) { return -1.f; }
	// Sous-cadencé : moins de débit, moins de charge.
	return Info->Load * FMath::Clamp(Factory->GetCurrentPotential(), 0.f, 1.f);
}

bool APFSpaceSubsystem::GetLaserInfo(const AFGBuildableFactory* Factory, FPFLaserInfo& OutInfo)
{
	const FPFLaserInfo* Info = LaserInfos.Find(TWeakObjectPtr<const AFGBuildableFactory>(Factory));
	if (!Info) { return false; }
	OutInfo = *Info;
	return true;
}

void APFSpaceSubsystem::Update()
{
	UpdateLasers();
	UpdateTraps(UpdateInterval);
	UpdateAccumulators();
	UpdateCatapults();
	ScanAccumulator += UpdateInterval;
	if (ScanAccumulator >= PFBalance::AntimatterScanInterval)
	{
		ScanAccumulator = 0.f;
		ScanAntimatter();
	}
}

// ------------------------------------------------------------------ Lasers
void APFSpaceSubsystem::UpdateLasers()
{
	UWorld* World = GetWorld();
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(World);
	static FFloatProperty* CycleProp = FindFProperty<FFloatProperty>(AFGBuildableResourceExtractor::StaticClass(), TEXT("mExtractCycleTime"));
	if (!Buildables || !CycleProp) { return; }

	TArray<AFGBuildableResourceExtractor*> Extractors;
	Buildables->GetTypedBuildable<AFGBuildableResourceExtractor>(Extractors);

	// Modules rattachés : sorties et électricité en plus.
	TMap<const AFGBuildableFactory*, TPair<int32, float>> Modules;
	for (TActorIterator<APFDrillModule> It(World); It; ++It)
	{
		if (const AFGBuildableFactory* Miner = It->GetLinkedMiner())
		{
			TPair<int32, float>& Pair = Modules.FindOrAdd(static_cast<const AFGBuildableFactory*>(Miner), TPair<int32, float>(0, 0.f));
			Pair.Key += It->GetExtraOutputs();
			Pair.Value += It->GetModulePowerMW();
		}
	}

	TMap<TWeakObjectPtr<const AFGBuildableFactory>, FPFLaserInfo> NewInfos;
	for (AFGBuildableResourceExtractor* Extractor : Extractors)
	{
		const bool bDrill = APFDrillModule::IsLaserDrill(Extractor);
		const bool bPump = APFDrillModule::IsLaserPump(Extractor);
		if (!bDrill && !bPump) { continue; }
		// Pas de shards sur les lasers (25/12) : jamais plus de 100 %, même avec ceux posés avant ou collés avec les réglages.
		if (Extractor->GetPendingPotential() > 1.001f) { Extractor->SetPendingPotential(1.f); }
		if (bPump)
		{
			TInlineComponentArray<UFGPipeConnectionComponent*> Pipes(Extractor);
			for (UFGPipeConnectionComponent* Pipe : Pipes) { if (Pipe->GetPipeConnectionType() != EPipeConnectionType::PCT_CONSUMER) { APFDrillModule::RaisePipeRate(Pipe); } }
		}

		const TScriptInterface<IFGExtractableResourceInterface> Resource = Extractor->GetExtractableResource();
		const TSubclassOf<UFGResourceDescriptor> ResourceClass = Resource.GetInterface() ? Resource->GetResourceClass() : nullptr;
		const float CurrentCycle = CycleProp->GetPropertyValue_InContainer(Extractor);
		const float RealCycle = Extractor->GetProductionCycleTime();
		const float Potential = FMath::Max(Extractor->GetCurrentPotential(), 0.01f);
		if (!ResourceClass || CurrentCycle <= 0.f || RealCycle <= 0.f) { continue; }

		FPFLaserInfo Info;
		const TPair<int32, float>* Extra = Modules.Find(static_cast<const AFGBuildableFactory*>(Extractor));
		Info.Outputs = 1 + (Extra ? Extra->Key : 0);
		Info.TargetRate = Info.Outputs * (bPump ? PFBalance::LaserPipeRate : PFBalance::LaserBeltRate);
		Info.bUranium = bDrill && GetNameSafe(ResourceClass).Contains(TEXT("OreUranium"));

		// Le jeu calcule : cycle réel = cycle de base / (pureté × potentiel). On en déduit la pureté (× Somersloop éventuel).
		const float Multiplier = CurrentCycle / (RealCycle * Potential);
		const float UnitsPerItem = bPump ? 1000.f : 1.f;
		const float ItemsPerCycle = Extractor->GetNumExtractedItemsPerCycle() / UnitsPerItem;

		float WantedCycle = 1.0e6f; // uranium : arrêtée
		if (!Info.bUranium)
		{
			// Débit à 100 % = TargetRate, quel que soit le gisement : 60 × objets × pureté / cycle de base.
			WantedCycle = 60.f * ItemsPerCycle * Multiplier / FMath::Max(Info.TargetRate, 1.f);
			const float Reference = (bPump ? PFBalance::LaserPumpRefRate : PFBalance::LaserDrillRefRate) * Multiplier;
			Info.Load = Info.TargetRate / FMath::Max(Reference, 1.f);
			Info.PowerMW = PFBalance::LaserBaseMW * FMath::Pow(Info.Load, PFBalance::LaserPowerExponent) + (Extra ? Extra->Value : 0.f);
		}
		if (FMath::Abs(WantedCycle - CurrentCycle) > 0.01f * CurrentCycle)
		{
			CycleProp->SetPropertyValue_InContainer(Extractor, WantedCycle);
			FPFExtractorAccess::Recalculate(Extractor);
			UE_LOG(LogProjetFusion, Display, TEXT("[Laser] %s : %d sortie(s), %.0f /min à 100 %%, charge %.2f, %.0f MW%s"),
				*Extractor->GetName(), Info.Outputs, Info.TargetRate, Info.Load, Info.PowerMW, Info.bUranium ? TEXT(" — URANIUM : arrêtée") : TEXT(""));
		}
		PFSetFactoryTotalPower(Extractor, Info.PowerMW);
		NewInfos.Add(TWeakObjectPtr<const AFGBuildableFactory>(Extractor), Info);
	}
	LaserInfos = MoveTemp(NewInfos);
}

// ---------------------------------------------------------- Antimatière
void APFSpaceSubsystem::UpdateTraps(float Dt)
{
	UWorld* World = GetWorld();
	const bool bLoading = World->GetTimeSeconds() - StartTime < 15.0;
	for (TActorIterator<APFMagneticTrap> It(World); It; ++It)
	{
		APFMagneticTrap* Trap = *It;
		const int32 Stored = Trap->GameThreadUpdate();
		float& Unpowered = UnpoweredSeconds.FindOrAdd(TWeakObjectPtr<APFMagneticTrap>(Trap));
		// IsTrapPowered : mis à jour juste au-dessus par GameThreadUpdate (câble relié ET circuit alimenté, pas seulement HasPower).
		if (Stored <= 0 || Trap->IsTrapPowered() || bLoading) { Unpowered = 0.f; continue; }
		Unpowered += Dt;
		if (Unpowered < PFBalance::MagneticTrapGraceSeconds) { continue; }
		Unpowered = 0.f;
		Trap->DestroyAntimatter();
		// Joueur assez près : le piège joue déjà sa « perte du confinement » depuis la coupure. Sinon on joue le son de l'explosion sur lui.
		const APlayerController* Local = World->GetFirstPlayerController();
		const FPFMachineSoundSetDef* Sounds = FPFSoundBank::FindSet(TEXT("PiegeMagnetique"));
		const bool bHeard = Local && Local->PlayerCameraManager && Sounds && Sounds->NumSounds >= 7
			&& FVector::Dist(Local->PlayerCameraManager->GetCameraLocation(), Trap->GetActorLocation()) < 0.9 * Sounds->Sounds[6].Range;
		TriggerAntimatterExplosion(PF_PRINTF(TEXT("un piège magnétique a perdu son courant avec %d antimatière(s)"), TEXT("a magnetic trap lost power while holding %d antimatter"), Stored), bHeard);
	}
}

bool APFSpaceSubsystem::CanReceiveAntimatter(const AActor* Actor)
{
	return IsSafeAntimatterReceiver(Actor);
}

void APFSpaceSubsystem::UpdateAccumulators()
{
	UWorld* World = GetWorld();
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(World);
	if (!Buildables) { return; }
	TArray<const APFMagneticTrap*> Traps;
	for (TActorIterator<APFMagneticTrap> It(World); It; ++It) { if (!It->GetIsDismantled()) { Traps.Add(*It); } }

	TArray<AFGBuildableManufacturer*> Machines;
	Buildables->GetTypedBuildable<AFGBuildableManufacturer>(Machines);
	TSet<const AFGBuildableManufacturer*> WithTrap;
	bool bJoke = false;
	for (AFGBuildableManufacturer* Machine : Machines)
	{
		if (!IsValid(Machine) || !APFMagneticTrap::IsAccumulator(Machine)) { continue; }
		APFMagneticTrap::UpdateNormalOutputs(Machine);
		const TWeakObjectPtr<const AFGBuildableManufacturer> Key(Machine);
		if (Traps.ContainsByPredicate([Machine](const APFMagneticTrap* Trap) { return Trap->IsAgainst(Machine); }))
		{
			WithTrap.Add(Machine);
			WarnedAccumulators.Remove(Key);
		}
		else if (!APFMagneticTrap::MakesAntimatter(Machine)) { WarnedAccumulators.Remove(Key); }
		else if (!WarnedAccumulators.Contains(Key)) { WarnedAccumulators.Add(Key); bJoke = true; }
	}
	APFMagneticTrap::SetServedAccumulators(MoveTemp(WithTrap));

	const double Now = World->GetTimeSeconds();
	if (!bJoke || Now - StartTime < 15.0 || Now - LastJokeTime < PFBalance::TrapJokeCooldown) { return; }
	LastJokeTime = Now;
	PFCodex::PlayTrapJoke(World, NextJoke++);
}

void APFSpaceSubsystem::ScanAntimatter()
{
	UWorld* World = GetWorld();
	if (World->GetTimeSeconds() - StartTime < 15.0) { return; }
	if (ScanIndex != INDEX_NONE) { return; }   // la recherche précédente n'est pas finie
	ScanCause.Reset();

	// Inventaires des joueurs : toujours (objet donné par une commande).
	for (TActorIterator<AFGCharacterPlayer> It(World); It; ++It)
	{
		if (RemoveAntimatter(It->GetInventory()) > 0 && ScanCause.IsEmpty()) { ScanCause = PF_TR(TEXT("un joueur a pris de l'antimatière sur lui"), TEXT("a player picked up antimatter")); }
	}
	// Le reste parcourt tous les bâtiments de la carte : seulement quand l'antimatière peut exister.
	const AFGRecipeManager* Recipes = AFGRecipeManager::Get(World);
	const AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(World);
	if (!Buildables || !Recipes || !Recipes->IsRecipeAvailable(UPFRecipe_Antimatiere::StaticClass()))
	{
		if (!ScanCause.IsEmpty()) { TriggerAntimatterExplosion(ScanCause); }
		return;
	}
	for (TActorIterator<AFGCrate> It(World); It; ++It)
	{
		if (RemoveAntimatter(It->GetInventory()) > 0 && ScanCause.IsEmpty()) { ScanCause = PF_TR(TEXT("de l'antimatière est tombée dans une caisse"), TEXT("antimatter fell into a crate")); }
	}

	// Bâtiments : par tranches, sur 30 images au plus (25/12 : tout d'un coup, une grande base faisait un à-coup toutes les 2 s).
	const int32 Count = Buildables->GetAllBuildablesRef().Num();
	ScanPerFrame = FMath::Max(250, Count / 30 + 1);
	ScanIndex = Count - 1;
	ScanSlice();
}

void APFSpaceSubsystem::ScanSlice()
{
	const AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { ScanIndex = INDEX_NONE; return; }
	const TArray<AFGBuildable*>& All = Buildables->GetAllBuildablesRef();
	// Du dernier au premier : un bâtiment démonté entre deux images ne fait sauter aucun autre.
	ScanIndex = FMath::Min(ScanIndex, All.Num() - 1);
	for (int32 Done = 0; Done < ScanPerFrame && All.IsValidIndex(ScanIndex); ++Done, --ScanIndex)
	{
		if (IsValid(All[ScanIndex])) { ScanBuildable(All[ScanIndex]); }
	}
	if (ScanIndex >= 0)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &APFSpaceSubsystem::ScanSlice);
		return;
	}
	ScanIndex = INDEX_NONE;
	if (!ScanCause.IsEmpty()) { TriggerAntimatterExplosion(ScanCause); }
}

void APFSpaceSubsystem::ScanBuildable(AFGBuildable* Buildable)
{
	const TSubclassOf<UFGItemDescriptor> Antimatter = UPFDesc_Antimatiere::StaticClass();

	// Conteneurs, répartiteurs et fusionneurs.
	if (AFGBuildableStorage* Storage = Cast<AFGBuildableStorage>(Buildable))
	{
		if (RemoveAntimatter(Storage->GetStorageInventory()) > 0 && ScanCause.IsEmpty()) { ScanCause = PF_TR(TEXT("de l'antimatière est entrée dans un conteneur"), TEXT("antimatter entered a container")); }
	}
	else if (AFGBuildableConveyorAttachment* Attachment = Cast<AFGBuildableConveyorAttachment>(Buildable))
	{
		if (RemoveAntimatter(Attachment->GetBufferInventory()) > 0 && ScanCause.IsEmpty()) { ScanCause = PF_TR(TEXT("de l'antimatière est passée dans un répartiteur ou un fusionneur"), TEXT("antimatter went through a splitter or a merger")); }
	}
	// Sorties : piège plein, convoyeur magnétique chargé (les tapis de l'accumulateur sont fermés à l'antimatière depuis le 25/12).
	else if (APFMagneticTrap* Trap = Cast<APFMagneticTrap>(Buildable))
	{
		if (Trap->GameThreadUpdate() > 0 && HasUnsafeOutput(Trap))
		{
			Trap->DestroyAntimatter();
			if (ScanCause.IsEmpty()) { ScanCause = PF_TR(TEXT("la sortie d'un piège magnétique donne sur un tapis non magnétique"), TEXT("a magnetic trap outputs onto a non-magnetic belt")); }
		}
	}
	else if (AFGBuildableConveyorBase* Belt = Cast<AFGBuildableConveyorBase>(Buildable))
	{
		if (!IsMagneticBelt(Belt)) { return; }
		const UFGFactoryConnectionComponent* Out = Belt->GetConnection1();
		const UFGFactoryConnectionComponent* Next = (Out && Out->IsConnected()) ? Out->GetConnection() : nullptr;
		if (!Next || IsSafeAntimatterReceiver(Next->GetOwner())) { return; }
		TArray<FConveyorBeltItem*> Items;
		Belt->GetConveyorBeltItems(Items);
		const bool bCarrying = Items.ContainsByPredicate([&Antimatter](const FConveyorBeltItem* Item) { return Item && Item->Item.GetItemClass() == Antimatter; });
		if (bCarrying && ScanCause.IsEmpty()) { ScanCause = PF_TR(TEXT("un convoyeur magnétique chargé d'antimatière se termine sur un tapis normal ou un répartiteur"), TEXT("a magnetic conveyor carrying antimatter ends on a normal belt or a splitter")); }
	}
}

bool APFSpaceSubsystem::TriggerAntimatterExplosion(const FString& Cause, bool bSoundAlreadyPlaying)
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	if (Now - LastExplosionTime < PFBalance::AntimatterExplosionCooldown)
	{
		UE_LOG(LogProjetFusion, Display, TEXT("[Antimatière] %s (explosion récente : pas de nouvelle explosion)"), *Cause);
		return false;
	}
	LastExplosionTime = Now;

	// Son de l'explosion (23/12) pour le joueur local : la fin du son du piège, qui explose à MagneticTrapGraceSeconds.
	if (const APlayerController* Local = World->GetFirstPlayerController(); Local && Local->PlayerCameraManager && !bSoundAlreadyPlaying && GetNetMode() != NM_DedicatedServer)
	{
		FPFSoundBank::PlayAt(World, TEXT("PiegeMagnetique"), 7, Local->PlayerCameraManager->GetCameraLocation(), 1.f, 1.f, PFBalance::MagneticTrapGraceSeconds);
	}
	// Flash blanc sur tous les écrans.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* Controller = It->Get())
		{
			Controller->ClientSetCameraFade(true, FColor::White, FVector2D(1.f, 0.f), 5.f, false, false);
		}
	}
	// Tous les joueurs connectés meurent (à pied ou en véhicule). Aucun bâtiment n'est détruit.
	int32 Killed = 0;
	for (TActorIterator<AFGCharacterPlayer> It(World); It; ++It)
	{
		AFGCharacterPlayer* Player = *It;
		if (!Player->GetPlayerState() && !Player->IsDrivingVehicle()) { continue; }
		UFGHealthComponent* Health = Player->GetHealthComponent();
		if (Health && !Health->IsDead()) { Health->Kill(); ++Killed; }
	}
	Announce(PF_PRINTF(TEXT("EXPLOSION D'ANTIMATIÈRE : %s. Tous les pionniers sont morts, l'antimatière a disparu."), TEXT("ANTIMATTER EXPLOSION: %s. All pioneers are dead, the antimatter is gone."), *Cause), FLinearColor(1.f, 1.f, 1.f));
	UE_LOG(LogProjetFusion, Warning, TEXT("[Antimatière] explosion : %s (%d joueur(s) tué(s))"), *Cause, Killed);
	return true;
}

// ------------------------------------------------------------ Catapulte
void APFSpaceSubsystem::UpdateCatapults()
{
	// Capsules en l'air, par catapulte. Une balise dont la catapulte a disparu sans démontage retombe tout de suite.
	TMap<const AActor*, TArray<APFLandedCapsule*>> Flying;
	for (TActorIterator<APFLandedCapsule> It(GetWorld()); It; ++It)
	{
		if (It->HasLanded()) { continue; }
		if (IsValid(It->GetLauncher())) { Flying.FindOrAdd(It->GetLauncher()).Add(*It); }
		else { It->Land(); }
	}
	for (TActorIterator<APFOrbitalCatapult> It(GetWorld()); It; ++It)
	{
		for (int32 Landed = It->UpdateFlights(UpdateInterval); Landed > 0; --Landed) { LandCapsule(*It); }

		// Une balise par vol : un tir vient de partir, ou la partie date d'avant les balises posées au tir.
		const TArray<float>& Flights = It->GetFlights();
		TArray<APFLandedCapsule*> Marks;
		if (const TArray<APFLandedCapsule*>* Known = Flying.Find(*It)) { Marks = *Known; }
		Marks.RemoveAll([](const APFLandedCapsule* Mark) { return !IsValid(Mark) || Mark->HasLanded(); });
		Marks.Sort([](const APFLandedCapsule& A, const APFLandedCapsule& B) { return A.GetFallIn() < B.GetFallIn(); });
		for (int32 Index = 0; Index < Flights.Num(); ++Index)
		{
			if (Marks.IsValidIndex(Index)) { Marks[Index]->SetFallIn(Flights[Index]); }
			else if (!MarkLanding(*It, Flights[Index])) { break; }
		}
	}
}

APFLandedCapsule* APFSpaceSubsystem::MarkLanding(APFOrbitalCatapult* Launcher, float FallIn)
{
	UWorld* World = GetWorld();
	const FVector LaunchSite = Launcher->GetActorLocation();
	// Un gisement au hasard : toujours sur la terre ferme, partout sur la carte.
	TArray<FVector> Nodes;
	for (TActorIterator<AFGResourceNode> It(World); It; ++It) { if (!It->IsA<AFGResourceDeposit>()) { Nodes.Add(It->GetActorLocation()); } }
	FVector Node = LaunchSite;
	FVector Where = LaunchSite;
	for (int32 Try = 0; Try < 40 && (Try == 0 || FVector::DistXY(Where, LaunchSite) < PFBalance::CapsuleMinDistance); ++Try)
	{
		Node = Nodes.Num() > 0 ? Nodes[FMath::RandRange(0, Nodes.Num() - 1)] : LaunchSite + FVector(2.f * PFBalance::CapsuleMinDistance, 0.f, 0.f);
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Distance = FMath::FRandRange(PFBalance::CapsuleLandingOffsetMin, PFBalance::CapsuleLandingOffsetMax);
		Where = Node + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.f);
	}

	const FTransform Place(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Where);
	APFLandedCapsule* Mark = World->SpawnActorDeferred<APFLandedCapsule>(APFLandedCapsule::StaticClass(), Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Mark) { return nullptr; }
	Mark->Launch(Launcher, FallIn, Node);
	Mark->FinishSpawning(Place);
	Announce(PF_PRINTF(TEXT("Capsule orbitale en orbite : elle retombera en X %.0f, Y %.0f (m) dans %d min. Son point de chute est sur la carte et la boussole."), TEXT("Orbital capsule in orbit: it will land at X %.0f, Y %.0f (m) in %d min. Its landing point is on the map and the compass."), Where.X / 100.f, Where.Y / 100.f, FMath::Max(1, FMath::CeilToInt(FallIn / 60.f))), FLinearColor(1.f, 0.28f, 0.03f));
	UE_LOG(LogProjetFusion, Display, TEXT("[Capsule] en orbite, point de chute %s dans %.0f s, balise sur la carte : %s"), *Where.ToString(), FallIn, Mark->UpdateRepresentation() ? TEXT("oui") : TEXT("NON"));
	return Mark;
}

void APFSpaceSubsystem::LandCapsule(APFOrbitalCatapult* Launcher)
{
	APFLandedCapsule* First = nullptr;
	for (TActorIterator<APFLandedCapsule> It(GetWorld()); It; ++It)
	{
		if (It->HasLanded() || It->GetLauncher() != Launcher) { continue; }
		if (!First || It->GetFallIn() < First->GetFallIn()) { First = *It; }
	}
	if (!First) { First = MarkLanding(Launcher, 0.f); }     // démontage juste après le tir : pas encore de balise
	if (!First) { return; }
	First->Land();
	const FVector Where = First->GetActorLocation();
	Announce(PF_PRINTF(TEXT("Capsule orbitale retombée en X %.0f, Y %.0f (m) : suivez sa balise, sur la carte et la boussole."), TEXT("Orbital capsule landed at X %.0f, Y %.0f (m): follow its beacon, on the map and the compass."), Where.X / 100.f, Where.Y / 100.f), FLinearColor(1.f, 0.28f, 0.03f));
	UE_LOG(LogProjetFusion, Display, TEXT("[Capsule] retombée en %s"), *Where.ToString());
}

AFGCrate* APFSpaceSubsystem::SpawnCapsuleCrate(UWorld* World, const FVector& Where, const AFGCrate* OldCrate)
{
	UClass* CrateClass = LoadClass<AFGCrate>(nullptr, TEXT("/Game/FactoryGame/-Shared/Crate/BP_Crate.BP_Crate_C"));
	const FTransform Place(Where);
	AFGCrate* Crate = CrateClass ? World->SpawnActorDeferred<AFGCrate>(CrateClass, Place, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (!Crate)
	{
		UE_LOG(LogProjetFusion, Error, TEXT("[Capsule] caisse du jeu introuvable (BP_Crate)"));
		return nullptr;
	}
	Crate->SetCrateType(EFGCrateType::CT_DismantleCrate);     // avant BeginPlay : c'est là que le jeu crée son repère
	Crate->FinishSpawning(Place);
	Crate->SetAllowAddingItems(true);

	if (IsValid(OldCrate))
	{
		// Caisse reposée ailleurs : même contenu.
		TArray<FInventoryStack> Stacks;
		if (OldCrate->GetInventory()) { OldCrate->GetInventory()->GetInventoryStacks(Stacks); }
		if (UFGInventoryComponent* Moved = Crate->GetInventory())
		{
			Moved->Resize(FMath::Max(1, Stacks.Num()));
			for (const FInventoryStack& Stack : Stacks) { Moved->AddStack(Stack, true); }
		}
		return Crate;
	}

	// Butin extraterrestre (les disques durs ont leur propre capsule depuis le 25/12), et la capsule elle-même, cassée.
	struct FLoot { const TCHAR* Path; int32 Min; int32 Max; };
	static const FLoot Loot[] = {
		{ TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C"), 1, 2 },                          // Somersloop
		{ TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C"), 2, 5 },                          // sphère de Mercer
	};
	UFGInventoryComponent* Inventory = Crate->GetInventory();
	if (Inventory)
	{
		Inventory->Resize(static_cast<int32>(UE_ARRAY_COUNT(Loot)) + 1);
		Inventory->AddStack(FInventoryStack(1, UPFDesc_CapsuleCassee::StaticClass()), true);
		for (const FLoot& Entry : Loot)
		{
			if (const TSubclassOf<UFGItemDescriptor> Item = LoadGameItem(Entry.Path))
			{
				Inventory->AddStack(FInventoryStack(FMath::RandRange(Entry.Min, Entry.Max), Item), true);
			}
			else
			{
				UE_LOG(LogProjetFusion, Warning, TEXT("[Capsule] objet introuvable : %s"), Entry.Path);
			}
		}
	}
	return Crate;
}

void APFSpaceSubsystem::Announce(const FString& Text, const FLinearColor& Color) const
{
	AFGChatManager* Chat = AFGChatManager::Get(GetWorld());
	if (!Chat) { return; }
	FChatMessageStruct Message;
	Message.MessageType = EFGChatMessageType::CMT_CustomMessage;
	Message.MessageText = FText::FromString(Text);
	Message.MessageSender = FText::FromString(TEXT("Projet Fusion"));
	Message.MessageSenderColor = Color;
	Chat->BroadcastChatMessage(Message);
}
