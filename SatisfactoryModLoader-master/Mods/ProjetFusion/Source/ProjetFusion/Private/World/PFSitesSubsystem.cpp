#include "World/PFSitesSubsystem.h"
#include "Core/PFText.h"
#include "World/PFHeliumVent.h"
#include "World/PFGasLeak.h"
#include "World/PFZoneBeacon.h"
#include "World/PFMapArea.h"
#include "FGGasPillar.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "GameFramework/Volume.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Content/PFItems.h"
#include "Core/PFBalance.h"
#include "Subsystem/SubsystemActorManager.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Resources/FGResourceNodeBase.h"
#include "FGCharacterPlayer.h"
#include "FGHealthComponent.h"
#include "Equipment/FGGasMask.h"
#include "Equipment/FGEquipment.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "Content/PFContentBase.h"
#include "Content/PFCodex.h"
#include "FGInventoryComponent.h"
#include "FGChatManager.h"
#include "Engine/OverlapResult.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGBuildableSubsystem.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "FGConveyorChainActor.h"
#include "FGWaterVolume.h"

namespace
{
	FString DescribeMeshes(const AActor* Actor)
	{
		FString Text;
		TInlineComponentArray<UActorComponent*> Components(Actor);
		for (const UActorComponent* Component : Components)
		{
			const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
			Text += FString::Printf(TEXT(" [%s %s%s]"), *Component->GetClass()->GetName(), *Component->GetName(),
				Mesh ? *FString::Printf(TEXT(" mesh=%s collision=%s"), *GetNameSafe(Mesh->GetStaticMesh()), *Mesh->GetCollisionProfileName().ToString()) : TEXT(""));
		}
		return Text;
	}

	/** Accès aux membres protégés des gisements du jeu. Jamais instanciée. */
	struct FPFNodeAccess : public AFGResourceNode
	{
		static void SetupComponents(AFGResourceNode* Node, UMaterial* DecalMaterial)
		{
			Node->*(&FPFNodeAccess::mAllowDecal) = true;
			(Node->*(&FPFNodeAccess::ConditionallySetupComponents))(true, DecalMaterial);
		}
		/** Enlève la marque au sol du jeu : notre roche a déjà son sol, et la marque choisie au hasard faisait un carré vert dessus (25/12). */
		static void RemoveDecal(AFGResourceNode* Node)
		{
			Node->*(&FPFNodeAccess::mAllowDecal) = false;
			TObjectPtr<UDecalComponent>& Mark = Node->*(&FPFNodeAccess::mDecalComponent);
			if (Mark) { Mark->DestroyComponent(); }
			Mark = nullptr;
		}
		static bool HasBox(const AFGResourceNode* Node) { return Node->*(&FPFNodeAccess::mBoxComponent) != nullptr; }
		static UBoxComponent* GetBox(AFGResourceNode* Node) { return Node->*(&FPFNodeAccess::mBoxComponent); }
	};

	/**
	 * Zone de récolte à la main = boîte du gisement. Le jeu la fait petite (place pour une seule foreuse portable,
	 * 2026-12-10) : on l'agrandit à toute la roche, pour pouvoir viser n'importe où dessus.
	 */
	void FitBoxToRock(AFGResourceNode* Node, const AActor* Rock)
	{
		UBoxComponent* Box = FPFNodeAccess::GetBox(Node);
		if (!Box || !Rock) { return; }
		const FBox Bounds = Rock->GetComponentsBoundingBox(true);
		if (!Bounds.IsValid) { return; }
		const FVector Extent = Bounds.GetExtent();
		const FVector Old = Box->GetUnscaledBoxExtent();
		Box->SetBoxExtent(FVector(FMath::Max(Old.X, Extent.X * 0.9f), FMath::Max(Old.Y, Extent.Y * 0.9f), FMath::Max(Old.Z, Extent.Z)));
		Box->SetWorldLocation(FVector(Node->GetActorLocation().X, Node->GetActorLocation().Y, Bounds.GetCenter().Z));
		UE_LOG(LogProjetFusion, Verbose, TEXT("[Gisement] %s : zone de récolte %s -> %s"), *Node->GetName(), *Old.ToCompactString(), *Box->GetUnscaledBoxExtent().ToCompactString());
	}

	/** Roche dessinée pour nos minerais (Modeles3D/Gisements -> Outils/pf_gisements.py) ; nulle si elle n'est pas importée. */
	UStaticMesh* LoadNodeRock(AFGResourceNode* Node)
	{
		const TSubclassOf<UFGResourceDescriptor> Resource = Node->GetResourceClass();
		const TCHAR* Path = nullptr;
		if (Resource == UPFDesc_Lithium::StaticClass()) { Path = TEXT("/ProjetFusion/World/Gisements/SM_GisementLithium.SM_GisementLithium"); }
		else if (Resource == UPFDesc_TerresRares::StaticClass()) { Path = TEXT("/ProjetFusion/World/Gisements/SM_GisementTerresRares.SM_GisementTerresRares"); }
		return Path ? LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	}

	static const FName PFNodeVisualTag(TEXT("PFNodeVisual"));

	/**
	 * Un gisement du jeu n'a pas de forme : sa roche est un objet séparé du décor (AFGNodeMeshActor), et sans roche le jeu
	 * lui donne une marque au sol + une boîte de collision (visée par la foreuse) au moment de la mise en place.
	 * Créé en cours de partie, il n'avait ni l'un ni l'autre (log 2026-12-09 16:22) : on appelle la fonction du jeu,
	 * puis on pose une copie de la roche d'un vrai gisement, sans collision, pour qu'on le voie.
	 */
	void SetupNode(UWorld* World, AFGResourceNode* Node)
	{
		if (!World || !Node) { return; }

		// 1. Marque au sol + boîte de collision (fonction du jeu). Matériau de marque : le sien, sinon celui d'un vrai gisement.
		if (!FPFNodeAccess::HasBox(Node))
		{
			UMaterial* Decal = Node->GetDecalMaterial();
			for (TActorIterator<AFGResourceNode> It(World); It && !Decal; ++It)
			{
				if (*It != Node) { Decal = It->GetDecalMaterial(); }
			}
			FPFNodeAccess::SetupComponents(Node, Decal);
		}
		if (LoadNodeRock(Node)) { FPFNodeAccess::RemoveDecal(Node); }

		// 2. Roche visible (sans collision), une seule par gisement.
		const FVector Here = Node->GetActorLocation();
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(PFNodeVisualTag) && FVector::DistSquared(It->GetActorLocation(), Here) < FMath::Square(100.f))
			{
				UE_LOG(LogProjetFusion, Verbose, TEXT("[Gisement] %s :%s (roche déjà là)"), *Node->GetName(), *DescribeMeshes(Node));
				FitBoxToRock(Node, *It);
				return;
			}
		}
		const UStaticMeshComponent* Source = nullptr;
		for (TActorIterator<AFGNodeMeshActor> It(World); It && !Source; ++It)
		{
			const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
			if (Mesh && Mesh->GetStaticMesh()) { Source = Mesh; }
		}
		if (Source)
		{
			// Roche du jeu (AFGNodeMeshActor) reliée au gisement, avec la même collision qu'une vraie roche : comme sur un
			// gisement de la carte, on marche dessus, on la vise pour miner à la main et la foreuse s'y accroche
			// (2026-12-10 : sans collision, on traversait la roche, la récolte à la main ratait selon l'angle et la foreuse ne se posait pas).
			// Depuis le 2026-12-22 : notre propre roche (filons du minerai) si elle est importée ; sinon la copie, comme avant.
			UStaticMesh* OwnRock = LoadNodeRock(Node);
			const FRotator Turn(0.f, OwnRock ? FMath::Fmod(FMath::Abs(Here.X + Here.Y) * 0.01, 360.0) : 0.0, 0.f); // toujours la même par gisement
			const FTransform Transform(Turn, Here, OwnRock ? FVector::OneVector : Source->GetComponentScale());
			AFGNodeMeshActor* Visual = World->SpawnActorDeferred<AFGNodeMeshActor>(AFGNodeMeshActor::StaticClass(), Transform, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Visual)
			{
				Visual->mNodeActor = Node;
				Visual->Tags.Add(PFNodeVisualTag);
				UStaticMeshComponent* Mesh = Visual->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Visual->FinishSpawning(Transform);
				Mesh->SetStaticMesh(OwnRock ? OwnRock : Source->GetStaticMesh().Get());
				for (int32 Index = 0; !OwnRock && Index < Source->GetNumMaterials(); ++Index) { Mesh->SetMaterial(Index, Source->GetMaterial(Index)); }
				Mesh->SetCollisionProfileName(Source->GetCollisionProfileName());
				Mesh->SetCollisionEnabled(Source->GetCollisionEnabled());
				Visual->SetNodeActor(Node);
				FitBoxToRock(Node, Visual);
				UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s : roche %s posée (collision %s)"), *Node->GetName(),
					*GetNameSafe(Mesh->GetStaticMesh()), *Source->GetCollisionProfileName().ToString());
			}
		}
		UE_LOG(LogProjetFusion, Verbose, TEXT("[Gisement] %s :%s, roche %s"), *Node->GetName(), *DescribeMeshes(Node),
			Source ? *GetNameSafe(Source->GetStaticMesh()) : TEXT("AUCUNE (pas de gisement de la carte à copier)"));
	}
}

namespace
{
	/**
	 * Sol à la verticale d'un point, entre TopZ et BottomZ. On ignore ce qui n'est pas un vrai sol : volumes et objets
	 * invisibles (2026-12-10 : un gisement posé dans le ciel sur une collision invisible, le joueur mort en tombant).
	 */
	bool FindGround(UWorld* World, const FVector& Where, float TopZ, float BottomZ, FVector& OutPoint, TArray<const AActor*> Ignore = {}, FHitResult* OutHit = nullptr)
	{
		FCollisionQueryParams Params(TEXT("PFSiteGround"), false);
		for (const AActor* Actor : Ignore) { Params.AddIgnoredActor(Actor); }
		for (int32 Try = 0; Try < 16; ++Try)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByObjectType(Hit, FVector(Where.X, Where.Y, TopZ), FVector(Where.X, Where.Y, BottomZ),
				FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			{
				return false;
			}
			const AActor* Actor = Hit.GetActor();
			const UPrimitiveComponent* Component = Hit.GetComponent();
			const bool bRealGround = Component && Component->IsVisible() && (!Actor || (!Actor->IsHidden() && !Actor->IsA<AVolume>()));
			if (bRealGround)
			{
				OutPoint = Hit.ImpactPoint;
				if (OutHit) { *OutHit = Hit; }
				return true;
			}
			UE_LOG(LogProjetFusion, Verbose, TEXT("[Gisement] sol ignoré à (%.0f, %.0f, %.0f) : %s / %s (invisible ou volume)"),
				Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Hit.ImpactPoint.Z, *GetNameSafe(Actor), *GetNameSafe(Component));
			if (!Actor) { return false; }
			Params.AddIgnoredActor(Actor);
		}
		return false;
	}

	/** Roche visible d'un gisement (posée par le mod). */
	AActor* FindNodeVisual(UWorld* World, const AActor* Node)
	{
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(PFNodeVisualTag) && FVector::DistSquared2D(It->GetActorLocation(), Node->GetActorLocation()) < FMath::Square(100.f)) { return *It; }
		}
		return nullptr;
	}

	bool HasMinerOn(UWorld* World, const AFGResourceNode* Node)
	{
		for (TActorIterator<AFGBuildableResourceExtractor> It(World); It; ++It)
		{
			if (It->GetExtractableResource().GetObject() == Node) { return true; }
		}
		return false;
	}
}

static const TCHAR* PFSitesSection = TEXT("ProjetFusion.Sites");
static const TCHAR* PFSitesKey = TEXT("Site");
static const TCHAR* PFResourceNodeClass = TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C");
static const TCHAR* PFHeliumVentBP = TEXT("/ProjetFusion/World/BP_HeliumVent.BP_HeliumVent_C");
/** Deux sites plus proches que ça sont considérés comme identiques (cm). */
static constexpr float PFSameSiteDistance = 300.f;

APFSitesSubsystem::APFSitesSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer;
}

APFSitesSubsystem* APFSitesSubsystem::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
	return Manager ? Manager->GetSubsystemActor<APFSitesSubsystem>() : nullptr;
}

void APFSitesSubsystem::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { return; }

	// On attend que la sauvegarde soit chargée, pour ne pas recréer des gisements déjà présents.
	// Puis toutes les 15 s : un site loin du joueur (terrain pas encore chargé) est posé quand on s'en approche.
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &APFSitesSubsystem::SpawnAll, 15.f, true, 5.f);
	if (PFBalance::SwampGasDamage > 0.f)
	{
		GetWorldTimerManager().SetTimer(SwampTimer, this, &APFSitesSubsystem::ApplySwampGas, PFBalance::SwampTickSeconds, true, 10.f);
	}
	GetWorldTimerManager().SetTimer(BlackHoleTimer, this, &APFSitesSubsystem::ApplyBlackHoles, PFBalance::BlackHoleTickSeconds, true, 10.f);
}

void APFSitesSubsystem::ApplyBlackHoles()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	const TSubclassOf<UFGItemDescriptor> Hole = UPFDesc_TrouNoir::StaticClass();
	const double Now = World->GetTimeSeconds();
	// Retire UN trou noir de l'inventaire de l'acteur (machine, conteneur, objet au sol) : il est « consommé » par la
	// téléportation (21/12 : « la tp ne consomme pas le trou noir », le joueur était renvoyé toutes les 10 s).
	auto TakeHole = [&Hole](AActor* Actor)
	{
		TInlineComponentArray<UFGInventoryComponent*> Inventories(Actor);
		for (UFGInventoryComponent* Inventory : Inventories)
		{
			if (Inventory && Inventory->GetSizeLinear() > 0 && Inventory->HasItems(Hole, 1))
			{
				Inventory->Remove(Hole, 1);
				return true;
			}
		}
		return false;
	};
	// Tapis et ascenseurs : les objets sont rangés dans la chaîne de convoyeurs (AFGConveyorChainActor), pas dans un
	// inventaire (21/12 : « sur le convoyeur ça fait rien »). Le trou noir le plus proche du joueur sur la chaîne est
	// retiré s'il est à moins de BlackHoleRadius.
	auto TakeHoleFromBelt = [&Hole](AFGBuildableConveyorBase* Conveyor, const FVector& Here)
	{
		AFGConveyorChainActor* Chain = Conveyor ? Conveyor->GetConveyorChainActor() : nullptr;
		if (!Chain || Chain->GetNumActualItems() <= 0) { return false; }
		int32 Index = INDEX_NONE;
		if (!Chain->FindItemClosestToLocation(Here, false, Index, Hole) || Index == INDEX_NONE) { return false; }
		FVector Where;
		FRotator Rotation;
		Chain->GetLocationAndRotationOfItem(Index, Where, Rotation);
		if (FVector::DistSquared(Where, Here) > FMath::Square(PFBalance::BlackHoleRadius)) { return false; }
		Chain->Factory_RemoveItemAt(Index, Hole);
		return true;
	};
	// Bâtiments (lus une fois par passage, seulement si besoin) : leur collision appartient au gestionnaire d'instances du
	// jeu, pas au bâtiment, donc le test de recouvrement ne les trouve pas (17/12 : « sauf pour le joueur trop proche »).
	TArray<AFGBuildableFactory*> Factories;
	TArray<AFGBuildableConveyorBase*> Conveyors;
	bool bBuildablesRead = false;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		AFGCharacterPlayer* Player = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
		if (!Player || !Player->IsAliveAndWell()) { continue; }
		if (const double* Last = BlackHoleCooldowns.Find(Player); Last && Now - *Last < PFBalance::BlackHoleCooldown) { continue; }

		// Porté : il s'évapore (sinon le joueur serait aspiré en boucle). À côté (5 m) : machine, conteneur, tapis, objet au sol ;
		// un seul trou noir est consommé par téléportation.
		bool bCarried = false;
		bool bNear = false;
		FString Source;
		// GetSizeLinear() > 0 : un inventaire pas encore créé par le jeu (machine qu'on vient de poser) fait planter
		// HasItems (assertion « Inventory need to be initialized before use », crash du 2026-12-15 13:38).
		if (UFGInventoryComponent* Inventory = Player->GetInventory(); Inventory && Inventory->GetSizeLinear() > 0 && Inventory->HasItems(Hole, 1))
		{
			Inventory->Remove(Hole, Inventory->GetNumItems(Hole));
			bCarried = true;
		}
		const FVector Here = Player->GetActorLocation();
		if (!bCarried)
		{
			TArray<FOverlapResult> Overlaps;
			FCollisionQueryParams Params(TEXT("PFBlackHole"), false, Player);
			World->OverlapMultiByObjectType(Overlaps, Here, FQuat::Identity,
				FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(PFBalance::BlackHoleRadius), Params);
			TSet<const AActor*> Seen;
			for (const FOverlapResult& Overlap : Overlaps)
			{
				AActor* Actor = Overlap.GetActor();
				if (!Actor || Seen.Contains(Actor)) { continue; }
				Seen.Add(Actor);
				if (TakeHole(Actor)) { bNear = true; Source = Actor->GetName(); break; }
			}
		}
		if (!bCarried && !bNear)
		{
			if (!bBuildablesRead)
			{
				bBuildablesRead = true;
				if (AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(World))
				{
					Buildables->GetTypedBuildable<AFGBuildableFactory>(Factories);
					Buildables->GetTypedBuildable<AFGBuildableConveyorBase>(Conveyors);
				}
			}
			const float ReachSq = FMath::Square(PFBalance::BlackHoleRadius + PFBalance::BlackHoleBuildingReach);
			for (AFGBuildableFactory* Factory : Factories)
			{
				if (!IsValid(Factory)) { continue; }
				const FVector Where = Factory->GetActorLocation();
				if (FVector::DistSquared2D(Where, Here) > ReachSq || FMath::Abs(Where.Z - Here.Z) > 800.f) { continue; }
				if (TakeHole(Factory)) { bNear = true; Source = Factory->GetName(); break; }
			}
		}
		if (!bCarried && !bNear)
		{
			for (AFGBuildableConveyorBase* Conveyor : Conveyors)
			{
				if (!IsValid(Conveyor)) { continue; }
				// Tri rapide : le pivot est au début du tapis, le tapis fait au plus GetLength() de long.
				const float Reach = PFBalance::BlackHoleRadius + Conveyor->GetLength();
				if (FVector::DistSquared(Conveyor->GetActorLocation(), Here) > FMath::Square(Reach)) { continue; }
				FVector OnBelt, Direction;
				Conveyor->GetLocationAndDirectionAtOffset(Conveyor->FindOffsetClosestToLocation(Here), OnBelt, Direction);
				if (FVector::DistSquared(OnBelt, Here) > FMath::Square(PFBalance::BlackHoleRadius)) { continue; }
				if (TakeHoleFromBelt(Conveyor, Here)) { bNear = true; Source = Conveyor->GetName(); break; }
			}
		}
		if (!bCarried && !bNear) { continue; }

		if (bNear) { UE_LOG(LogProjetFusion, Display, TEXT("[Trou noir] 1 trou noir consommé dans %s"), *Source); }
		BlackHoleCooldowns.Add(Player, Now);
		BlackHoleTeleport(Player, bCarried);
	}
}

void APFSitesSubsystem::ApplySwampGas()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	// Type de dégâts « gaz » du jeu (comme les piliers de gaz toxique) ; sinon dégâts simples.
	static TSubclassOf<UDamageType> GasDamage = nullptr;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		GasDamage = LoadClass<UDamageType>(nullptr, TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_PointDamageType_Gas.BP_PointDamageType_Gas_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(GasDamage);
		UE_LOG(LogProjetFusion, Display, TEXT("[Marais] gaz du marais actif (%.0f dégâts / %.0f s ; masque : filtre usé d'autant), type de dégâts du jeu %s"),
			PFBalance::SwampGasDamage, PFBalance::SwampTickSeconds, GasDamage ? TEXT("trouvé") : TEXT("introuvable (dégâts simples)"));
	}
	TMap<TWeakObjectPtr<AFGCharacterPlayer>, int32> Inside;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		AFGCharacterPlayer* Player = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr; // en véhicule : protégé
		if (!Player || !Player->IsAliveAndWell()) { continue; }
		const TSubclassOf<UFGMapArea> Area = PFGetMapAreaAt(World, Player->GetActorLocation());
		if (!Area || !GetNameSafe(Area).Contains(PFBalance::HeliumAreaKeyword)) { continue; }
		// Le masque du jeu arrête lui-même ces dégâts et use son filtre d'autant (24/12 ; avant, on ne lui envoyait rien).
		const TSubclassOf<UDamageType> Kind = GasDamage ? GasDamage : TSubclassOf<UDamageType>(UDamageType::StaticClass());
		const UFGHealthComponent* Health = Player->GetHealthComponent();
		const float Before = Health ? Health->GetCurrentHealth() : 0.f;
		Player->SetIsInGasCloud(true);      // voyant et respiration du masque du jeu, comme près d'un pilier de gaz
		UGameplayStatics::ApplyDamage(Player, PFBalance::SwampGasDamage, Controller, this, Kind);
		// Santé touchée = pas de masque, ou plus de filtre : le reste de la dose.
		const bool bHurt = Health && Health->GetCurrentHealth() < Before - 0.01f;
		if (bHurt && Player->IsAliveAndWell()) { UGameplayStatics::ApplyDamage(Player, PFBalance::SwampGasDamage * (PFBalance::SwampNoMaskFactor - 1.f), Controller, this, Kind); }

		const bool bMask = Cast<AFGGasMask>(Player->GetEquipmentInSlot(EEquipmentSlot::ES_HEAD)) != nullptr;
		const int32 State = bHurt ? 2 : (bMask ? 1 : 3);
		Inside.Add(Player, State);
		const int32* Last = SwampPlayers.Find(Player);
		if (Last && *Last == State) { continue; }
		UE_LOG(LogProjetFusion, Display, TEXT("[Marais] %s dans le gaz : masque %s, santé %.0f -> %.0f (%s)"), *Player->GetName(), bMask ? TEXT("oui") : TEXT("non"), Before,
			Health ? Health->GetCurrentHealth() : 0.f, State == 1 ? TEXT("protégé") : State == 2 ? TEXT("blessé") : TEXT("aucun dégât reçu : mode Dieu ?"));
		if (State == 3) { continue; }
		if (AFGChatManager* Chat = AFGChatManager::Get(World))
		{
			FChatMessageStruct Message;
			Message.MessageType = EFGChatMessageType::CMT_CustomMessage;
			Message.MessageSender = FText::FromString(TEXT("ADA"));
			Message.MessageSenderColor = FLinearColor(0.55f, 0.85f, 0.2f);
			Message.MessageText = FText::FromString(State == 1 ? PF_TR(TEXT("Gaz du marais : l'air est toxique, votre masque vous protège. Un filtre dure 4 minutes."), TEXT("Swamp gas: the air is toxic, your mask protects you. A filter lasts 4 minutes."))
				: bMask ? PF_TR(TEXT("Gaz du marais : le masque n'a plus de filtre. Il reste environ 20 secondes."), TEXT("Swamp gas: the mask is out of filters. About 20 seconds left."))
				: PF_TR(TEXT("Gaz du marais : l'air est toxique. Mettez un masque à gaz ou sortez, il reste environ 20 secondes."), TEXT("Swamp gas: the air is toxic. Put on a gas mask or get out, about 20 seconds left.")));
			Chat->BroadcastChatMessage(Message);
		}
	}
	// Sortis du marais, montés dans un véhicule ou morts.
	for (const TPair<TWeakObjectPtr<AFGCharacterPlayer>, int32>& Old : SwampPlayers)
	{
		AFGCharacterPlayer* Gone = Inside.Contains(Old.Key) ? nullptr : Old.Key.Get();
		if (!Gone) { continue; }
		Gone->SetIsInGasCloud(false);
		UE_LOG(LogProjetFusion, Display, TEXT("[Marais] %s n'est plus dans le gaz"), *Gone->GetName());
	}
	SwampPlayers = MoveTemp(Inside);
}

void APFSitesSubsystem::UpdateGasLeaks()
{
	UWorld* World = GetWorld();
	if (!World || PFBalance::SwampGasDamage <= 0.f) { return; }
	// Autour de quoi : cases du marais (balises du scanner, tous les 400 m) et évents d'hélium. Rayons en cm.
	struct FSource { FVector Where; int32 Count; float Near; float Far; };
	TArray<FSource> Sources;
	for (TActorIterator<APFZoneBeacon_Helium> It(World); It; ++It) { Sources.Add({ It->GetActorLocation(), PFBalance::LeaksPerZone, 0.f, 19000.f }); }
	for (TActorIterator<APFHeliumVent> It(World); It; ++It) { Sources.Add({ It->GetActorLocation(), PFBalance::LeaksPerVent, 1100.f, 3500.f }); }
	if (Sources.Num() == 0) { return; }

	TArray<FVector> Players;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Pawn = It->IsValid() ? It->Get()->GetPawn() : nullptr) { Players.Add(Pawn->GetActorLocation()); }
	}
	TArray<AFGWaterVolume*> Waters;
	for (TActorIterator<AFGWaterVolume> It(World); It; ++It) { Waters.Add(*It); }
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(World);
	TArray<AFGBuildableFactory*> Machines;
	if (Buildables) { Buildables->GetTypedBuildable<AFGBuildableFactory>(Machines); }

	int32 Placed = 0;
	for (const FSource& Source : Sources)
	{
		// Même tirage à chaque partie : les fuites restent où le joueur les connaît.
		FRandomStream Random(FMath::RoundToInt32(Source.Where.X * 0.01) * 7919 + FMath::RoundToInt32(Source.Where.Y * 0.01));
		for (int32 i = 0; i < Source.Count; ++i)
		{
			const float Angle = Random.FRandRange(0.f, 2.f * PI);
			const float Reach = FMath::Lerp(Source.Near, Source.Far, FMath::Sqrt(Random.FRand()));
			const float Turn = Random.FRandRange(0.f, 360.f);
			const FVector Point = Source.Where + FVector(Reach * FMath::Cos(Angle), Reach * FMath::Sin(Angle), 0.0);
			const FIntVector Key(FMath::RoundToInt32(Point.X / 100.0), FMath::RoundToInt32(Point.Y / 100.0), Source.Near > 0.f ? 1 : 0);
			if (LeakPlacesDone.Contains(Key)) { continue; }
			// Terrain chargé seulement près d'un joueur ; plus loin, on réessaiera.
			if (!Players.ContainsByPredicate([&Point](const FVector& Player) { return FVector::DistSquared2D(Player, Point) < FMath::Square(20000.f); })) { continue; }
			FVector Ground = Point;
			if (!FindGround(World, Point, 300000.f, -300000.f, Ground)) { continue; }
			LeakPlacesDone.Add(Key);                 // sol connu : l'endroit convient ou non, une fois pour toutes
			const TSubclassOf<UFGMapArea> Area = PFGetMapAreaAt(World, Ground);
			if (Source.Near <= 0.f && (!Area || !GetNameSafe(Area).Contains(PFBalance::HeliumAreaKeyword))) { continue; }
			FHitResult Hit;
			FCollisionQueryParams Params(TEXT("PFGasLeak"), false);
			if (!World->LineTraceSingleByObjectType(Hit, Ground + FVector(0, 0, 50), Ground - FVector(0, 0, 50), FCollisionObjectQueryParams(ECC_WorldStatic), Params) || Hit.ImpactNormal.Z < 0.8f) { continue; }
			if (Hit.GetActor() && Hit.GetActor()->IsA<AFGBuildable>()) { continue; }                      // sur une dalle du joueur
			if (Waters.ContainsByPredicate([&Ground](AFGWaterVolume* Water) { return IsValid(Water) && Water->EncompassesPoint(Ground + FVector(0, 0, 40)); })) { continue; }
			if (Machines.ContainsByPredicate([&Ground](const AFGBuildableFactory* Machine) { return IsValid(Machine) && FVector::DistSquared2D(Machine->GetActorLocation(), Ground) < FMath::Square(1200.f); })) { continue; }
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Spawn.ObjectFlags |= RF_Transient;
			const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector, Hit.ImpactNormal);
			if (World->SpawnActor<APFGasLeak>(APFGasLeak::StaticClass(), FTransform(Slope * FRotator(0.f, Turn, 0.f).Quaternion(), Ground), Spawn)) { ++Placed; }
		}
	}
	if (Placed > 0) { UE_LOG(LogProjetFusion, Display, TEXT("[Marais] %d fuite(s) de gaz posée(s)"), Placed); }
}

bool APFSitesSubsystem::ThrowCreature(ACharacter* Creature, const FVector& From)
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(Creature)) { return false; }
	TArray<AFGWaterVolume*> Waters;
	for (TActorIterator<AFGWaterVolume> It(World); It; ++It) { Waters.Add(*It); }
	const float Half = Creature->GetSimpleCollisionHalfHeight();
	for (int32 Try = 0; Try < 24; ++Try)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Reach = FMath::FRandRange(PFBalance::NobeliskThrowMin, PFBalance::NobeliskThrowMax) * (Try < 12 ? 1.f : 0.6f);      // terrain lointain pas chargé : plus près
		FVector Ground;
		if (!FindGround(World, From + FVector(Reach * FMath::Cos(Angle), Reach * FMath::Sin(Angle), 0.0), 300000.f, -300000.f, Ground)) { continue; }
		if (Waters.ContainsByPredicate([&Ground](AFGWaterVolume* Water) { return IsValid(Water) && Water->EncompassesPoint(Ground + FVector(0, 0, 60)); })) { continue; }
		if (Creature->GetCharacterMovement()) { Creature->GetCharacterMovement()->StopMovementImmediately(); }
		if (Creature->TeleportTo(Ground + FVector(0.0, 0.0, Half + 60.0), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), false, true)) { return true; }
	}
	return false;
}

void APFSitesSubsystem::UpdateZoneBeacons()
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient; // jamais sauvegardées : reposées à chaque partie

	// Gaz toxique : une balise par groupe de piliers (piliers à moins de 150 m d'une balise = même groupe).
	// Les piliers loin du joueur ne sont pas chargés : les nouveaux groupes sont ajoutés au fil des passages.
	TArray<FVector> Toxic;
	for (TActorIterator<APFZoneBeacon_Toxique> It(World); It; ++It) { Toxic.Add(It->GetActorLocation()); }
	int32 NewToxic = 0;
	for (TActorIterator<AFGGasPillar> It(World); It; ++It)
	{
		const FVector Here = It->GetActorLocation();
		bool bNear = false;
		for (const FVector& Beacon : Toxic) { if (FVector::DistSquared2D(Beacon, Here) < FMath::Square(15000.f)) { bNear = true; break; } }
		if (bNear) { continue; }
		if (World->SpawnActor<APFZoneBeacon_Toxique>(APFZoneBeacon_Toxique::StaticClass(), FTransform(Here), Params)) { Toxic.Add(Here); ++NewToxic; }
	}
	if (NewToxic > 0) { UE_LOG(LogProjetFusion, Display, TEXT("[Zone] %d balise(s) de gaz toxique posée(s), %d en tout"), NewToxic, Toxic.Num()); }

	// Hélium : grille de 400 m sur toute la carte, une balise à chaque point situé dans le marais (région de la carte).
	if (!bHeliumBeaconsPlaced)
	{
		int32 Count = 0;
		for (float X = -320000.f; X <= 420000.f; X += 40000.f)
		{
			for (float Y = -370000.f; Y <= 370000.f; Y += 40000.f)
			{
				const FVector Point(X, Y, 0.f);
				const TSubclassOf<UFGMapArea> Area = PFGetMapAreaAt(World, Point);
				if (!Area || !GetNameSafe(Area).Contains(PFBalance::HeliumAreaKeyword)) { continue; }
				FVector Ground = Point;
				FindGround(World, Point, 300000.f, -300000.f, Ground);
				if (World->SpawnActor<APFZoneBeacon_Helium>(APFZoneBeacon_Helium::StaticClass(), FTransform(Ground), Params)) { ++Count; }
			}
		}
		bHeliumBeaconsPlaced = Count > 0; // région pas encore lisible : nouvel essai dans 15 s
		if (Count > 0) { UE_LOG(LogProjetFusion, Display, TEXT("[Zone] %d balise(s) d'hélium posée(s) dans le marais"), Count); }
	}
}

void APFSitesSubsystem::SpawnAll()
{
	// Codex : messages du mod, dès que le jeu a chargé les siens (essai toutes les 15 s).
	if (!bCodexRegistered) { bCodexRegistered = PFCodex::Register(GetWorld()); }
	UpdateZoneBeacons();
	UpdateGasLeaks();

	// Sites intégrés déplacés : on retire le gisement resté à l'ancienne place (sans foreuse dessus).
	if (UWorld* World = GetWorld())
	{
		for (const FPFSite& Old : GetRetiredSites())
		{
			for (TActorIterator<AFGResourceNode> It(World); It; ++It)
			{
				AFGResourceNode* Node = *It;
				if (FVector::DistSquared2D(Node->GetActorLocation(), Old.Location) > FMath::Square(PFSameSiteDistance)) { continue; }
				const TSubclassOf<UFGResourceDescriptor> Resource = Node->GetResourceClass();
				if (Resource != UPFDesc_Lithium::StaticClass() && Resource != UPFDesc_TerresRares::StaticClass()) { continue; }
				if (HasMinerOn(World, Node)) { continue; }
				if (AActor* Visual = FindNodeVisual(World, Node)) { Visual->Destroy(); }
				UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s retiré de son ancienne place (%.0f, %.0f)"), *Node->GetName(), Old.Location.X, Old.Location.Y);
				Node->Destroy();
				break;
			}
		}
	}

	int32 Spawned = 0;
	for (const FPFSite& Site : GetBuiltInSites()) { Spawned += SpawnSite(Site) ? 1 : 0; }
	for (const FPFSite& Site : LoadRememberedSites()) { Spawned += SpawnSite(Site) ? 1 : 0; }
	if (Spawned > 0) { UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : %d site(s) posé(s)"), Spawned); }
}

bool APFSitesSubsystem::AddSite(const FPFSite& Site, bool bRemember)
{
	const bool bSpawned = SpawnSite(Site);
	if (bSpawned && bRemember) { RememberSite(Site); }
	return bSpawned;
}

bool APFSitesSubsystem::SpawnSite(const FPFSite& Site)
{
	UWorld* World = GetWorld();
	if (!World) { return false; }
	const float SameSq = FMath::Square(PFSameSiteDistance);

	// Posé au sol : une position relevée sur une carte (ou celle du joueur) peut être un peu au-dessus ou en dessous.
	// Les comparaisons « même site » se font à plat (X, Y) pour ne pas dépendre de cette hauteur.
	// On cherche le sol de 3 m au-dessus à 20 m en dessous ; sans sol trouvé (terrain pas encore chargé), on garde la hauteur donnée.
	FVector Location = Site.Location;
	// Traces par type d'objet « décor fixe » : ni le joueur ni les véhicules ne sont pris pour le sol.
	// Hauteur inconnue (position relevée sur une carte en X, Y seulement) : premier sol trouvé à la verticale.
	// Terrain pas encore chargé (loin du joueur) : rien ici, nouvel essai dans 15 s.
	if (FMath::IsNearlyEqual(Site.Location.Z, PFSiteAutoZ))
	{
		for (TActorIterator<AFGResourceNode> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) > SameSq) { continue; }
			// Déjà posé. S'il flotte loin du vrai sol (pose ratée, 2026-12-10) et sans foreuse dessus : on le repose.
			AFGResourceNode* Node = *It;
			AActor* Visual = FindNodeVisual(World, Node);
			FVector RealGround;
			if (!HasMinerOn(World, Node) && FindGround(World, Node->GetActorLocation(), 300000.f, -300000.f, RealGround, { Node, Visual })
				&& FMath::Abs(RealGround.Z - Node->GetActorLocation().Z) > 300.f)
			{
				UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s à %.0f, sol réel à %.0f : reposé"), *Node->GetName(), Node->GetActorLocation().Z, RealGround.Z);
				if (Visual) { Visual->Destroy(); }
				Node->Destroy();
				break;
			}
			return false;
		}
		if (!FindGround(World, Location, 300000.f, -300000.f, Location)) { return false; }
	}
	else
	{
		// Gisement du mod déjà posé à cet endroit (vu à plat) : on l'ignore pour trouver le sol, puis on le repose
		// s'il est à plus de 3 m de la hauteur voulue (hauteur fixée après coup, 2026-12-10) et sans foreuse dessus.
		AFGResourceNode* Existing = nullptr;
		for (TActorIterator<AFGResourceNode> It(World); It && !Existing; ++It)
		{
			const TSubclassOf<UFGResourceDescriptor> Resource = It->GetResourceClass();
			const bool bOurs = !Resource || Resource == UPFDesc_Lithium::StaticClass() || Resource == UPFDesc_TerresRares::StaticClass();
			if (bOurs && FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { Existing = *It; }
		}
		AActor* ExistingVisual = Existing ? FindNodeVisual(World, Existing) : nullptr;
		FindGround(World, Location, Location.Z + 300.f, Location.Z - 2000.f, Location, { Existing, ExistingVisual });
		if (Existing && FMath::Abs(Existing->GetActorLocation().Z - Location.Z) > 300.f && !HasMinerOn(World, Existing))
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s à %.0f, hauteur voulue %.0f : reposé"), *Existing->GetName(), Existing->GetActorLocation().Z, Location.Z);
			if (ExistingVisual) { ExistingVisual->Destroy(); }
			Existing->Destroy();
		}
	}
	const FTransform Transform(FRotator::ZeroRotator, Location);

	if (Site.Kind == EPFSiteKind::Helium)
	{
		for (TActorIterator<APFHeliumVent> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { return false; }
		}
		UClass* VentClass = LoadClass<APFHeliumVent>(nullptr, PFHeliumVentBP, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!VentClass) { VentClass = APFHeliumVent::StaticClass(); }
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<APFHeliumVent>(VentClass, Transform, Params) != nullptr;
	}

	for (TActorIterator<AFGResourceNode> It(World); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq)
		{
			// Gisement déjà là (sauvegardé avec la partie) : on lui redonne sa ressource, sa boîte et sa roche.
			if (!It->GetResourceClass()) { RepairNodeResource(*It); }
			const TSubclassOf<UFGResourceDescriptor> Existing = It->GetResourceClass();
			if (Existing == UPFDesc_Lithium::StaticClass() || Existing == UPFDesc_TerresRares::StaticClass()) { SetupNode(World, *It); }
			return false;
		}
	}

	UClass* NodeClass = LoadClass<AFGResourceNode>(nullptr, PFResourceNodeClass);
	if (!NodeClass)
	{
		UE_LOG(LogProjetFusion, Error, TEXT("Classe de gisement introuvable : %s"), PFResourceNodeClass);
		return false;
	}

	const TSubclassOf<UFGResourceDescriptor> Resource = (Site.Kind == EPFSiteKind::Lithium)
		? TSubclassOf<UFGResourceDescriptor>(UPFDesc_Lithium::StaticClass())
		: TSubclassOf<UFGResourceDescriptor>(UPFDesc_TerresRares::StaticClass());

	AFGResourceNode* Node = World->SpawnActorDeferred<AFGResourceNode>(NodeClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Node) { return false; }
	Node->InitResource(Resource, RA_Infinite, Site.Purity);
	// La sauvegarde ne garde que la ressource « de remplacement » : sans elle, le gisement revient vide au chargement.
	Node->SetResourceClassOverride(Resource);
	Node->FinishSpawning(Transform);
	SetupNode(World, Node);
	return true;
}

void APFSitesSubsystem::RepairNodeResource(AFGResourceNode* Node)
{
	if (!Node || Node->GetResourceClass()) { return; }
	EPFSiteKind Kind = EPFSiteKind::Lithium;
	float BestSq = FMath::Square(PFSameSiteDistance);
	for (const FPFSite& Site : GetDefault<APFSitesSubsystem>()->GetAllSites())
	{
		const float DistSq = FVector::DistSquared2D(Site.Location, Node->GetActorLocation()); // à plat : le gisement est posé au sol
		if (Site.Kind != EPFSiteKind::Helium && DistSq <= BestSq) { BestSq = DistSq; Kind = Site.Kind; }
	}
	const TSubclassOf<UFGResourceDescriptor> Resource = (Kind == EPFSiteKind::TerresRares)
		? TSubclassOf<UFGResourceDescriptor>(UPFDesc_TerresRares::StaticClass())
		: TSubclassOf<UFGResourceDescriptor>(UPFDesc_Lithium::StaticClass());
	Node->SetResourceClass(Resource);
	Node->SetResourceClassOverride(Resource);
	UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s revenu de la sauvegarde sans ressource : %s rendu"), *Node->GetName(), *GetNameSafe(Resource));
}

// -------------------------------------------------------- Liste (/pf_tp)
TArray<FPFSite> APFSitesSubsystem::GetAllSites() const
{
	TArray<FPFSite> All = GetBuiltInSites();
	All.Append(LoadRememberedSites());
	return All;
}

bool APFSitesSubsystem::FindSitePoint(const FPFSite& Site, FVector& OutPoint) const
{
	UWorld* World = GetWorld();
	if (!World) { return false; }
	const float SameSq = FMath::Square(PFSameSiteDistance);
	if (Site.Kind == EPFSiteKind::Helium)
	{
		for (TActorIterator<APFHeliumVent> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { OutPoint = It->GetActorLocation(); return true; }
		}
	}
	else
	{
		for (TActorIterator<AFGResourceNode> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { OutPoint = It->GetActorLocation(); return true; }
		}
	}
	if (!FMath::IsNearlyEqual(Site.Location.Z, PFSiteAutoZ)) { OutPoint = Site.Location; return true; }
	return FindGround(World, Site.Location, 300000.f, -300000.f, OutPoint);
}

void APFSitesSubsystem::TeleportToSite(APawn* Pawn, const FPFSite& Site)
{
	if (!Pawn) { return; }
	FVector Point;
	if (FindSitePoint(Site, Point))
	{
		Pawn->TeleportTo(Point + FVector(0.f, 0.f, 1000.f), Pawn->GetActorRotation());
		return;
	}
	// Terrain pas encore chargé : on attend en vol très haut (le jeu charge le terrain autour du joueur), puis on descend.
	Pawn->TeleportTo(FVector(Site.Location.X, Site.Location.Y, 60000.f), Pawn->GetActorRotation());
	if (ACharacter* Character = Cast<ACharacter>(Pawn)) { Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying); }
	TpPawn = Pawn;
	TpSite = Site;
	TpTries = 0;
	GetWorldTimerManager().SetTimer(TpTimer, this, &APFSitesSubsystem::CheckPendingTeleport, 1.f, true);
}

void APFSitesSubsystem::CheckPendingTeleport()
{
	APawn* Pawn = TpPawn.Get();
	FVector Point;
	const bool bFound = Pawn && FindSitePoint(TpSite, Point);
	if (Pawn && !bFound && ++TpTries < 60) { return; }
	GetWorldTimerManager().ClearTimer(TpTimer);
	if (!Pawn) { return; }
	if (bFound)
	{
		SpawnAll();
		FindSitePoint(TpSite, Point);
		Pawn->TeleportTo(Point + FVector(0.f, 0.f, 1000.f), Pawn->GetActorRotation());
	}
	if (ACharacter* Character = Cast<ACharacter>(Pawn)) { Character->GetCharacterMovement()->SetMovementMode(bFound ? MOVE_Falling : MOVE_Flying); }
	UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] téléportation %s"), bFound ? TEXT("terminée") : TEXT("sans sol trouvé en 60 s (toujours en vol)"));
}

// -------------------------------------------------------- Retrait (/pf_retirer)
int32 APFSitesSubsystem::RemoveSites(const FVector& Where, float Radius, bool bAll, TArray<FString>& OutLines)
{
	UWorld* World = GetWorld();
	if (!World) { return 0; }
	const float SameSq = FMath::Square(PFSameSiteDistance);

	// Sites à retirer : ceux mémorisés (pf_ajouter), le plus proche ou tous.
	TArray<FPFSite> Remembered = LoadRememberedSites();
	TArray<int32> Targets;
	if (bAll)
	{
		for (int32 Index = 0; Index < Remembered.Num(); ++Index) { Targets.Add(Index); }
	}
	else
	{
		int32 Best = INDEX_NONE;
		float BestSq = FMath::Square(Radius);
		for (int32 Index = 0; Index < Remembered.Num(); ++Index)
		{
			const float DistSq = FVector::DistSquared2D(Remembered[Index].Location, Where);
			if (DistSq <= BestSq) { BestSq = DistSq; Best = Index; }
		}
		if (Best != INDEX_NONE) { Targets.Add(Best); }
		else
		{
			for (const FPFSite& Site : GetBuiltInSites())
			{
				if (FVector::DistSquared2D(Site.Location, Where) <= FMath::Square(Radius))
				{
					OutLines.Add(TEXT("Le site proche fait partie du mod (liste intégrée, PFSites.cpp) : il faut le retirer du code."));
					break;
				}
			}
		}
	}

	TArray<int32> Removed;
	for (const int32 Index : Targets)
	{
		const FPFSite& Site = Remembered[Index];
		const FString Name = FString::Printf(TEXT("%s (%.0f, %.0f)"), *KindToString(Site.Kind), Site.Location.X, Site.Location.Y);

		if (Site.Kind == EPFSiteKind::Helium)
		{
			for (TActorIterator<APFHeliumVent> It(World); It; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { It->Destroy(); }
			}
		}
		else
		{
			AFGResourceNode* Node = nullptr;
			for (TActorIterator<AFGResourceNode> It(World); It && !Node; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { Node = *It; }
			}
			if (Node)
			{
				// Une foreuse posée dessus planterait sans son gisement : il faut la démonter d'abord.
				bool bHasMiner = false;
				for (TActorIterator<AFGBuildableResourceExtractor> It(World); It && !bHasMiner; ++It)
				{
					bHasMiner = It->GetExtractableResource().GetObject() == Node;
				}
				if (bHasMiner)
				{
					OutLines.Add(FString::Printf(TEXT("%s : démonte d'abord la foreuse posée dessus."), *Name));
					continue;
				}
				const FVector Here = Node->GetActorLocation();
				for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
				{
					if (It->ActorHasTag(PFNodeVisualTag) && FVector::DistSquared2D(It->GetActorLocation(), Here) < FMath::Square(100.f)) { It->Destroy(); }
				}
				Node->Destroy();
			}
		}
		Removed.Add(Index);
		OutLines.Add(FString::Printf(TEXT("Site %s retiré."), *Name));
		UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] site %s retiré (pf_retirer)"), *Name);
	}

	// Config : on réécrit la liste sans les sites retirés.
	if (Removed.Num() > 0)
	{
		TArray<FString> Lines;
		for (int32 Index = 0; Index < Remembered.Num(); ++Index)
		{
			if (Removed.Contains(Index)) { continue; }
			const FPFSite& Site = Remembered[Index];
			Lines.Add(FString::Printf(TEXT("%s;%.0f;%.0f;%.0f;%d"), *KindToString(Site.Kind), Site.Location.X, Site.Location.Y, Site.Location.Z, static_cast<int32>(Site.Purity)));
		}
		GConfig->SetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	return Removed.Num();
}

// -------------------------------------------------------- Sites mémorisés
TArray<FPFSite> APFSitesSubsystem::LoadRememberedSites() const
{
	TArray<FPFSite> Result;
	TArray<FString> Lines;
	GConfig->GetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
	for (const FString& Line : Lines)
	{
		TArray<FString> Parts;
		Line.ParseIntoArray(Parts, TEXT(";"));
		if (Parts.Num() != 5) { continue; }
		FPFSite Site;
		if (!KindFromString(Parts[0], Site.Kind)) { continue; }
		Site.Location = FVector(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3]));
		Site.Purity = static_cast<EResourcePurity>(FMath::Clamp(FCString::Atoi(*Parts[4]), 0, 2));
		Result.Add(Site);
	}
	return Result;
}

void APFSitesSubsystem::RememberSite(const FPFSite& Site) const
{
	TArray<FString> Lines;
	GConfig->GetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
	Lines.Add(FString::Printf(TEXT("%s;%.0f;%.0f;%.0f;%d"), *KindToString(Site.Kind), Site.Location.X, Site.Location.Y, Site.Location.Z, static_cast<int32>(Site.Purity)));
	GConfig->SetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

FString APFSitesSubsystem::KindToString(EPFSiteKind Kind)
{
	switch (Kind)
	{
	case EPFSiteKind::Lithium: return TEXT("lithium");
	case EPFSiteKind::TerresRares: return TEXT("terresrares");
	case EPFSiteKind::Helium: return TEXT("helium");
	}
	return TEXT("lithium");
}

bool APFSitesSubsystem::KindFromString(const FString& Text, EPFSiteKind& OutKind)
{
	const FString Lower = Text.ToLower();
	if (Lower == TEXT("lithium")) { OutKind = EPFSiteKind::Lithium; return true; }
	if (Lower == TEXT("terresrares") || Lower == TEXT("terres_rares")) { OutKind = EPFSiteKind::TerresRares; return true; }
	if (Lower == TEXT("helium") || Lower == TEXT("hélium")) { OutKind = EPFSiteKind::Helium; return true; }
	return false;
}

bool APFSitesSubsystem::PickBlackHoleSpot(FVector& OutSpot) const
{
	for (int32 Try = 0; Try < 60; ++Try)
	{
		const FVector Candidate(FMath::FRandRange(-320000.f, 420000.f), FMath::FRandRange(-370000.f, 370000.f), 0.f);
		if (PFGetMapAreaAt(GetWorld(), Candidate)) { OutSpot = Candidate; return true; }
	}
	return false;
}

void APFSitesSubsystem::StartBlackHoleLeg(FBlackHoleTrip& Trip)
{
	AFGCharacterPlayer* Player = Trip.Player.Get();
	if (!Player) { return; }
	++Trip.Attempts;
	Trip.Waited = 0;
	Trip.Stable = 0;
	if (!PickBlackHoleSpot(Trip.Target)) { Trip.Target = Trip.Origin; }
	// En vol, bien au-dessus du plus haut sommet : le jeu charge le terrain autour du joueur.
	Player->TeleportTo(FVector(Trip.Target.X, Trip.Target.Y, 60000.0), Player->GetActorRotation());
	Player->GetCharacterMovement()->StopMovementImmediately();
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
}

void APFSitesSubsystem::UpdateBlackHoleTrips()
{
	UWorld* World = GetWorld();
	for (int32 Index = BlackHoleTrips.Num() - 1; Index >= 0; --Index)
	{
		FBlackHoleTrip& Trip = BlackHoleTrips[Index];
		AFGCharacterPlayer* Player = Trip.Player.Get();
		if (!Player || !World) { BlackHoleTrips.RemoveAt(Index); continue; }
		UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
		if (!Trip.bLanded)
		{
			++Trip.Waited;
			// Le sol est accepté quand il ne change plus pendant 1,5 s : au début, le terrain n'est pas encore là et le rayon peut tomber
			// sur autre chose, bien plus bas.
			FVector Ground;
			if (FindGround(World, Trip.Target, 300000.f, -300000.f, Ground, { Player }))
			{
				Trip.Stable = Trip.Stable > 0 && FMath::Abs(Ground.Z - Trip.LastGroundZ) < 50.0 ? Trip.Stable + 1 : 1;
				Trip.LastGroundZ = Ground.Z;
				if (Trip.Waited >= 5 && Trip.Stable >= 4)
				{
					Player->TeleportTo(Ground + FVector(0.0, 0.0, 1000.0), Player->GetActorRotation());
					Movement->StopMovementImmediately();
					Movement->SetMovementMode(MOVE_Falling);
					Trip.bLanded = true;
					Trip.Guard = 60;
					UE_LOG(LogProjetFusion, Display, TEXT("[Trou noir] arrivée au-dessus du sol en (%.0f, %.0f, %.0f)"), Ground.X, Ground.Y, Ground.Z);
				}
				continue;
			}
			Trip.Stable = 0;
			if (Trip.Waited < 30) { continue; }
			if (Trip.Attempts < 4) { StartBlackHoleLeg(Trip); continue; }                 // pas de sol ici (vide) : autre endroit
			Player->TeleportTo(Trip.Origin + FVector(0.0, 0.0, 300.0), Player->GetActorRotation());
			Movement->SetMovementMode(MOVE_Falling);
			UE_LOG(LogProjetFusion, Warning, TEXT("[Trou noir] aucun sol trouvé : le joueur revient à son point de départ"));
			BlackHoleTrips.RemoveAt(Index);
			continue;
		}
		// Surveillance : rien sous les pieds (ou à plus de 200 m), mais du terrain au-dessus de la tête = il est passé dessous.
		if (--Trip.Guard <= 0) { BlackHoleTrips.RemoveAt(Index); continue; }
		const FVector Here = Player->GetActorLocation();
		FVector Below, Above;
		if (FindGround(World, Here, static_cast<float>(Here.Z) + 50.f, -300000.f, Below, { Player }) && Here.Z - Below.Z < 20000.0) { continue; }
		if (!FindGround(World, Here, 300000.f, static_cast<float>(Here.Z), Above, { Player })) { continue; }
		Player->TeleportTo(Above + FVector(0.0, 0.0, 400.0), Player->GetActorRotation());
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Falling);
		UE_LOG(LogProjetFusion, Display, TEXT("[Trou noir] le joueur était passé sous le terrain : remonté en Z %.0f"), Above.Z);
	}
	if (BlackHoleTrips.Num() == 0) { GetWorldTimerManager().ClearTimer(BlackHoleTripTimer); }
}

void APFSitesSubsystem::BlackHoleTeleport(AFGCharacterPlayer* Player, bool bCarried, int32 ForceOutside)
{
	UWorld* World = GetWorld();
	if (!World || !Player) { return; }
	// 85 % : point au hasard sur la carte (une région connue), puis même descente que /pf_tp (terrain chargé en vol).
	// 15 % : hors de la carte, sans sol (tktoma, 2026-12-11 : « 10 à 20 % de chance d'être envoyé en dehors »).
	const bool bOutside = ForceOutside < 0 ? FMath::FRand() < PFBalance::BlackHoleOutsideChance : ForceOutside == 1;
	FPFSite Destination;
	if (bOutside)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		Destination.Location = FVector(50000.f + 700000.f * FMath::Cos(Angle), 700000.f * FMath::Sin(Angle), 30000.f);
		Player->TeleportTo(Destination.Location, Player->GetActorRotation());
		Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	else
	{
		BlackHoleTrips.RemoveAll([Player](const FBlackHoleTrip& Old) { return Old.Player == Player; });
		FBlackHoleTrip& Trip = BlackHoleTrips.AddDefaulted_GetRef();
		Trip.Player = Player;
		Trip.Origin = Player->GetActorLocation();
		StartBlackHoleLeg(Trip);
		Destination.Location = Trip.Target;
		if (!GetWorldTimerManager().IsTimerActive(BlackHoleTripTimer))
		{
			GetWorldTimerManager().SetTimer(BlackHoleTripTimer, this, &APFSitesSubsystem::UpdateBlackHoleTrips, 0.5f, true);
		}
	}

	const FString Text = FString(bCarried
		? PF_TR(TEXT("Un trou noir nu s'est évaporé dans les mains d'un pionnier"), TEXT("A bare black hole evaporated in a pioneer's hands"))
		: PF_TR(TEXT("Un pionnier s'est approché trop près d'un trou noir nu"), TEXT("A pioneer got too close to a bare black hole")))
		+ (bOutside ? PF_TR(TEXT(" : recraché HORS de la carte. Bon courage !"), TEXT(": spat out OFF the map. Good luck!")) : PF_TR(TEXT(" : aspiré, puis recraché quelque part sur la carte."), TEXT(": swallowed, then spat out somewhere on the map.")));
	UE_LOG(LogProjetFusion, Display, TEXT("[Trou noir] %s -> (%.0f, %.0f)"), *Text, Destination.Location.X, Destination.Location.Y);
	if (AFGChatManager* Chat = AFGChatManager::Get(World))
	{
		FChatMessageStruct Message;
		Message.MessageType = EFGChatMessageType::CMT_CustomMessage; // expéditeur et couleur affichés (violet)
		Message.MessageText = FText::FromString(Text);
		Message.MessageSender = FText::FromString(TEXT("Projet Fusion"));
		Message.MessageSenderColor = FLinearColor(0.6f, 0.3f, 1.f);
		Chat->BroadcastChatMessage(Message);
	}
}

// ------------------------------------------------------------------ Un endroit où marcher (capsules orbitales)
namespace
{
	/** Construit par les joueurs : bâtiments, et fondations ou murs dessinés en série (gérés par un acteur commun). */
	bool IsPlayerBuilt(const AActor* Actor)
	{
		if (!Actor) { return false; }
		if (Actor->IsA<AFGBuildable>()) { return true; }
		const FString ClassName = Actor->GetClass()->GetName();
		return ClassName.Contains(TEXT("InstanceManager")) || ClassName.Contains(TEXT("Buildable"));
	}

	/** Rien de solide entre deux points, à part les constructions et le gisement lui-même. */
	bool IsInSight(UWorld* World, const FVector& From, const FVector& To)
	{
		FCollisionQueryParams Params(TEXT("PFSiteSight"), false);
		for (int32 Try = 0; Try < 16; ++Try)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params)) { return true; }
			const AActor* Actor = Hit.GetActor();
			const UPrimitiveComponent* Component = Hit.GetComponent();
			if (!Actor || !Component) { return false; }
			const bool bThrough = !Component->IsVisible() || Actor->IsHidden() || Actor->IsA<AVolume>() || Actor->IsA<AFGResourceNodeBase>() || IsPlayerBuilt(Actor);
			if (!bThrough) { return false; }
			Params.AddIgnoredActor(Actor);
		}
		return false;
	}
}

bool PFGround::FindOpenSpot(UWorld* World, const FVector& Anchor, const FVector& Preferred, FVector& OutPoint)
{
	if (!World) { return false; }
	TArray<AFGWaterVolume*> Waters;
	for (TActorIterator<AFGWaterVolume> It(World); It; ++It) { Waters.Add(*It); }

	TArray<FVector> Spots;
	Spots.Add(Preferred);
	for (const float Radius : { 3000.f, 4500.f, 6000.f, 8000.f, 2000.f, 1200.f, 700.f })
	{
		for (int32 Step = 0; Step < 12; ++Step)
		{
			const float Angle = (Step + 0.001f * Radius) * PI / 6.f;
			Spots.Add(Anchor + FVector(Radius * FMath::Cos(Angle), Radius * FMath::Sin(Angle), 0.f));
		}
	}

	const float AnchorZ = static_cast<float>(Anchor.Z);
	const FVector Eye = Anchor + FVector(0.f, 0.f, 400.f);
	for (const FVector& Spot : Spots)
	{
		// De bas en haut : dans une grotte, le premier départ est sous le plafond.
		for (const float Height : { 500.f, 1500.f, 3000.f })
		{
			FVector Ground;
			FHitResult Hit;
			if (!FindGround(World, Spot, AnchorZ + Height, AnchorZ - 3000.f, Ground, {}, &Hit)) { continue; }
			if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.85f || IsPlayerBuilt(Hit.GetActor())) { continue; }
			if (Hit.GetActor() && (Hit.GetActor()->IsA<AFGResourceNodeBase>() || Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Foliage")))) { continue; }
			if (Waters.ContainsByPredicate([&Ground](AFGWaterVolume* Water) { return IsValid(Water) && Water->EncompassesPoint(Ground + FVector(0.f, 0.f, 60.f)); })) { continue; }
			if (!IsInSight(World, Eye, Ground + FVector(0.f, 0.f, 150.f))) { continue; }
			OutPoint = Ground;
			return true;
		}
	}
	return false;
}
