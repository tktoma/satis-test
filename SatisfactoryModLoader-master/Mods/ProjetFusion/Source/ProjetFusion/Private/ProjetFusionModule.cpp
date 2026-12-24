#include "ProjetFusionModule.h"
#include "PFBalance.h"
#include "Heat/PFHeatHooks.h"
#include "Content/PFArche.h"
#include "Content/PFContent.h"
#include "Buildables/PFMachineFx.h"
#include "Buildables/PFUpgrade.h"
#include "Buildables/PFTrains.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"
#include "PFText.h"

DEFINE_LOG_CATEGORY(LogProjetFusion);

void FProjetFusionModule::StartupModule()
{
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : chargement du module"));

	// Les hooks natifs ne s'installent que dans le jeu, jamais dans l'éditeur.
#if !WITH_EDITOR
	PFText::RegisterEnglish();
	PFHeatHooks::Install();
	PFArche::InstallHooks();
	FPFContent::InstallHooks();
	UPFMachineFxComponent::InstallHooks();
	FPFUpgrade::InstallHooks();
	FPFTrains::InstallHooks();
	PFEquipment::InstallHooks();
	PFNobelisks::InstallHooks();
#endif
}

void FProjetFusionModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FProjetFusionModule, ProjetFusion)
