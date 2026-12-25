#include "Space/PFSpaceBuildables.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "Core/PFBalance.h"
#include "FGInventoryComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGRecipe.h"
#include "FGBuildableSubsystem.h"
#include "FGPowerInfoComponent.h"
#include "FGPowerConnectionComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Curves/CurveFloat.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ScopeRWLock.h"
#include "UI/PFThermalWindow.h"
#include "Space/PFSpaceSubsystem.h"
#include "UObject/UnrealType.h"

namespace
{
	FRWLock ServedLock;
	TSet<const AFGBuildableManufacturer*> Served;          // accumulateurs qui ont un piège contre eux
}

// ===================================================== Piège magnétique
APFMagneticTrap::APFMagneticTrap()
{
	Storage = CreateDefaultSubobject<UFGInventoryComponent>(TEXT("Storage"));
}

void APFMagneticTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFMagneticTrap, StoredCount);
	DOREPLIFETIME(APFMagneticTrap, bTrapPowered);
	DOREPLIFETIME(APFMagneticTrap, bLinked);
	DOREPLIFETIME(APFMagneticTrap, LinkedAccumulator);
}

bool APFMagneticTrap::IsReallyPowered() const
{
	// Comme le radiateur (2026-12-14) et les machines du mod (pc89) : HasPower() seul peut être vrai sans câble.
	if (!HasPower()) { return false; }
	const UFGPowerInfoComponent* Info = GetPowerInfo();
	return !Info || (Info->IsConnected() && Info->HasPower());
}

bool APFMagneticTrap::IsAccumulator(const AActor* Actor)
{
	return Actor && Actor->IsA<AFGBuildableManufacturer>() && Actor->GetClass()->GetName().Contains(TEXT("Accumulateur"));
}

bool APFMagneticTrap::MakesAntimatter(const AFGBuildableManufacturer* Machine)
{
	const TSubclassOf<UFGRecipe> Recipe = Machine ? Machine->GetCurrentRecipe() : nullptr;
	return Recipe && Recipe->IsChildOf(UPFRecipe_Antimatiere::StaticClass());
}

bool APFMagneticTrap::IsWaitingForTrap(const AFGBuildableManufacturer* Machine)
{
	if (!MakesAntimatter(Machine) || !Machine->HasAuthority()) { return false; }
	FReadScopeLock Read(ServedLock);
	return !Served.Contains(Machine);
}

void APFMagneticTrap::SetServedAccumulators(TSet<const AFGBuildableManufacturer*>&& Machines)
{
	FWriteScopeLock Write(ServedLock);
	Served = MoveTemp(Machines);
}

void APFMagneticTrap::UpdateNormalOutputs(AFGBuildableManufacturer* Machine)
{
	UFGInventoryComponent* Output = Machine->GetOutputInventory();
	if (!Output) { return; }
	// Un raccord sans inventaire ne donne rien au tapis branché dessus (Factory_Internal_PeekOutputInventory du jeu).
	const bool bClosed = MakesAntimatter(Machine);
	TInlineComponentArray<UFGFactoryConnectionComponent*> Belts(Machine);
	for (UFGFactoryConnectionComponent* Belt : Belts)
	{
		if (!Belt || Belt->GetDirection() != EFactoryConnectionDirection::FCD_OUTPUT) { continue; }
		if (bClosed && Belt->GetInventory()) { Belt->SetInventory(nullptr); }
		else if (!bClosed && !Belt->GetInventory()) { Belt->SetInventory(Output); }
	}
}

bool APFMagneticTrap::IsAgainst(const AActor* Accumulator) const
{
	return Accumulator && FVector::DistSquared(GetAttachTransform(Accumulator).GetLocation(), GetActorLocation()) < FMath::Square(PFBalance::TrapLinkTolerance);
}

FTransform APFMagneticTrap::GetAttachTransform(const AActor* Accumulator)
{
	const FTransform Local(FRotator(0.f, PFBalance::TrapAttachYaw, 0.f), PFBalance::TrapAttachOffset);
	return Local * Accumulator->GetActorTransform();
}

void APFMagneticTrap::TryLinkAccumulator()
{
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { return; }
	TArray<AFGBuildableManufacturer*> Machines;
	Buildables->GetTypedBuildable<AFGBuildableManufacturer>(Machines);
	for (AFGBuildableManufacturer* Machine : Machines)
	{
		if (IsAccumulator(Machine) && IsAgainst(Machine))
		{
			LinkedAccumulator = Machine;
			UE_LOG(LogProjetFusion, Display, TEXT("[Antimatière] %s rattaché à %s"), *GetName(), *Machine->GetName());
			return;
		}
	}
}

void APFMagneticTrap::LinkPower(AFGBuildableManufacturer* Accumulator)
{
	UFGPowerConnectionComponent* Mine = FindComponentByClass<UFGPowerConnectionComponent>();
	UFGPowerConnectionComponent* Theirs = Accumulator ? Accumulator->FindComponentByClass<UFGPowerConnectionComponent>() : nullptr;
	if (!Mine || !Theirs || Mine->HasHiddenConnection(Theirs)) { return; }
	Mine->AddHiddenConnection(Theirs);
	UE_LOG(LogProjetFusion, Display, TEXT("[Antimatière] %s : prise reliée à celle de %s (500 MW par son câble)"), *GetName(), *Accumulator->GetName());
}

void APFMagneticTrap::UpdateLinkVisual()
{
	if (!bLinked)
	{
		if (LinkMesh)
		{
			LinkMesh->SetVisibility(false);
			LinkMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return;
	}
	if (!LinkMesh)
	{
		static const TCHAR* Path = TEXT("/ProjetFusion/Buildings/PiegeMagnetique/mesh/SM_PiegeMagnetique_Liaison.SM_PiegeMagnetique_Liaison");
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		USceneComponent* Root = GetRootComponent();
		if (!Mesh || !Root)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Antimatière] maillage absent : %s (à importer depuis Modeles3D/Machines/PiegeMagnetique/)"), Path);
			return;
		}
		// Même repère que le maillage du piège (Location 0, Rotation 0 dans le Blueprint).
		LinkMesh = NewObject<UStaticMeshComponent>(this, TEXT("LiaisonAccumulateur"));
		LinkMesh->SetMobility(EComponentMobility::Movable);
		LinkMesh->SetStaticMesh(Mesh);
		LinkMesh->SetupAttachment(Root);
		LinkMesh->SetRelativeTransform(FTransform::Identity);
		LinkMesh->SetCollisionProfileName(TEXT("BlockAll"));
		LinkMesh->RegisterComponent();
	}
	LinkMesh->SetVisibility(true);
	LinkMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

int32 APFMagneticTrap::GetTrapCapacity() const
{
	return PFBalance::MagneticTrapCapacity;
}

void APFMagneticTrap::BeginPlay()
{
	Super::BeginPlay();
	// Fenêtre du piège (25/12), quel que soit le réglage du Blueprint : comme pour les modules de foreuse.
	if (const FSoftClassProperty* WidgetProp = FindFProperty<FSoftClassProperty>(AFGBuildable::StaticClass(), TEXT("mInteractWidgetSoftClass")))
	{
		WidgetProp->SetPropertyValue_InContainer(this, FSoftObjectPtr(UPFThermalWindow::StaticClass()));
	}
	if (const FBoolProperty* Useable = FindFProperty<FBoolProperty>(AFGBuildable::StaticClass(), TEXT("mIsUseable"))) { Useable->SetPropertyValue_InContainer(this, true); }

	if (Storage)
	{
		if (Storage->GetSizeLinear() < 1) { Storage->Resize(1); }
		Storage->AddArbitrarySlotSize(0, PFBalance::MagneticTrapCapacity);
	}

	TArray<UFGFactoryConnectionComponent*> Belts;
	GetComponents<UFGFactoryConnectionComponent>(Belts);
	for (UFGFactoryConnectionComponent* Belt : Belts)
	{
		if (!Belt) { continue; }
		if (Belt->GetDirection() == EFactoryConnectionDirection::FCD_OUTPUT && Storage)
		{
			Belt->SetInventory(Storage);
			Belt->SetInventoryAccessIndex(-1);
		}
		else if (Belt->GetDirection() == EFactoryConnectionDirection::FCD_INPUT)
		{
			BeltInputs.Add(Belt);
		}
	}
	// Pas d'entrée tapis depuis le 16/12 : l'antimatière vient de l'accumulateur rattaché.
	// Pas de poteau électrique non plus : la prise est cachée (on ne peut pas y brancher de câble), elle sera reliée à
	// celle de l'accumulateur (LinkPower).
	if (UFGPowerConnectionComponent* Plug = FindComponentByClass<UFGPowerConnectionComponent>()) { Plug->SetIsHidden(true); }
}

void APFMagneticTrap::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority() || !Storage) { return; }

	// Entrée : uniquement de l'antimatière (le reste attend sur le tapis). On ne touche qu'à nos propres objets (sûr en parallèle).
	const TSubclassOf<UFGItemDescriptor> Antimatter = UPFDesc_Antimatiere::StaticClass();
	for (UFGFactoryConnectionComponent* Input : BeltInputs)
	{
		if (!Input || !Input->IsConnected()) { continue; }
		if (Storage->GetNumItems(Antimatter) >= PFBalance::MagneticTrapCapacity) { return; }
		FInventoryItem Item;
		float Offset = 0.f;
		if (Input->Factory_GrabOutput(Item, Offset, Antimatter))
		{
			Storage->AddStack(FInventoryStack(1, Item.GetItemClass()), true);
		}
	}
}

int32 APFMagneticTrap::GameThreadUpdate()
{
	// Rattachement à l'accumulateur (au chargement, à la construction, après le démontage de l'accumulateur).
	const double Now = GetWorld()->GetTimeSeconds();
	if (!LinkedAccumulator.IsValid() && Now >= NextLinkTry)
	{
		NextLinkTry = Now + 5.0;
		TryLinkAccumulator();
	}
	const bool bNowLinked = LinkedAccumulator.IsValid();
	if (bNowLinked != bLinked)
	{
		bLinked = bNowLinked;
		UpdateLinkVisual();   // serveur (les clients passent par OnRep_Linked)
	}

	if (AFGBuildableManufacturer* Linked = LinkedAccumulator.Get()) { LinkPower(Linked); }

	// L'antimatière de l'accumulateur entre dans le piège, seulement s'il est alimenté (sinon elle reste dans l'accumulateur).
	AFGBuildableManufacturer* Accumulator = LinkedAccumulator.Get();
	UFGInventoryComponent* Source = Accumulator ? Accumulator->GetOutputInventory() : nullptr;
	// GetSizeLinear > 0 : inventaire de l'accumulateur pas encore créé juste après sa pose (crash du 15/12 13:38, pc88).
	const bool bPowered = IsReallyPowered();
	if (Source && Source->GetSizeLinear() > 0 && Storage && Storage->GetSizeLinear() > 0 && bPowered)
	{
		const TSubclassOf<UFGItemDescriptor> Antimatter = UPFDesc_Antimatiere::StaticClass();
		const int32 Room = PFBalance::MagneticTrapCapacity - Storage->GetNumItems(Antimatter);
		const int32 Moved = FMath::Min(Room, Source->GetNumItems(Antimatter));
		if (Moved > 0)
		{
			Storage->AddStack(FInventoryStack(Moved, Antimatter), true);
			Source->Remove(Antimatter, Moved);
		}
	}

	StoredCount = Storage ? Storage->GetNumItems(UPFDesc_Antimatiere::StaticClass()) : 0;
	bTrapPowered = bPowered;
	return StoredCount;
}

void APFMagneticTrap::DestroyAntimatter()
{
	if (Storage) { Storage->Empty(); }
	StoredCount = 0;
}

// ===================================================== Catapulte orbitale
void APFOrbitalCatapult::BeginPlay()
{
	// Une courbe par machine, à la place de celle du Blueprint (pic au milieu du cycle). Toujours quatre clés, de 0 à 1 : seuls leurs temps changent.
	UCurveFloat* Curve = NewObject<UCurveFloat>(this, NAME_None, RF_Transient);
	for (const FVector2f& Key : { FVector2f(0.f, 0.f), FVector2f(0.5f, 1.f), FVector2f(0.6f, 0.f), FVector2f(1.f, 0.f) })
	{
		Curve->FloatCurve.SetKeyInterpMode(Curve->FloatCurve.AddKey(Key.X, Key.Y), RCIM_Linear);
	}
	mPowerConsumptionCurve = Curve;
	AimPowerCurve();
	Super::BeginPlay();
}

void APFOrbitalCatapult::AimPowerCurve()
{
	const TSubclassOf<UFGRecipe> Recipe = GetCurrentRecipe();
	if (!Recipe || !mPowerConsumptionCurve || mPowerConsumptionCurve->FloatCurve.Keys.Num() != 4) { return; }
	const float Cycle = FMath::Max(GetProductionCycleTime(), 1.f);
	const float Launch = FMath::Clamp(PlanFlight(Cycle, !Recipe->IsChildOf(UPFRecipe_LancementCapsule::StaticClass())).Launch / Cycle, 0.01f, 0.99f);
	TArray<FRichCurveKey>& Keys = mPowerConsumptionCurve->FloatCurve.Keys;
	Keys[1].Time = Launch;
	Keys[2].Time = Launch + FMath::Min(0.005f, 0.5f * (1.f - Launch));     // retour au minimum en 3 s sur un cycle de 10 min
}

void APFOrbitalCatapult::Factory_StartProducing()
{
	AimPowerCurve();
	Super::Factory_StartProducing();
}

void APFOrbitalCatapult::Factory_TickProducing(float dt)
{
	AimPowerCurve();
	Super::Factory_TickProducing(dt);
	// Fin de cycle = la progression repart de zéro. Lancement de capsule : la caisse est posée sur le thread de jeu.
	const float Progress = GetProductionProgress();
	const TSubclassOf<UFGRecipe> Recipe = GetCurrentRecipe();
	if (Progress + 0.5f < LastProgress && Recipe && Recipe->IsChildOf(UPFRecipe_LancementCapsule::StaticClass()))
	{
		PendingLaunches.Increment();
	}
	LastProgress = Progress;
}

void APFOrbitalCatapult::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFOrbitalCatapult, Flights);
}

APFOrbitalCatapult::FFlightPlan APFOrbitalCatapult::PlanFlight(float Cycle, bool bReturns)
{
	FFlightPlan Plan;
	Plan.Return = Cycle;
	if (!bReturns)
	{
		Plan.Launch = FMath::Max(0.5f * Cycle, Cycle - 8.f);
		return Plan;
	}
	Plan.Launch = FMath::Clamp(0.25f * Cycle, 6.f, 45.f);
	Plan.Descent = FMath::Clamp(0.3f * Cycle, 6.f, 40.f);
	Plan.Slide = FMath::Min(5.f, 0.05f * Cycle);
	Plan.Return = Cycle - Plan.Slide - Plan.Descent;
	return Plan;
}

int32 APFOrbitalCatapult::UpdateFlights(float Dt)
{
	int32 Landed = 0;
	for (int32 Index = Flights.Num() - 1; Index >= 0; --Index)
	{
		Flights[Index] -= Dt;
		if (Flights[Index] <= 0.f) { Flights.RemoveAt(Index); ++Landed; }
	}
	for (int32 New = PendingLaunches.Set(0); New > 0; --New) { Flights.Add(PFBalance::CapsuleFlightSeconds); }
	return Landed;
}

void APFOrbitalCatapult::Dismantle_Implementation()
{
	// Capsules en l'air quand on démonte la catapulte : elles retombent tout de suite, rien n'est perdu.
	if (HasAuthority())
	{
		if (APFSpaceSubsystem* Space = APFSpaceSubsystem::Get(this))
		{
			for (int32 Left = Flights.Num() + PendingLaunches.Set(0); Left > 0; --Left) { Space->LandCapsule(this); }
		}
		Flights.Reset();
	}
	Super::Dismantle_Implementation();
}

bool APFOrbitalCatapult::AssignOutputAccessIndices(TSubclassOf<UFGRecipe> Recipe)
{
	if (Recipe && UFGRecipe::GetProducts(Recipe).Num() == 0) { return true; }
	return Super::AssignOutputAccessIndices(Recipe);
}
