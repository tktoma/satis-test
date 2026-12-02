#include "Heat/PFHeatLibrary.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableFactory.h"

FPFMachineHeat UPFHeatLibrary::GetMachineHeat(AFGBuildableFactory* Machine)
{
	const APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Machine);
	return (Heat && Machine) ? Heat->GetHeat(Machine) : FPFMachineHeat();
}

float UPFHeatLibrary::GetMachineTemperature(AFGBuildableFactory* Machine)
{
	return GetMachineHeat(Machine).Temperature;
}

float UPFHeatLibrary::GetMachineHeatRatio(AFGBuildableFactory* Machine)
{
	const float T = GetMachineTemperature(Machine);
	return FMath::Clamp((T - PFBalance::AmbientTemp) / (PFBalance::ShutdownTemp - PFBalance::AmbientTemp), 0.f, 1.f);
}

FLinearColor UPFHeatLibrary::GetMachineHeatColor(AFGBuildableFactory* Machine)
{
	const float Ratio = GetMachineHeatRatio(Machine);
	const FLinearColor Cold(0.15f, 0.45f, 1.f);
	const FLinearColor Warm(1.f, 0.75f, 0.1f);
	const FLinearColor Hot(1.f, 0.1f, 0.05f);
	return Ratio < 0.5f ? FLinearColor::LerpUsingHSV(Cold, Warm, Ratio * 2.f) : FLinearColor::LerpUsingHSV(Warm, Hot, (Ratio - 0.5f) * 2.f);
}

bool UPFHeatLibrary::IsMachineOverheating(AFGBuildableFactory* Machine)
{
	return GetMachineHeat(Machine).SpeedMultiplier < 0.999f;
}
