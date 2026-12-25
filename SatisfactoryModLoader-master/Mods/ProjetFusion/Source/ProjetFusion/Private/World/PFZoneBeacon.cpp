#include "World/PFZoneBeacon.h"
#include "Components/SceneComponent.h"
#include "Core/PFBalance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FGCharacterPlayer.h"
#include "FGGasPillar.h"
#include "FGMapArea.h"
#include "World/PFMapArea.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

APFZoneBeacon::APFZoneBeacon()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetHidden(true);
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

APFZoneBeacon_Ici::APFZoneBeacon_Ici()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void APFZoneBeacon_Ici::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Who.IsValid()) { Destroy(); return; }
	Follow();
}

void APFZoneBeacon_Ici::Follow()
{
	const APawn* Pawn = Who.Get();
	if (!Pawn) { return; }
	FVector Eyes;
	FRotator Look;
	Pawn->GetActorEyesViewPoint(Eyes, Look);
	SetActorLocation(Eyes + Look.Vector() * 200.0);
}

APFZoneBeacon_Ici* APFZoneBeacon_Ici::For(APawn* Pawn)
{
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	APFZoneBeacon_Ici* Mine = nullptr;
	for (TActorIterator<APFZoneBeacon_Ici> It(World); It; ++It) { if (It->Who.Get() == Pawn) { Mine = *It; break; } }
	if (!Mine)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Mine = World->SpawnActor<APFZoneBeacon_Ici>(APFZoneBeacon_Ici::StaticClass(), FTransform(Pawn->GetActorLocation()), Params);
		if (Mine) { Mine->Who = Pawn; }
	}
	if (Mine) { Mine->Follow(); }
	return Mine;
}

namespace
{
	/** Est-on dans la zone cherchée ? Marais : la région de la carte. Gaz toxique : assez près d'un pilier pour qu'un collecteur capte. */
	bool IsInScannedZone(UWorld* World, const FVector& Where, const TSubclassOf<AActor>& Wanted)
	{
		if (Wanted == APFZoneBeacon_Helium::StaticClass())
		{
			const TSubclassOf<UFGMapArea> Area = PFGetMapAreaAt(World, Where);
			return Area && GetNameSafe(Area).Contains(PFBalance::HeliumAreaKeyword);
		}
		if (Wanted == APFZoneBeacon_Toxique::StaticClass())
		{
			for (TActorIterator<AFGGasPillar> It(World); It; ++It)
			{
				if (FVector::DistSquared(It->GetActorLocation(), Where) <= FMath::Square(PFBalance::GasSiteRadius)) { return true; }
			}
		}
		return false;
	}
}

FScannableActorDetails UPFScanZoneDetails::FindClosestRelevantActor(UWorld* World, const FVector& ScanLocation, const float MaxRangeSquare, TSubclassOf<AActor> ActorClassToScanFor) const
{
	AActor* Best = nullptr;
	float BestSq = MaxRangeSquare > 0.f ? MaxRangeSquare : TNumericLimits<float>::Max();
	if (World && ActorClassToScanFor)
	{
		if (IsInScannedZone(World, ScanLocation, ActorClassToScanFor))
		{
			// Le scanner est tenu par un joueur : le plus proche du point cherché.
			for (TActorIterator<AFGCharacterPlayer> Player(World); Player; ++Player)
			{
				if (FVector::DistSquared(Player->GetActorLocation(), ScanLocation) > FMath::Square(500.0)) { continue; }
				if (APFZoneBeacon_Ici* Here = APFZoneBeacon_Ici::For(*Player)) { return FScannableActorDetails(Here); }
			}
		}
		for (TActorIterator<APFZoneBeacon> It(World); It; ++It)
		{
			if (!It->IsA(ActorClassToScanFor)) { continue; }
			const float DistSq = FVector::DistSquared(It->GetActorLocation(), ScanLocation);
			if (DistSq < BestSq) { BestSq = DistSq; Best = *It; }
		}
	}
	return Best ? FScannableActorDetails(Best) : FScannableActorDetails();
}

void UPFZoneDescBase::PFSetScanner(TSubclassOf<AActor> BeaconClass, const FColor& LightColor)
{
	mClassToScanFor = BeaconClass.Get();
	mCustomScannableDetails = UPFScanZoneDetails::StaticClass();
	mScannableType = EScannableActorType::RTWOT_Default;
	mScannerLightColor = LightColor;
}

UPFDesc_ZoneToxique::UPFDesc_ZoneToxique()
{
	IconName = TEXT("GazToxique");
	PFSetup(LOCTEXT("ZoneToxique", "Zone de gaz toxique"), LOCTEXT("ZoneToxique_D", "Piliers de gaz toxique : un collecteur de gaz posé à moins de 30 m capte du gaz toxique."),
		EResourceForm::RF_SOLID, EStackSize::SS_ONE, FColor(150, 200, 60));
	PFSetScanner(APFZoneBeacon_Toxique::StaticClass(), FColor(150, 200, 60));
}

UPFDesc_ZoneHelium::UPFDesc_ZoneHelium()
{
	IconName = TEXT("GazHelium");
	PFSetup(LOCTEXT("ZoneHelium", "Zone d'hélium (marais)"), LOCTEXT("ZoneHelium_D", "Marais : un collecteur de gaz posé n'importe où dans la région capte du gaz riche en hélium."),
		EResourceForm::RF_SOLID, EStackSize::SS_ONE, FColor(240, 220, 160));
	PFSetScanner(APFZoneBeacon_Helium::StaticClass(), FColor(240, 220, 160));
}

#undef LOCTEXT_NAMESPACE
