#include "Core/PFGameWorldModule.h"
#include "Content/PFAlternates.h"
#include "Content/PFContent.h"
#include "Engine/DataTable.h"
#include "Content/PFRecipes.h"
#include "Content/PFResearch.h"
#include "Thermal/PFHeatSubsystem.h"
#include "World/PFSitesSubsystem.h"
#include "Space/PFSpaceSubsystem.h"
#include "Space/PFMagneticBeltSubsystem.h"
#include "Space/PFArcheSubsystem.h"
#include "Trains/PFPortFilterSubsystem.h"
#include "Equipment/PFPlayerBattery.h"
#include "Commands/PFChatCommands.h"
#include "Commands/PFTestCommands.h"

UPFGameWorldModule::UPFGameWorldModule()
{
	bRootModule = true;

	mSchematics.Add(UPFSchematic_Refroidissement::StaticClass());
	mSchematics.Add(UPFSchematic_Thermodynamique::StaticClass());
	mSchematics.Add(UPFSchematic_Chimie::StaticClass());
	mSchematics.Add(UPFSchematic_Gaz::StaticClass());
	mSchematics.Add(UPFSchematic_NucleaireAvance::StaticClass());
	mSchematics.Add(UPFSchematic_ThermoAvancee::StaticClass());
	mSchematics.Add(UPFSchematic_TransportRapide::StaticClass());
	mSchematics.Add(UPFSchematic_Fusion::StaticClass());
	mSchematics.Add(UPFSchematic_HautesEnergies::StaticClass());
	mSchematics.Add(UPFSchematic_MatiereDegeneree::StaticClass());
	mSchematics.Add(UPFSchematic_Magnetisme::StaticClass());
	mSchematics.Add(UPFSchematic_MateriauxSpatiaux::StaticClass());
	mSchematics.Add(UPFSchematic_Arche::StaticClass());
	mSchematics.Add(UPFSchematic_ExtractionLaser1::StaticClass());
	mSchematics.Add(UPFSchematic_Antimatiere::StaticClass());
	mSchematics.Add(UPFSchematic_ExtractionLaser2::StaticClass());
	mSchematics.Add(UPFSchematic_Catapulte::StaticClass());
	mSchematics.Add(UPFSchematic_Prospection::StaticClass());
	mChatCommands.Add(APFCommand_Phases::StaticClass());
	mChatCommands.Add(APFCommand_Aide::StaticClass());
	mChatCommands.Add(APFCommand_Jalon::StaticClass());
	mChatCommands.Add(APFCommand_Kit::StaticClass());
	mChatCommands.Add(APFCommand_Remplir::StaticClass());
	mChatCommands.Add(APFCommand_Vider::StaticClass());
	mChatCommands.Add(APFCommand_Temperature::StaticClass());
	mChatCommands.Add(APFCommand_Aspirer::StaticClass());
	mChatCommands.Add(APFCommand_Vitesse::StaticClass());
	mChatCommands.Add(APFCommand_Verifier::StaticClass());
	mChatCommands.Add(APFCommand_Codex::StaticClass());
	mChatCommands.Add(APFCommand_Info::StaticClass());
	mChatCommands.Add(APFCommand_Reseau::StaticClass());
	mChatCommands.Add(APFCommand_Electricite::StaticClass());
	mChatCommands.Add(APFCommand_Overclock::StaticClass());
	mChatCommands.Add(APFCommand_Recette::StaticClass());
	mChatCommands.Add(APFCommand_Soin::StaticClass());
	mChatCommands.Add(APFCommand_Aller::StaticClass());
	mChatCommands.Add(APFCommand_Inventaire::StaticClass());
	mChatCommands.Add(APFCommand_Points::StaticClass());
	mChatCommands.Add(APFCommand_Traces::StaticClass());
	mChatCommands.Add(APFCommand_Stats::StaticClass());
	// Arbre M.A.M. « thermique » (2026-12-11)
	mSchematics.Append(PFResearch::AllSchematics());
	mSchematics.Append(PFAlternates::AllSchematics()); // alternatives dans les disques durs (2026-12-24)
	mResearchTrees.Add(UPFResearchTree::StaticClass());
	mResearchTrees.Add(UPFResearchTree_Materiaux::StaticClass()); // gaz toxique, munitions, poudre, verre (2026-12-24)
	mResearchTrees.Add(UPFResearchTree_Energies::StaticClass()); // équipements sur batterie (2026-12-24)
	mResearchTrees.Add(UPFResearchTree_Vehicules::StaticClass()); // vitesses des véhicules (2026-12-25)

	ModSubsystems.Add(APFHeatSubsystem::StaticClass());
	ModSubsystems.Add(APFSitesSubsystem::StaticClass());
	ModSubsystems.Add(APFSpaceSubsystem::StaticClass()); // lasers, antimatière, capsules (2026-12-12)
	ModSubsystems.Add(APFMagneticBeltSubsystem::StaticClass()); // convoyeur magnétique : champ, dégâts, repousse (2026-12-21)
	ModSubsystems.Add(APFPortFilterSubsystem::StaticClass()); // quai de fret Mk2 : ressource de chaque sortie, sauvegardée (2026-12-23)
	ModSubsystems.Add(APFEquipmentSubsystem::StaticClass()); // batterie de chaque joueur et jauge à l'écran (2026-12-24)
	ModSubsystems.Add(APFArcheSubsystem::StaticClass()); // phase 6 : structure de l'Arche, lasers, faille (2026-12-22)

	mChatCommands.Add(APFCommand_Position::StaticClass());
	mChatCommands.Add(APFCommand_Ajouter::StaticClass());
	mChatCommands.Add(APFCommand_Difficulte::StaticClass());
	mChatCommands.Add(APFCommand_Chaleur::StaticClass());
	mChatCommands.Add(APFCommand_Donner::StaticClass());
	mChatCommands.Add(APFCommand_Viser::StaticClass());
	mChatCommands.Add(APFCommand_Port::StaticClass());
	mChatCommands.Add(APFCommand_Son::StaticClass());
	mChatCommands.Add(APFCommand_Fluide::StaticClass());
	mChatCommands.Add(APFCommand_Retirer::StaticClass());
	mChatCommands.Add(APFCommand_Tp::StaticClass());
	mChatCommands.Add(APFCommand_Zone::StaticClass());
	mChatCommands.Add(APFCommand_Arche::StaticClass());
}

void UPFGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// Les données doivent être en place AVANT que SML enregistre les jalons.
	if (Phase == ELifecyclePhase::CONSTRUCTION)
	{
		FPFContent::Apply();
		// Points du puits AWESOME : SML enregistre cette table pour nous.
		if (UDataTable* SinkPoints = FPFContent::GetSinkPointsTable())
		{
			mResourceSinkItemPointsTable = SinkPoints;
		}
	}
	Super::DispatchLifecycleEvent(Phase);
}
