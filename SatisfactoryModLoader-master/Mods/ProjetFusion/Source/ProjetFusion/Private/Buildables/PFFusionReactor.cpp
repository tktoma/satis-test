#include "Buildables/PFFusionReactor.h"
#include "Content/PFItems.h"
#include "PFBalance.h"
#include "FGPowerInfoComponent.h"
#include "Net/UnrealNetwork.h"

APFFusionReactor::APFFusionReactor()
{
	mPowerProduction = PFBalance::FusionPowerMW;
	mDefaultFuelClasses = { TSoftClassPtr<UFGItemDescriptor>(UPFDesc_PastilleFusion::StaticClass()) };
	mRequiresSupplementalResource = true;
	mSupplementalResourceClass = UPFDesc_Helium::StaticClass();
	// Débit d'hélium : à ajuster dans le Blueprint (mSupplementalToPowerRatio), voir le README.
}

void APFFusionReactor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFFusionReactor, bPlasmaLit);
	DOREPLIFETIME(APFFusionReactor, IgnitionTime);
}

float APFFusionReactor::GetIgnitionProgress() const
{
	return bPlasmaLit ? 1.f : FMath::Clamp(IgnitionTime / PFBalance::FusionIgnitionTime, 0.f, 1.f);
}

bool APFFusionReactor::CanStartPowerProduction_Implementation() const
{
	return bPlasmaLit && Super::CanStartPowerProduction_Implementation();
}

void APFFusionReactor::Factory_StopPowerProduction_Implementation()
{
	Super::Factory_StopPowerProduction_Implementation();
	// Plus de combustible ou plus d'hélium : le plasma s'éteint, sans danger.
	bPlasmaLit = false;
	IgnitionTime = 0.f;
}

void APFFusionReactor::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority() || bPlasmaLit) { return; }

	UFGPowerInfoComponent* Power = GetPowerInfo();
	// L'allumage ne démarre que si la centrale a de quoi tourner (pastilles + hélium).
	const bool bReady = Super::CanStartPowerProduction_Implementation();
	if (!bReady)
	{
		IgnitionTime = 0.f;
		if (Power) { Power->SetTargetConsumption(0.f); }
		return;
	}

	// Pendant l'allumage, la centrale demande 1 500 MW au réseau.
	// L'allumage progresse dans tous les cas : si le réseau est trop faible, ses fusibles sauteront,
	// ce qui reste la punition prévue, sans risque de bloquer la centrale pour toujours.
	if (Power) { Power->SetTargetConsumption(PFBalance::FusionIgnitionPowerMW); }
	IgnitionTime += dt;

	if (IgnitionTime >= PFBalance::FusionIgnitionTime)
	{
		bPlasmaLit = true;
		if (Power) { Power->SetTargetConsumption(0.f); }
	}
}
