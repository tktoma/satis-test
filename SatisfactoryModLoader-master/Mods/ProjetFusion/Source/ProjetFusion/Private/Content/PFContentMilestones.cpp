#include "PFContentData.h"
#include "Content/PFAlternates.h"
#include "Space/PFArche.h"
#include "Content/PFResearch.h"
#include "FGSchematic.h"
#include "FGVehicle.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

void PFData::ApplyMilestones()
{
	using namespace PFPaths;

	// Palier 3 (2026-12-12, tktoma : « radiateur débloqué bien plus tôt, tier 3, + tige de cuivre ») :
	// le refroidissement de base arrive avec les premières machines ; tout se fabrique avec des pièces des paliers 0 à 2.
	CDO<UPFSchematic_Refroidissement>()->PFSet(
		LOCTEXT("S_Refroid", "Projet Fusion 0 : Refroidissement"),
		LOCTEXT("S_Refroid_D", "Les machines chauffent quand on les pousse. Premier remède : le radiateur, relié aux machines par des câbles thermiques Mk1 en tiges de cuivre."),
		3,
		{ Amt(Rotor, 100), Amt(ReinforcedPlate, 100), Amt(Wire, 500) },
		{ UPFBuild_Radiateur::StaticClass(), UPFRecipe_TigeCuivre::StaticClass(),
		  UPFBuild_CableThermiqueMk1::StaticClass(), UPFBuild_SupportCable::StaticClass(), UPFBuild_SupportCableMural::StaticClass(),
		  UPFBuild_SupportCablePlafond::StaticClass(), UPFBuild_FusionneurThermique::StaticClass() },
		180.f);

	CDO<UPFSchematic_Thermodynamique>()->PFSet(
		LOCTEXT("S_Thermo", "Projet Fusion I : Thermodynamique"),
		LOCTEXT("S_Thermo_D", "Refroidissement par fluide : refroidisseurs (eau, glace), tour de refroidissement, glace à la raffinerie. Ouvre l'arbre M.A.M. « Projet Fusion : thermique »."),
		5,
		{ Amt(Motor, 100), Amt(Plastic, 300), Amt(Rubber, 300) },
		{ UPFBuild_Refroidisseur::StaticClass(), UPFBuild_TourRefroidissement::StaticClass(),
		  UPFRecipe_Glace::StaticClass(), UPFRecipe_Refroid_Eau::StaticClass(), UPFRecipe_Refroid_Glace::StaticClass(),
		  UPFRecipe_TourRefroidissement::StaticClass() },
		300.f);

	// 2026-12-24 (tktoma) : une recette se débloque avec les machines qui la fabriquent et celles qui l'utilisent. Une recette du jeu
	// donnée plus tôt par un jalon du mod (l'acide sulfurique, sans lequel « Chimie » ne servait à rien avant 7-5) passe par ici.
	const auto GameRecipe = [](const TCHAR* Path) { const UFGRecipe* Recipe = LoadGameCDO<UFGRecipe>(PFPaths::Game(Path)); return Recipe ? TSubclassOf<UFGRecipe>(Recipe->GetClass()) : TSubclassOf<UFGRecipe>(); };

	// Palier 7 (nouveau, 2026-12-10, B2) : prérequis du jalon 7-5 du jeu (batterie, unité de radiocontrôle,
	// supercalculateur ; 7-5 donne aussi 7-4-1, le connecteur haute vitesse), qui en dépendent désormais.
	CDO<UPFSchematic_Chimie>()->PFSet(
		LOCTEXT("S_Chimie", "Projet Fusion : Chimie des minerais rares"),
		LOCTEXT("S_Chimie_D", "Acide sulfurique, saumure de lithium, bore et terres rares à la raffinerie : néodyme, aimants permanents et plaques composites. Béton calciné, glace carbonique et eau chaude. Le carbonate et les lingots de lithium arrivent avec le mélangeur, au jalon suivant. Ajoute le lithium et les terres rares au scanner de ressources. Indispensable au jalon « Développement du système de contrôle »."),
		7,
		{ Amt(AluminumCasing, 200), Amt(Computer, 100), Amt(HeavyFrame, 50) },
		{ GameRecipe(TEXT("Recipes/OilRefinery/Recipe_SulfuricAcid")), UPFRecipe_SaumureLithium::StaticClass(), UPFRecipe_SolutionTerresRares::StaticClass(),
		  UPFRecipe_OxydeTerresRares::StaticClass(), UPFRecipe_LingotNeodyme::StaticClass(), UPFRecipe_AimantPermanent::StaticClass(),
		  UPFRecipe_CarbureBore::StaticClass(), UPFRecipe_GlaceCarbonique::StaticClass(), UPFRecipe_Refroid_GlaceCarbonique::StaticClass(),
		  UPFRecipe_PlaqueComposite::StaticClass(), UPFRecipe_BetonCalcine::StaticClass(), UPFRecipe_EauChaude::StaticClass() }, // CO2 du béton calciné : glace carbonique
		600.f);

	// 2026-12-24 : « Chimie » demande « Gaz ». Le jalon 7-5 (mélangeur) débloque alors toutes les recettes de mélangeur avec leurs gaz.
	CDO<UPFSchematic_Chimie>()->PFSetDependencies({ UPFSchematic_Gaz::StaticClass() });

	CDO<UPFSchematic_Gaz>()->PFSet(
		LOCTEXT("S_Gaz", "Projet Fusion II : Gaz"),
		LOCTEXT("S_Gaz_D", "Collecte, tri, stockage et conversion des gaz : oxygène, argon, hélium, méthane, hydrogène. Graphite et électrodes. Le gaz toxique se débloque au M.A.M. Le reste des recettes arrive avec les machines qui les fabriquent (mélangeur, puits d'azote, foreuse Mk3)."),
		6,
		{ Amt(Computer, 150), Amt(HeavyFrame, 100), Amt(Motor, 200) },
		{ UPFBuild_CableThermiqueMk2::StaticClass(), UPFBuild_TurbineVapeur::StaticClass(), UPFRecipe_TurbineVapeur::StaticClass(),
		  UPFBuild_CollecteurGaz::StaticClass(), UPFBuild_Cheminee::StaticClass(), UPFBuild_MachineTri::StaticClass(),
		  UPFBuild_ReservoirFroid::StaticClass(), UPFBuild_Electrolyseur::StaticClass(), UPFRecipe_AirAmbiant::StaticClass(),
		  UPFRecipe_GazHelium::StaticClass(), UPFRecipe_TriAir::StaticClass(), UPFRecipe_TriEauLourde::StaticClass(), UPFRecipe_TriHelium::StaticClass(),
		  UPFRecipe_Electrolyse::StaticClass(), UPFRecipe_ElectrolyseEau::StaticClass(),
		  UPFRecipe_Refroid_EauLourde::StaticClass(), UPFRecipe_EpurationMethane::StaticClass(),
		  UPFRecipe_ConditionnerEauLourde::StaticClass(), UPFRecipe_DeconditionnerEauLourde::StaticClass(),
		  UPFRecipe_Graphite::StaticClass(), UPFRecipe_ElectrodeGraphite::StaticClass(),
		  UPFRecipe_LaineRocheCalcaire::StaticClass() },
		600.f);

	// Palier 8 (nouveau, 2026-12-10, B3) : demande « Gaz » (machine de tri), prérequis du jalon 8-1 du jeu
	// (la cellule d'uranium demande de l'uranium enrichi).
	CDO<UPFSchematic_NucleaireAvance>()->PFSet(
		LOCTEXT("S_Nucleaire", "Projet Fusion : Nucléaire avancé"),
		LOCTEXT("S_Nucleaire_D", "Enrichissement de l'uranium (UF6 et centrifugation). La vitrification des déchets arrive avec la centrale nucléaire. Indispensable au jalon « Énergie nucléaire »."),
		8,
		{ Amt(ComputerSuper, 50), Amt(HeavyFrame, 100), Amt(Concrete, 500) },
		{ UPFRecipe_UF6::StaticClass(), UPFRecipe_TriUF6::StaticClass() },
		600.f);
	CDO<UPFSchematic_NucleaireAvance>()->PFSetDependencies({ UPFSchematic_Gaz::StaticClass() });

	CDO<UPFSchematic_ThermoAvancee>()->PFSet(
		LOCTEXT("S_ThermoAv", "Projet Fusion : Thermodynamique avancée"),
		LOCTEXT("S_ThermoAv_D", "Chaque emplacement d'overclock accepte 2 Power Shards : 6 shards permettent 400 %. Câble thermique Mk3 et tuyau Mk3 (1 200 m³/min, pour les extracteurs de pétrole à 400 %). Attention à la chaleur !"),
		8, // 2026-12-12 : 7 → 8 (son coût et le câble Mk3 demandent l'azote du 8-2)
		{ Amt(HeatSink, 100), Amt(Computer, 50), Amt(CoolingSystem, 50) },
		{ UPFBuild_CableThermiqueMk3::StaticClass(), UPFRecipe_NitrureBore::StaticClass(), UPFBuild_TuyauMk3::StaticClass(), UPFBuild_TuyauMk3SansIndicateur::StaticClass() },
		300.f);

	// Train Mk2 (décidé le 2026-12-11 ; oublié jusqu'au 23/12) : palier 8, les aimants permanents viennent de « Chimie ».
	{
		TArray<TSubclassOf<UFGRecipe>> Recipes = { UPFBuild_GareMk2::StaticClass(), UPFBuild_QuaiFretMk2::StaticClass(), UPFBuild_QuaiFluideMk2::StaticClass() };
		if (CDO<UPFDescV_WagonMk2>()->mVehicleClass) { Recipes.Insert(TSubclassOf<UFGRecipe>(UPFBuild_WagonMk2::StaticClass()), 0); }
		if (CDO<UPFDescV_LocomotiveMk2>()->mVehicleClass) { Recipes.Insert(TSubclassOf<UFGRecipe>(UPFBuild_LocomotiveMk2::StaticClass()), 0); }
		CDO<UPFSchematic_TransportRapide>()->PFSet(
			LOCTEXT("S_TransportRapide", "Projet Fusion : Transport rapide"),
			LOCTEXT("S_TransportRapide_D", "Le train Mk2 : une locomotive à propulsion magnétique à 240 km/h, un wagon qui transporte deux fois plus, des quais avec deux fois plus d'entrées et de sorties, et une gare qui charge les trains deux fois plus vite."),
			8,
			{ Amt(HeavyFrame, 100), Amt(Computer, 100), Amt(Aimant, 100) },
			Recipes,
			600.f);
		CDO<UPFSchematic_TransportRapide>()->PFSetDependencies({ UPFSchematic_Chimie::StaticClass() });
	}

	CDO<UPFSchematic_Fusion>()->PFSet(
		LOCTEXT("S_Fusion", "Projet Fusion III : Fusion"),
		LOCTEXT("S_Fusion_D", "Tritium, aimants supraconducteurs et centrale à fusion."),
		9,
		{ Amt(FusedFrame, 100), Amt(ComputerSuper, 100), Amt(CoolingSystem, 50) },
		{ UPFBuild_ChambreIrradiation::StaticClass(), UPFBuild_CentraleFusion::StaticClass(),
		  UPFRecipe_Tritium::StaticClass(), UPFRecipe_AimantSupra::StaticClass(), UPFRecipe_PastilleFusion::StaticClass(),
		  UPFRecipe_PlutoniumIrradie::StaticClass(), UPFRecipe_VitrificationIrradies::StaticClass(),
		  UPFRecipe_StabilisateurPlasma::StaticClass() },
		900.f);

	// Palier « Hautes énergies » (2026-12-11 soir) : après la fusion. Foreuse et extracteur laser, modules Mk2-Mk3 : étape suivante.
	CDO<UPFSchematic_HautesEnergies>()->PFSet(
		LOCTEXT("S_HautesEnergies", "Projet Fusion IV : Hautes énergies"),
		LOCTEXT("S_HautesEnergies_D", "Accumulateur, matière exotique, charges de neutrons et trous noirs. Émetteurs laser et batteries photoniques. Indispensable au jalon « Efficacité maximale » (barres de ficsonium)."),
		9,
		{ Amt(Stabilisateur, 50), Amt(QuantumOscillator, 100), Amt(FicsiteMesh, 500) },
		{ UPFBuild_Accumulateur::StaticClass(),
		  UPFRecipe_MatiereExotique::StaticClass(), UPFRecipe_Plasma::StaticClass(), UPFRecipe_ChargeNeutrons::StaticClass(), UPFRecipe_CapsuleTrouNoir::StaticClass(),
		  UPFRecipe_TrouNoir::StaticClass(), UPFRecipe_TrouNoirEncapsule::StaticClass(), UPFRecipe_EmetteurLaser::StaticClass(),
		  UPFRecipe_BatteriePhotonique::StaticClass(), UPFRecipe_Refroid_Photonique::StaticClass() },
		900.f);
	CDO<UPFSchematic_HautesEnergies>()->PFSetDependencies({ UPFSchematic_Fusion::StaticClass() });

	// Phase « L'Arche » créée tôt : une sauvegarde qui la référence doit la retrouver au chargement.
	PFArche::GetOrCreatePhase();


	// Paliers 10 et 11 (2026-12-12) : ouverts par la livraison de la phase 5 du jeu (copie), voir PFArche.
	CDO<UPFSchematic_MatiereDegeneree>()->PFSet(
		LOCTEXT("S_Degeneree", "Projet Fusion VI : Matière dégénérée"),
		LOCTEXT("S_Degeneree_D", "Plasma quark-gluon, blocs de matière compressée et neutronium : la matière poussée au-delà des atomes."),
		10,
		{ Amt(ChargeNeutrons, 100), Amt(FusedFrame, 200), Amt(ComputerSuper, 100) },
		{ UPFRecipe_PlasmaQG::StaticClass(), UPFRecipe_BlocCompresseFer::StaticClass(), UPFRecipe_BlocCompresseCuivre::StaticClass(),
		  UPFRecipe_BlocCompresseCalcaire::StaticClass(), UPFRecipe_BlocCompresseCharbon::StaticClass(), UPFRecipe_Neutronium::StaticClass(),
		  UPFRecipe_PlaqueNeutronium::StaticClass() },
		900.f);
	CDO<UPFSchematic_MatiereDegeneree>()->PFSetDependencies({ UPFSchematic_HautesEnergies::StaticClass() });

	CDO<UPFSchematic_ExtractionLaser1>()->PFSet(
		LOCTEXT("S_Laser1", "Projet Fusion V : Extraction laser I"),
		LOCTEXT("S_Laser1_D", "Foreuse laser et extracteur de pétrole laser : 1 200 par sortie, sans Power Shard ; module de foreuse Mk2 et module d'extracteur Mk1 pour ajouter des sorties."),
		10,
		{ Amt(EmetteurLaser, 10), Amt(FusedFrame, 100), Amt(ComputerSuper, 50) },
		{ UPFBuild_ForeuseLaser::StaticClass(), UPFBuild_ExtracteurLaser::StaticClass(), UPFBuild_ModuleForeuseMk2::StaticClass(), UPFBuild_ModuleExtracteurMk1::StaticClass() },
		900.f);
	CDO<UPFSchematic_ExtractionLaser1>()->PFSetDependencies({ UPFSchematic_HautesEnergies::StaticClass() });

	CDO<UPFSchematic_Antimatiere>()->PFSet(
		LOCTEXT("S_Antimatiere", "Projet Fusion VIII : Antimatière"),
		LOCTEXT("S_Antimatiere_D", "Antimatière (accumulateur), piège magnétique, convoyeur magnétique et charges de propulsion. DANGER : hors du circuit magnétique, l'antimatière tue tous les pionniers."),
		10,
		{ Amt(Monopole, 20), Amt(PlaqueNeutronium, 50), Amt(ProcesseurQuarks, 20) },
		{ UPFRecipe_Antimatiere::StaticClass(), UPFRecipe_ChargePropulsion::StaticClass(), UPFBuild_PiegeMagnetique::StaticClass(), UPFBuild_ConvoyeurMagnetique::StaticClass() },
		900.f);
	CDO<UPFSchematic_Antimatiere>()->PFSetDependencies({ UPFSchematic_Magnetisme::StaticClass() });

	CDO<UPFSchematic_ExtractionLaser2>()->PFSet(
		LOCTEXT("S_Laser2", "Projet Fusion IX : Extraction laser II"),
		LOCTEXT("S_Laser2_D", "Module de foreuse Mk3 (4 800 objets/min avec la foreuse laser) et module d'extracteur Mk2 (3 600 m³/min)."),
		10,
		{ Amt(TrouNoirEncapsule, 10), Amt(EmetteurLaser, 20), Amt(TemporalProcessor, 50) },
		{ UPFBuild_ModuleForeuseMk3::StaticClass(), UPFBuild_ModuleExtracteurMk2::StaticClass() },
		900.f);
	CDO<UPFSchematic_ExtractionLaser2>()->PFSetDependencies({ UPFSchematic_ExtractionLaser1::StaticClass(), UPFSchematic_Magnetisme::StaticClass() });

	CDO<UPFSchematic_Catapulte>()->PFSet(
		LOCTEXT("S_Catapulte", "Projet Fusion X : Catapulte orbitale"),
		LOCTEXT("S_Catapulte_D", "Catapulte, sonde d'extraction, balise et capsules orbitales : chaque capsule retombe au hasard sur la carte, loin du tir, avec des Somersloops et des sphères de Mercer. Les capsules cassées se recyclent."),
		11,
		{ Amt(ChargePropulsion, 20), Amt(BlindageEtrange, 50), Amt(StabilisateurChamp, 20) },
		{ UPFBuild_CatapulteOrbitale::StaticClass(), UPFRecipe_SondeExtraction::StaticClass(), UPFRecipe_Balise::StaticClass(), UPFRecipe_CapsuleOrbitale::StaticClass(),
		  UPFRecipe_SondeRemiseEnEtat::StaticClass(), UPFRecipe_RecycleCapsuleTri::StaticClass(), UPFRecipe_RecycleCapsuleBatterie::StaticClass() },
		1200.f);
	CDO<UPFSchematic_Catapulte>()->PFAddRecipeWithoutProduct(UPFRecipe_LancementCapsule::StaticClass(), LOCTEXT("R_Lancement_Jalon", "Lancement d'une capsule"),
		LOCTEXT("R_Lancement_Jalon_D", "Recette de la catapulte : la capsule orbitale retombe au hasard sur la carte quelques minutes après le tir, avec une balise et un butin extraterrestre."), LoadIcon(TEXT("CapsuleOrbitale")));
	CDO<UPFSchematic_Catapulte>()->PFSetDependencies({ UPFSchematic_Antimatiere::StaticClass() });

	CDO<UPFSchematic_Prospection>()->PFSet(
		LOCTEXT("S_Prospection", "Projet Fusion XI : Prospection spatiale"),
		LOCTEXT("S_Prospection_D", "Capsules de ressources (iridium, poussière d'étoile, hélium-3) et capsules de récupération (disques durs) : lancées par la catapulte, elles reviennent cassées après 10 minutes."),
		11,
		{ Amt(CapsuleOrbitale, 10), Amt(BatteriePhotonique, 100), Amt(ChargePropulsion, 20) },
		{ UPFRecipe_CapsuleRessources::StaticClass(), UPFRecipe_CapsuleDisque::StaticClass(), UPFRecipe_MissionIridium::StaticClass(), UPFRecipe_MissionPoussiere::StaticClass(), UPFRecipe_MissionHelium3::StaticClass(),
		  UPFRecipe_MissionEpaves::StaticClass() },
		1200.f);
	CDO<UPFSchematic_Prospection>()->PFSetDependencies({ UPFSchematic_Catapulte::StaticClass() });

	CDO<UPFSchematic_Magnetisme>()->PFSet(
		LOCTEXT("S_Magnetisme", "Projet Fusion VII : Magnétisme extrême"),
		LOCTEXT("S_Magnetisme_D", "Monopôles magnétiques, bobines monopolaires, matière étrange et blindage étrange ; processeurs à quarks et stabilisateurs de champ."),
		10,
		{ Amt(Neutronium, 10), Amt(AimantSupra, 100), Amt(TemporalProcessor, 50) },
		{ UPFRecipe_Monopole::StaticClass(), UPFRecipe_BobineMonopolaire::StaticClass(), UPFRecipe_MatiereEtrange::StaticClass(),
		  UPFRecipe_BlindageEtrange::StaticClass(), UPFRecipe_ProcesseurQuarks::StaticClass(), UPFRecipe_StabilisateurChamp::StaticClass() },
		900.f);
	CDO<UPFSchematic_Magnetisme>()->PFSetDependencies({ UPFSchematic_MatiereDegeneree::StaticClass() });

	CDO<UPFSchematic_MateriauxSpatiaux>()->PFSet(
		LOCTEXT("S_Spatiaux", "Projet Fusion XII : Matériaux spatiaux"),
		LOCTEXT("S_Spatiaux_D", "Alliage iridium-neutronium, cristal stellaire et pastille D-³He, à partir des ressources rapportées par les sondes."),
		11,
		{ Amt(BlindageEtrange, 20), Amt(BobineMonopolaire, 20), Amt(ProcesseurQuarks, 10) },
		{ UPFRecipe_AlliageIrNeutronium::StaticClass(), UPFRecipe_CristalStellaire::StaticClass(), UPFRecipe_PastilleDHe3::StaticClass() },
		900.f);
	CDO<UPFSchematic_MateriauxSpatiaux>()->PFSetDependencies({ UPFSchematic_Prospection::StaticClass() }); // iridium, poussière d'étoile, hélium-3 des sondes

	CDO<UPFSchematic_Arche>()->PFSet(
		LOCTEXT("S_Arche", "Projet Fusion XIII : L'Arche"),
		LOCTEXT("S_Arche_D", "Sections de coque, propulseurs à antimatière, moteurs à distorsion et cœurs d'IA chroniques : les pièces de l'Arche, à livrer par l'ascenseur spatial."),
		11,
		{ Amt(StabilisateurChamp, 10), Amt(AlliageIrNeutronium, 50), Amt(CristalStellaire, 10) },
		{ UPFRecipe_ArcheCoque::StaticClass(), UPFRecipe_ArchePropulseur::StaticClass(), UPFRecipe_ArcheMoteur::StaticClass(), UPFRecipe_ArcheCoeur::StaticClass() },
		1200.f);
	CDO<UPFSchematic_Arche>()->PFSetDependencies({ UPFSchematic_MateriauxSpatiaux::StaticClass() });

	// (Jalon « Test : palier 10 » retiré le 2026-12-12 : prototype de l'Arche validé, paliers 10-11 affichés dans le HUB.)

	// ------------------------------------------------ Jalons du jeu modifiés (2026-12-10)
	{
		const auto Schematic = [](const TCHAR* Name) { return LoadGameCDO<UFGSchematic>(PFPaths::Game(FString(TEXT("Schematics/Progression/")) + Name)); };
		UFGSchematic* S_7_5 = Schematic(TEXT("Schematic_7-5"));
		UFGSchematic* S_8_1 = Schematic(TEXT("Schematic_8-1"));
		UFGSchematic* S_8_2 = Schematic(TEXT("Schematic_8-2"));
		UFGSchematic* S_8_4 = Schematic(TEXT("Schematic_8-4"));
		UFGSchematic* S_9_4 = Schematic(TEXT("Schematic_9-4"));
		UFGSchematic* S_9_5 = Schematic(TEXT("Schematic_9-5"));

		// B2 / B3 : prérequis (le HUB affiche le jalon du jeu verrouillé tant que celui du mod n'est pas acheté).
		// 7-4-1 (connecteur haute vitesse) est un sous-jalon donné par 7-5 : le prérequis de 7-5 le couvre.
		UPFSchematicBase::PFAddDependency(S_7_5, { UPFSchematic_Chimie::StaticClass() });
		UPFSchematicBase::PFAddDependency(S_8_1, { UPFSchematic_NucleaireAvance::StaticClass() });
		// 9-5 (ficsonium, tapis Mk6) : la barre de ficsonium demande des charges de neutrons (2026-12-11 soir).
		UPFSchematicBase::PFAddDependency(S_9_5, { UPFSchematic_HautesEnergies::StaticClass() });
		// 9-4 (portail) : le portail demande des batteries photoniques (2026-12-24).
		UPFSchematicBase::PFAddDependency(S_9_4, { UPFSchematic_HautesEnergies::StaticClass() });

		// B4 / B5 : avec les puits d'azote et les bouteilles de gaz du jeu (8-2), la liquéfaction (le système de
		// refroidissement du jeu demande de l'azote liquide) et le conditionnement des gaz.
		// 7-5 : le mélangeur du jeu, donc tout ce qui s'y fabrique et ce qui en dépend (2026-12-24).
		UPFSchematicBase::PFAddUnlockedRecipes(S_7_5, {
			UPFRecipe_CarbonateLithium::StaticClass(), UPFRecipe_LingotLithium::StaticClass(),
			UPFRecipe_CarburantOxygene::StaticClass(), UPFRecipe_ConditionnerCarburantOxygene::StaticClass(),
			UPFRecipe_DeconditionnerCarburantOxygene::StaticClass(), UPFRecipe_MullerKuehne::StaticClass() });
		// 8-1 : la centrale nucléaire, donc la vitrification des déchets.
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_1, { UPFRecipe_VitrificationUranium::StaticClass() });
		// 8-4 : la foreuse Mk3, donc son module et tout ce qui recycle ses sous-produits .
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_4, {
			UPFBuild_ModuleForeuse::StaticClass(),
			UPFRecipe_FerRecupere::StaticClass(), UPFRecipe_BetonLaitier::StaticClass(), UPFRecipe_LaineRoche::StaticClass(),
			UPFRecipe_FerMagnetique::StaticClass(), UPFRecipe_FerBoueRouge::StaticClass(),
			UPFRecipe_TerresRaresSecours::StaticClass() });
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_2, {
			UPFRecipe_LiquefactionAzote::StaticClass(), UPFRecipe_VaporisationAzote::StaticClass(), UPFRecipe_Refroid_Azote::StaticClass(),
			UPFRecipe_SyntheseAmmoniac::StaticClass(), UPFRecipe_Refroid_Ammoniac::StaticClass(),
			UPFRecipe_ConditionnerAzoteLiquide::StaticClass(), UPFRecipe_DeconditionnerAzoteLiquide::StaticClass(),
			UPFRecipe_ConditionnerOxygene::StaticClass(), UPFRecipe_DeconditionnerOxygene::StaticClass(),
			UPFRecipe_ConditionnerArgon::StaticClass(), UPFRecipe_DeconditionnerArgon::StaticClass(),
			UPFRecipe_ConditionnerMethane::StaticClass(), UPFRecipe_DeconditionnerMethane::StaticClass(),
			UPFRecipe_ConditionnerHelium::StaticClass(), UPFRecipe_DeconditionnerHelium::StaticClass(),
			UPFRecipe_ConditionnerDeuterium::StaticClass(), UPFRecipe_DeconditionnerDeuterium::StaticClass(),
			UPFRecipe_ConditionnerTritium::StaticClass(), UPFRecipe_DeconditionnerTritium::StaticClass() });
		// Les alternatives ne viennent plus des jalons mais des disques durs (2026-12-24) : PFAlternates.cpp.
		PFAlternates::Apply();

		FPFContent::SchematicsWithModRecipes = {
			UPFSchematic_Refroidissement::StaticClass(), UPFSchematic_Thermodynamique::StaticClass(), UPFSchematic_Chimie::StaticClass(), UPFSchematic_Gaz::StaticClass(),
			UPFSchematic_NucleaireAvance::StaticClass(), UPFSchematic_ThermoAvancee::StaticClass(), UPFSchematic_TransportRapide::StaticClass(), UPFSchematic_Fusion::StaticClass(),
			UPFSchematic_HautesEnergies::StaticClass(), UPFSchematic_MatiereDegeneree::StaticClass(), UPFSchematic_Magnetisme::StaticClass(),
			UPFSchematic_MateriauxSpatiaux::StaticClass(), UPFSchematic_Arche::StaticClass(), UPFSchematic_ExtractionLaser1::StaticClass(),
			UPFSchematic_Antimatiere::StaticClass(), UPFSchematic_ExtractionLaser2::StaticClass(), UPFSchematic_Catapulte::StaticClass(), UPFSchematic_Prospection::StaticClass() };
		for (UFGSchematic* Vanilla : { S_7_5, S_8_1, S_8_2, S_8_4 })
		{
			if (Vanilla) { FPFContent::SchematicsWithModRecipes.Add(Vanilla->GetClass()); }
		}
		FPFContent::SchematicsWithModRecipes.Append(PFAlternates::AllSchematics());
	}

	// ------------------------------------------- Catégorie et icône des jalons
	{
		UClass* SchematicCategory = TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Schematics/SchematicCategories/SC_Production.SC_Production_C"))).LoadSynchronous();
		PFKeepAlive(SchematicCategory);
		// Icône du mod (T_Schematic_<Nom>) si elle existe, sinon celle d'un jalon du jeu proche.
		const auto IconSource = [](const TCHAR* Name) { return LoadGameCDO<UFGSchematic>(PFPaths::Game(FString(TEXT("Schematics/Progression/")) + Name)); };
		struct FLook { UPFSchematicBase* Schematic; const TCHAR* Icon; const TCHAR* Fallback; };
		const FLook Looks[] = {
			{ CDO<UPFSchematic_Refroidissement>(), TEXT("Schematic_Refroidissement"), TEXT("Schematic_3-1") },
			{ CDO<UPFSchematic_Thermodynamique>(), TEXT("Schematic_Thermodynamique"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_Chimie>(), TEXT("Schematic_Chimie"), TEXT("Schematic_7-5") },
			{ CDO<UPFSchematic_Gaz>(), TEXT("Schematic_Gaz"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_NucleaireAvance>(), TEXT("Schematic_NucleaireAvance"), TEXT("Schematic_8-1") },
			{ CDO<UPFSchematic_ThermoAvancee>(), TEXT("Schematic_ThermoAvancee"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_TransportRapide>(), TEXT("Schematic_TransportRapide"), TEXT("Schematic_6-3") },
			{ CDO<UPFSchematic_Fusion>(), TEXT("Schematic_Fusion"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_HautesEnergies>(), TEXT("Schematic_HautesEnergies"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_MatiereDegeneree>(), TEXT("Schematic_MatiereDegeneree"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Magnetisme>(), TEXT("Schematic_Magnetisme"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_MateriauxSpatiaux>(), TEXT("Schematic_MateriauxSpatiaux"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Arche>(), TEXT("Schematic_Arche"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_ExtractionLaser1>(), TEXT("Schematic_ExtractionLaser1"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Antimatiere>(), TEXT("Schematic_Antimatiere"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_ExtractionLaser2>(), TEXT("Schematic_ExtractionLaser2"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Catapulte>(), TEXT("Schematic_Catapulte"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Prospection>(), TEXT("Schematic_Prospection"), TEXT("Schematic_9-5") },
		};
		for (const FLook& Look : Looks)
		{
			Look.Schematic->PFSetLook(SchematicCategory, IconSource(Look.Fallback), LoadIcon(Look.Icon));
		}
	}
}

#undef LOCTEXT_NAMESPACE
