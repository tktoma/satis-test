#include "UI/PFRemoteCallObject.h"
#include "UI/PFLaserPanelWidget.h"
#include "Buildables/FGBuildableFactory.h"
#include "Net/UnrealNetwork.h"
#include "Thermal/PFShardUtils.h"
#include "FGDriveablePawn.h"
#include "FGPlayerController.h"
#include "FGCharacterPlayer.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Resources/FGItemDescriptor.h"
#include "Trains/PFFluidTanks.h"
#include "Equipment/PFPlayerBattery.h"
#include "Trains/PFPortFilterSubsystem.h"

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
	// Foreuse et extracteur laser : pas de shards, 100 % au plus.
	const float Max = UPFLaserPanelWidget::IsLaser(Factory) ? FMath::Max(1.f, Min) : FMath::Max(Factory->GetCurrentMaxPotential(), Min);
	Factory->SetPendingPotential(FMath::Clamp(Potential, Min, Max));
}

UFGInventoryComponent* UPFRemoteCallObject::GetPlayerInventory() const
{
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOuter());
	const AFGCharacterPlayer* Character = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
	return Character ? Character->GetInventory() : nullptr;
}

void UPFRemoteCallObject::Server_SetPortFilter_Implementation(AFGBuildableTrainPlatformCargo* Platform, int32 Port, TSubclassOf<UFGItemDescriptor> Item)
{
	if (APFPortFilterSubsystem* Filters = APFPortFilterSubsystem::Get(this)) { Filters->SetFilter(Platform, Port, Item); }
}

void UPFRemoteCallObject::Server_FlushTank_Implementation(AActor* Holder, int32 Tank)
{
	FPFFluidTanks::Flush(Holder, Tank);
}

void UPFRemoteCallObject::Server_SetPackFirst_Implementation(bool bPackFirst)
{
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOuter());
	if (APFPlayerBattery* Battery = APFPlayerBattery::Find(Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr)) { Battery->SetPackFirst(bPackFirst); }
}

void UPFRemoteCallObject::Server_SetVehicleDrive_Implementation(uint8 Gear, bool bTurbo)
{
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOuter());
	const AFGDriveablePawn* Vehicle = Controller ? Cast<AFGDriveablePawn>(Controller->GetPawn()) : nullptr;
	if (APFPlayerBattery* Battery = APFPlayerBattery::Find(Vehicle ? Vehicle->GetDriver() : nullptr)) { Battery->SetVehicleDrive(Gear, bTurbo); }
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
