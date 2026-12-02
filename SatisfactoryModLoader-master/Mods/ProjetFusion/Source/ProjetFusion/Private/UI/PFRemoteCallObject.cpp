#include "UI/PFRemoteCallObject.h"
#include "Buildables/FGBuildableFactory.h"
#include "Net/UnrealNetwork.h"

void UPFRemoteCallObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPFRemoteCallObject, bDummy);
}

void UPFRemoteCallObject::Server_SetPotential_Implementation(AFGBuildableFactory* Factory, float Potential)
{
	ApplyPotential(Factory, Potential);
}

void UPFRemoteCallObject::ApplyPotential(AFGBuildableFactory* Factory, float Potential)
{
	if (!IsValid(Factory) || !Factory->GetCanChangePotential() || !FMath::IsFinite(Potential)) { return; }
	const float Min = Factory->GetCurrentMinPotential();
	const float Max = FMath::Max(Factory->GetCurrentMaxPotential(), Min);
	Factory->SetPendingPotential(FMath::Clamp(Potential, Min, Max));
}
