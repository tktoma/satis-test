#include "World/PFZoneBeacon.h"
#include "Components/SceneComponent.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

APFZoneBeacon::APFZoneBeacon()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetHidden(true);
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FScannableActorDetails UPFScanZoneDetails::FindClosestRelevantActor(UWorld* World, const FVector& ScanLocation, const float MaxRangeSquare, TSubclassOf<AActor> ActorClassToScanFor) const
{
	AActor* Best = nullptr;
	float BestSq = MaxRangeSquare > 0.f ? MaxRangeSquare : TNumericLimits<float>::Max();
	if (World && ActorClassToScanFor)
	{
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
