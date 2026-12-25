#include "Core/ProjetFusionModule.h"
#include "Core/PFBalance.h"
#include "Thermal/PFHeatHooks.h"
#include "Thermal/PFSupportPlacement.h"
#include "Space/PFArche.h"
#include "Content/PFContent.h"
#include "MachineEffects/PFMachineFx.h"
#include "Machines/PFRadioactivePipes.h"
#include "Content/PFIconLibrary.h"
#include "Machines/PFUpgrade.h"
#include "Trains/PFTrains.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"
#include "Core/PFText.h"
#include "Vehicles/PFVehicleDrive.h"

DEFINE_LOG_CATEGORY(LogProjetFusion);

void FProjetFusionModule::StartupModule()
{
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : chargement du module"));

	// Les hooks natifs ne s'installent que dans le jeu, jamais dans l'éditeur.
#if !WITH_EDITOR
	PFText::RegisterEnglish();
	PFHeatHooks::Install();
	PFSupportPlacement::InstallHooks();
	PFArche::InstallHooks();
	FPFContent::InstallHooks();
	UPFMachineFxComponent::InstallHooks();
	FPFUpgrade::InstallHooks();
	PFRadioactivePipes::InstallHooks();
	PFIconLibrary::InstallHooks();
	FPFTrains::InstallHooks();
	PFEquipment::InstallHooks();
	PFNobelisks::InstallHooks();
	PFVehicle::InstallHooks();
#endif
}

void FProjetFusionModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FProjetFusionModule, ProjetFusion)
