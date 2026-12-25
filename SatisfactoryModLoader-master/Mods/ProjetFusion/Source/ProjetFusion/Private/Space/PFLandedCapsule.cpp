#include "Space/PFLandedCapsule.h"
#include "Core/PFBalance.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGCrate.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FLinearColor BeaconOrange(1.f, 0.28f, 0.03f, 1.f);
	constexpr float BeamHeight = 12000.f;      // cm
}

APFLandedCapsule::APFLandedCapsule()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	bAlwaysRelevant = true;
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

void APFLandedCapsule::SetCrate(AFGCrate* NewCrate) { Crate = NewCrate; }

void APFLandedCapsule::BeginPlay()
{
	Super::BeginPlay();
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
		Light->SetIntensity(bFlash ? 900.f : 0.f);
		Beam->SetVisibility(bFlash || Beat < 1.f);
	}
	if (!HasAuthority()) { return; }
	CheckTimer -= DeltaSeconds;
	if (CheckTimer > 0.f) { return; }
	CheckTimer = 1.f;
	if (!IsValid(Crate)) { Destroy(); }     // caisse vidée : le jeu l'enlève, la balise s'éteint
}
