#include "UI/PFRemoteCallObject.h"
#include "Buildables/FGBuildableFactory.h"
#include "Net/UnrealNetwork.h"
#include "Heat/PFShardUtils.h"
#include "FGPlayerController.h"
#include "FGCharacterPlayer.h"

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

UFGInventoryComponent* UPFRemoteCallObject::GetPlayerInventory() const
{
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOuter());
	const AFGCharacterPlayer* Character = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
	return Character ? Character->GetInventory() : nullptr;
}

void UPFRemoteCallObject::Server_AddShard_Implementation(AFGBuildableFactory* Factory)
{
	PFShardUtils::AddShard(Factory, GetPlayerInventory());
}

void UPFRemoteCallObject::Server_RemoveShard_Implementation(AFGBuildableFactory* Factory)
{
	if (PFShardUtils::RemoveShard(Factory, GetPlayerInventory()))
	{
		// La vitesse réglée ne doit pas dépasser ce que permettent les shards restants.
		ApplyPotential(Factory, Factory->GetPendingPotential());
	}
}
