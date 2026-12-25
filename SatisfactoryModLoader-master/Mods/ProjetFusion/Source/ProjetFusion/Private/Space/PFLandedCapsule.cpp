#include "Space/PFLandedCapsule.h"
#include "Core/PFBalance.h"
#include "Core/PFText.h"
#include "Space/PFSpaceSubsystem.h"
#include "World/PFSitesSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGActorRepresentationManager.h"
#include "FGCrate.h"
#include "Resources/FGResourceDeposit.h"
#include "Resources/FGResourceNode.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const FLinearColor BeaconOrange(1.f, 0.28f, 0.03f, 1.f);
	constexpr float BeamHeight = 12000.f;      // cm
	constexpr float NearPlayer = 20000.f;      // cm : un joueur aussi près a le terrain chargé
	constexpr int32 MaxBlindChecks = 15;
}

APFLandedCapsule::APFLandedCapsule()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);              // la balise descend au sol quand le terrain est chargé
	SetNetUpdateFrequency(1.f);
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
	auto Part = [this](const TCHAR* Name, const FVector& Where, const FRotator& Turn, const FVector& Scale)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetRelativeLocationAndRotation(Where, Turn);
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Mesh;
	};
	// À côté de la caisse, pour ne jamais la cacher. L'origine est au sol.
	Capsule = Part(TEXT("Capsule"), FVector(330.f, 0.f, -18.f), FRotator(0.f, 35.f, 0.f), FVector(3.f));
	Beacon = Part(TEXT("Balise"), FVector(120.f, 210.f, 0.f), FRotator::ZeroRotator, FVector(1.6f));
	Beam = Part(TEXT("Faisceau"), FVector(120.f, 210.f, 200.f + BeamHeight * 0.5f), FRotator::ZeroRotator, FVector(0.12f, 0.12f, BeamHeight / 100.f));
	Beam->SetCastShadow(false);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Eclats"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(120.f, 210.f, 190.f));
	Light->IntensityUnits = ELightUnits::Candelas;
	Light->Intensity = 0.f;
	Light->LightColor = FColor(255, 120, 24);
	Light->AttenuationRadius = 2500.f;
	Light->CastShadows = false;
}

void APFLandedCapsule::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFLandedCapsule, bLanded);
	DOREPLIFETIME(APFLandedCapsule, bPlaced);
}

// ------------------------------------------------------------------ Vol et chute
void APFLandedCapsule::Launch(AActor* InLauncher, float InFallIn, const FVector& NodeLocation)
{
	Launcher = InLauncher;
	FallIn = InFallIn;
	Anchor = NodeLocation;
	bLanded = false;
	bPlaced = false;
	bCrateMade = false;
}

void APFLandedCapsule::SetFallIn(float Seconds)
{
	const bool bNewText = Minutes(Seconds) != Minutes(FallIn);
	FallIn = Seconds;
	if (bNewText) { UpdateRepresentation(); }
}

void APFLandedCapsule::Land()
{
	if (bLanded) { return; }
	bLanded = true;
	Launcher = nullptr;
	FallIn = 0.f;
	TryPlaceCrate();
	UpdateRepresentation();
	ForceNetUpdate();
}

void APFLandedCapsule::FindAnchor()
{
	const FVector Here = GetActorLocation();
	double Best = TNumericLimits<double>::Max();
	for (TActorIterator<AFGResourceNode> It(GetWorld()); It; ++It)
	{
		if (It->IsA<AFGResourceDeposit>()) { continue; }
		const double Distance = FVector::DistSquared2D(It->GetActorLocation(), Here);
		if (Distance < Best) { Best = Distance; Anchor = It->GetActorLocation(); }
	}
	if (Anchor.IsZero()) { Anchor = Here; }
	SetActorLocation(FVector(Here.X, Here.Y, Anchor.Z));
	UpdateRepresentation();
	UE_LOG(LogProjetFusion, Display, TEXT("[Capsule] ancienne capsule en %s : hauteur du sol prise au gisement %s"), *Here.ToString(), *Anchor.ToString());
}

void APFLandedCapsule::TryPlaceCrate()
{
	if (Anchor.IsZero()) { FindAnchor(); }
	// Le terrain n'est chargé qu'autour des joueurs : on attend qu'il y en ait un.
	const FVector Here = GetActorLocation();
	bool bPlayerNear = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (Pawn && FVector::Dist2D(Pawn->GetActorLocation(), Here) < NearPlayer) { bPlayerNear = true; break; }
	}
	if (!bPlayerNear) { BlindChecks = 0; return; }

	FVector Ground;
	const bool bFound = PFGround::FindOpenSpot(GetWorld(), Anchor, Here, Ground);
	if (!bFound)
	{
		if (++BlindChecks < MaxBlindChecks) { return; }
		Ground = Anchor + FVector(0.f, 0.f, 100.f);     // rien de libre autour (usine, eau) : sur le gisement lui-même
	}
	AFGCrate* OldCrate = Crate;
	AFGCrate* NewCrate = APFSpaceSubsystem::SpawnCapsuleCrate(GetWorld(), Ground + FVector(0.f, 0.f, 50.f), OldCrate);
	if (!NewCrate) { return; }
	Crate = NewCrate;
	bCrateMade = true;
	bPlaced = true;
	bCrateMarkRemoved = false;
	if (IsValid(OldCrate)) { OldCrate->Destroy(); }
	SetActorLocation(Ground);
	UpdateRepresentation();
	ForceNetUpdate();
	UE_LOG(LogProjetFusion, Display, TEXT("[Capsule] caisse posée en %s (%s, gisement en %s)"), *Ground.ToString(), bFound ? TEXT("sol vérifié") : TEXT("aucun sol libre, sur le gisement"), *Anchor.ToString());
}

// ------------------------------------------------------------------ Carte et boussole
bool APFLandedCapsule::AddAsRepresentation()
{
	AFGActorRepresentationManager* Manager = HasAuthority() ? AFGActorRepresentationManager::Get(GetWorld()) : nullptr;
	return Manager && Manager->CreateAndAddNewRepresentation(this) != nullptr;
}

bool APFLandedCapsule::UpdateRepresentation()
{
	AFGActorRepresentationManager* Manager = HasAuthority() ? AFGActorRepresentationManager::Get(GetWorld()) : nullptr;
	return Manager && Manager->UpdateRepresentationOfActor(this);
}

bool APFLandedCapsule::RemoveAsRepresentation()
{
	AFGActorRepresentationManager* Manager = HasAuthority() ? AFGActorRepresentationManager::Get(GetWorld()) : nullptr;
	return Manager && Manager->RemoveRepresentationOfActor(this);
}

UTexture2D* APFLandedCapsule::GetActorRepresentationTexture() { return MapIcon; }
UMaterialInterface* APFLandedCapsule::GetActorRepresentationCompassMaterial() { return CompassMaterial; }

FText APFLandedCapsule::GetActorRepresentationText()
{
	return FText::FromString(bLanded ? FString(PF_TR(TEXT("Capsule orbitale"), TEXT("Orbital capsule")))
		: PF_PRINTF(TEXT("Capsule orbitale : chute dans %d min"), TEXT("Orbital capsule: landing in %d min"), Minutes(FallIn)));
}

void APFLandedCapsule::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed) { RemoveAsRepresentation(); }
	Super::EndPlay(EndPlayReason);
}

void APFLandedCapsule::BeginPlay()
{
	Super::BeginPlay();
	MapIcon = LoadObject<UTexture2D>(nullptr, TEXT("/ProjetFusion/Icons/T_CapsuleOrbitale.T_CapsuleOrbitale"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!MapIcon) { MapIcon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FactoryGame/Interface/UI/Assets/Map/MapCompass_Icon_lootcrate.MapCompass_Icon_lootcrate"), nullptr, LOAD_NoWarn | LOAD_Quiet); }
	CompassMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FactoryGame/Interface/UI/Minimap/IconMaterials/MI_CompassIcon_Crate.MI_CompassIcon_Crate"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	AddAsRepresentation();
	if (GetNetMode() == NM_DedicatedServer) { return; }
	auto Load = [](const TCHAR* Path) { return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };
	Capsule->SetStaticMesh(Load(TEXT("/ProjetFusion/Items/SM_CapsuleCassee.SM_CapsuleCassee")));
	Beacon->SetStaticMesh(Load(TEXT("/ProjetFusion/Items/SM_Balise.SM_Balise")));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, PFBalance::CableEffectMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (UStaticMesh* Rod = Glow ? Load(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")) : nullptr)
	{
		Beam->SetStaticMesh(Rod);
		UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Glow, Beam);
		Mat->SetVectorParameterValue(TEXT("Couleur"), BeaconOrange);
		Mat->SetScalarParameterValue(TEXT("Intensite"), 1.2f);
		Beam->SetMaterial(0, Mat);
	}
}

void APFLandedCapsule::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		// Deux éclats courts toutes les deux secondes, comme un feu de détresse.
		const float Beat = FMath::Fmod(static_cast<float>(GetWorld()->GetTimeSeconds()), 2.f);
		const bool bFlash = Beat < 0.12f || (Beat > 0.3f && Beat < 0.42f);
		Capsule->SetVisibility(bPlaced);
		Beacon->SetVisibility(bPlaced);
		Light->SetIntensity(bPlaced && bFlash ? 900.f : 0.f);
		Beam->SetVisibility(bLanded && (bFlash || Beat < 1.f));
	}
	if (!HasAuthority()) { return; }
	CheckTimer -= DeltaSeconds;
	if (CheckTimer > 0.f) { return; }
	CheckTimer = 1.f;
	if (!bLanded) { return; }
	if (bCrateMade && !IsValid(Crate)) { Destroy(); return; }     // caisse vidée : le jeu l'enlève, la balise s'éteint
	if (!bPlaced) { TryPlaceCrate(); }
	if (IsValid(Crate) && !bCrateMarkRemoved && UpdateRepresentation())
	{
		// Un seul repère : le nôtre est bien là, celui de la caisse ferait doublon au même endroit.
		bCrateMarkRemoved = true;
		Crate->RemoveAsRepresentation();
	}
}
