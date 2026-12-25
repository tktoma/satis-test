#include "PFContentData.h"
#include "Equipment/PFEquipment.h"
#include "FGRecipe.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	/**
	 * Recette du jeu modifiée : remplace l'ingrédient Old par New (même place dans la liste), ou ajoute New si Old est nul.
	 * Appelé une seule fois par lancement du jeu (FPFContent::bApplied).
	 */
	void PFChangeIngredient(UFGRecipe* Recipe, TSubclassOf<UFGItemDescriptor> Old, const FItemAmount& New)
	{
		if (!Recipe || !New.ItemClass) { return; }
		TArray<FItemAmount>& Ingredients = UPFRecipeBase::PFIngredientsOf(Recipe);
		if (Old)
		{
			for (FItemAmount& Ingredient : Ingredients)
			{
				if (Ingredient.ItemClass.Get() == Old.Get())
				{
					Ingredient = New;
					UE_LOG(LogProjetFusion, Display, TEXT("Recette du jeu %s : %s remplacé par %d %s"), *Recipe->GetClass()->GetName(), *Old->GetName(), New.Amount, *New.ItemClass->GetName());
					return;
				}
			}
			UE_LOG(LogProjetFusion, Warning, TEXT("Recette du jeu %s : ingrédient %s absent, %s ajouté à la place"), *Recipe->GetClass()->GetName(), *Old->GetName(), *New.ItemClass->GetName());
		}
		for (const FItemAmount& Ingredient : Ingredients)
		{
			if (Ingredient.ItemClass.Get() == New.ItemClass.Get()) { return; }
		}
		Ingredients.Add(New);
		UE_LOG(LogProjetFusion, Display, TEXT("Recette du jeu %s : %d %s ajouté"), *Recipe->GetClass()->GetName(), New.Amount, *New.ItemClass->GetName());
	}
}

void PFData::ApplyRecipes()
{
	using namespace PFPaths;

	// Collecteur (cycle 6 s)
	CDO<UPFRecipe_AirAmbiant>()->PFSet(LOCTEXT("R_Air", "Air ambiant"), {}, { Amt(Air, 12) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazToxique>()->PFSet(LOCTEXT("R_Tox", "Captage de gaz toxique"), {}, { Amt(GazToxique, 6) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazToxique>()->bRequiresToxicSite = true;
	CDO<UPFRecipe_GazHelium>()->PFSet(LOCTEXT("R_GazHe", "Captage de gaz riche en hélium"), {}, { Amt(GazHelium, 6) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazHelium>()->bRequiresHeliumSite = true;

	// Machine de tri
	CDO<UPFRecipe_TriAir>()->PFSet(LOCTEXT("R_TriAir", "Séparation de l'air"), { Amt(Air, 10) }, { Amt(Oxygene, 3), Amt(Argon, 0.2f) }, 6.f, M_Tri);
	// 2026-12-10 : plus d'azote (il vient des puits d'azote du jeu, jalon 8-2) ; plus d'argon (0,1 → 0,2).
	// Même débit qu'avant (240 m³/min d'eau -> 3 m³/min d'eau lourde), mais 40 m³ par cycle au lieu de 240 :
	// 240 m³ ne tenaient dans aucune case de fluide (50 m³, 100 m³ pour la machine de tri), la machine ne démarrait jamais.
	CDO<UPFRecipe_TriEauLourde>()->PFSet(LOCTEXT("R_TriEL", "Séparation de l'eau lourde"), { Amt(Water, 40) }, { Amt(EauLourde, 0.5f) }, 10.f, M_Tri);
	CDO<UPFRecipe_TriHelium>()->PFSet(LOCTEXT("R_TriHe", "Séparation de l'hélium"), { Amt(GazHelium, 10) }, { Amt(Helium, 3), Amt(MethaneBrut, 7) }, 6.f, M_Tri); // 2026-12-11 : méthane brut (à épurer)
	CDO<UPFRecipe_TriUF6>()->PFSet(LOCTEXT("R_TriUF6", "Centrifugation de l'UF6"), { Amt(UF6, 10) }, { Amt(UraniumEnrichi, 2) }, 12.f, M_Tri);

	// Raffinerie du jeu (ancien convertisseur)
	CDO<UPFRecipe_LiquefactionAzote>()->PFSet(LOCTEXT("R_LiqN", "Liquéfaction de l'azote"), { Amt(Nitrogen, 10) }, { Amt(AzoteLiquide, 5) }, 6.f, M_Refinery);
	CDO<UPFRecipe_VaporisationAzote>()->PFSet(LOCTEXT("R_VapN", "Vaporisation de l'azote"), { Amt(AzoteLiquide, 5) }, { Amt(Nitrogen, 10) }, 4.f, M_Refinery);
	CDO<UPFRecipe_UF6>()->PFSet(LOCTEXT("R_UF6", "Hexafluorure d'uranium"), { Amt(OreUranium, 5), Amt(SulfuricAcid, 2) }, { Amt(UF6, 5) }, 6.f, M_Refinery);

	// Mélangeur du jeu (ancien laveur), électrolyse, tour, turbine
	CDO<UPFRecipe_Laveur>()->PFSet(LOCTEXT("R_Laveur", "Lavage du gaz toxique"), { Amt(GazToxique, 6), Amt(Water, 3), Amt(Stone, 2) }, { Amt(SulfuricAcid, 1.5f), Amt(Gypse, 2) }, 6.f, M_Blender); // 2026-12-10 : calcaire → gypse
	CDO<UPFRecipe_Electrolyse>()->PFSet(LOCTEXT("R_Electro", "Électrolyse de l'eau lourde"), { Amt(EauLourde, 2) }, { Amt(Deuterium, 2), Amt(Oxygene, 1) }, 6.f, M_Electro);
	CDO<UPFRecipe_Glace>()->PFSet(LOCTEXT("R_Glace", "Glace"), { Amt(Water, 4) }, { Amt(Glace, 4) }, 4.f, M_Refinery); // raffinerie du jeu (plus de congélateur)
	CDO<UPFRecipe_GlaceCarbonique>()->PFSet(LOCTEXT("R_GlaceC", "Glace carbonique"), { Amt(CO2, 6) }, { Amt(GlaceCarbo, 3) }, 4.f, M_Refinery); // raffinerie du jeu (plus de congélateur)
	CDO<UPFRecipe_TourRefroidissement>()->PFSet(LOCTEXT("R_Tour", "Refroidissement de l'eau"), { Amt(EauChaude, 10) }, { Amt(Water, 10) }, 6.f, M_Tour); // aucune perte (décision tktoma)
	CDO<UPFRecipe_TurbineVapeur>()->PFSet(LOCTEXT("R_Turbine", "Détente de la vapeur"), { Amt(EauChaude, 10) }, { Amt(Water, 5) }, 6.f, M_Turbine); // perd la moitié de l'eau : la tour (10 → 10) reste utile pour recycler

	// Refroidisseur à fluide (capacité en °C retirés aux machines proches)
	CDO<UPFRecipe_Refroid_Eau>()->PFSet(LOCTEXT("R_RfEau", "Refroidissement à l'eau"), { Amt(Water, 6) }, { Amt(EauChaude, 6) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Eau>()->CoolingCapacity = PFBalance::Cooling_Water;
	CDO<UPFRecipe_Refroid_Glace>()->PFSet(LOCTEXT("R_RfGlace", "Refroidissement à la glace"), { Amt(Glace, 3) }, { Amt(Water, 3) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Glace>()->CoolingCapacity = PFBalance::Cooling_Ice;
	CDO<UPFRecipe_Refroid_GlaceCarbonique>()->PFSet(LOCTEXT("R_RfGC", "Refroidissement à la glace carbonique"), { Amt(GlaceCarbo, 2) }, { Amt(CO2, 3.6f) }, 6.f, M_Refroid); // perte de 10 % (2026-12-10)
	CDO<UPFRecipe_Refroid_GlaceCarbonique>()->CoolingCapacity = PFBalance::Cooling_DryIce;
	CDO<UPFRecipe_Refroid_EauLourde>()->PFSet(LOCTEXT("R_RfEL", "Refroidissement à l'eau lourde"), { Amt(EauLourde, 2) }, { Amt(EauLourde, 1.9f) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_EauLourde>()->CoolingCapacity = PFBalance::Cooling_HeavyWater;
	CDO<UPFRecipe_Refroid_Azote>()->PFSet(LOCTEXT("R_RfN", "Refroidissement à l'azote liquide"), { Amt(AzoteLiquide, 2) }, { Amt(Nitrogen, 3.6f) }, 6.f, M_Refroid); // perte de 10 % (2026-12-10)
	CDO<UPFRecipe_Refroid_Azote>()->CoolingCapacity = PFBalance::Cooling_LiquidNitrogen;
	// 2026-12-22 (revue des modèles, choix de tktoma) : 2e usage de l'ammoniac, son vrai rôle de réfrigérant.
	CDO<UPFRecipe_Refroid_Ammoniac>()->PFSet(LOCTEXT("R_RfNH3", "Refroidissement à l'ammoniac"), { Amt(Ammoniac, 2) }, { Amt(Ammoniac, 1.96f) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Ammoniac>()->CoolingCapacity = PFBalance::Cooling_Ammonia;

	// Fusion
	// Les déchets nucléaires servent de source de neutrons (idée de tktoma, 2026-12-09) ; depuis le 2026-12-11 ils ressortent
	// irradiés : ils ne donnent plus que la moitié du plutonium (avant : rendus intacts, l'alternative au plutonium faisait toujours mieux).
	CDO<UPFRecipe_Tritium>()->PFSet(LOCTEXT("R_Tritium", "Tritium"), { Amt(LingotLi, 3), Amt(NuclearWaste, 5) }, { Amt(Tritium, 1), Amt(DechetsIrr, 5) }, 12.f, M_Irr);
	CDO<UPFRecipe_PlutoniumIrradie>()->PFSet(LOCTEXT("R_PuIrr", "Plutonium de déchets irradiés"), { Amt(NonFissile, 50), Amt(DechetsIrr, 25) }, { Amt(PlutoniumPellet, 15) }, 60.f, M_Accelerator); // jeu : 100 + 25 déchets → 30 pastilles
	CDO<UPFRecipe_AimantPermanent>()->PFSet(FText::GetEmpty(), { Amt(Neodyme, 3), Amt(Bore, 1) }, { Amt(Aimant, 2) }, 12.f, M_AssemblerH); // 2026-12-10 : chaîne des terres rares
	CDO<UPFRecipe_AimantSupra>()->PFSet(FText::GetEmpty(), { Amt(Aimant, 4), Amt(HeatSink, 1), Amt(Cable, 20), Amt(CoolingSystem, 2) }, { Amt(AimantSupra, 1) }, 30.f, M_ManufacturerH);
	CDO<UPFRecipe_PastilleFusion>()->PFSet(FText::GetEmpty(), { Amt(Deuterium, 2), Amt(Tritium, 2), Amt(Bore, 1) }, { Amt(Pastille, 1) }, 12.f, M_Blender);

	// Sous-produits et recettes alternatives
	CDO<UPFRecipe_FerRecupere>()->PFSet(LOCTEXT("R_FerRec", "Fer récupéré"), { Amt(Laitier, 4) }, { Amt(IronIngot, 1) }, 4.f, M_Smelter);
	CDO<UPFRecipe_FerMagnetique>()->PFSet(LOCTEXT("R_FerMag", "Fer récupéré magnétique"), { Amt(Laitier, 4), Amt(Aimant, 1) }, { Amt(IronIngot, 3) }, 4.f, M_Foundry);
	CDO<UPFRecipe_BetonLaitier>()->PFSet(LOCTEXT("R_BetonL", "Béton de laitier"), { Amt(Laitier, 3) }, { Amt(Concrete, 1) }, 4.f, M_ConstructorH);
	CDO<UPFRecipe_TerresRaresSecours>()->PFSet(LOCTEXT("R_TRSec", "Solution de terres rares de boue rouge"), { Amt(BoueRouge, 10), Amt(Water, 5) }, { Amt(SolutionTR, 2) }, 12.f, M_Refinery); // 2026-12-10 : entre dans la chaîne
	CDO<UPFRecipe_AltBatterieLithium>()->PFSet(LOCTEXT("R_AltBat", "Alternative : batterie au lithium"), { Amt(Carbonate, 2), Amt(AluminumCasing, 1), Amt(SulfuricAcid, 2) }, { Amt(Battery, 1) }, 3.f, M_Blender); // 2026-12-10 : carbonate
	CDO<UPFRecipe_AltAcierOxygene>()->PFSet(LOCTEXT("R_AltAcier", "Alternative : acier à l'oxygène"), { Amt(OreIron, 3), Amt(Oxygene, 2) }, { Amt(SteelIngot, 3) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltPoutreArgon>()->PFSet(LOCTEXT("R_AltPoutre", "Alternative : poutre soudée à l'argon"), { Amt(SteelIngot, 4), Amt(Argon, 0.2f) }, { Amt(SteelBeam, 2) }, 4.f, M_Blender); // 2026-12-10 : 0,2 m³ d'argon (goulot)
	CDO<UPFRecipe_AltBarreControleBore>()->PFSet(LOCTEXT("R_AltBore", "Alternative : barre de contrôle au bore"), { Amt(CarbureBore, 2), Amt(Stator, 2) }, { Amt(ControlRod, 2) }, 30.f, M_Assembler); // 2026-12-10 : carbure de bore
	CDO<UPFRecipe_AltPlastiqueMethane>()->PFSet(LOCTEXT("R_AltPlast", "Alternative : plastique au méthane"), { Amt(Methane, 3), Amt(Water, 1) }, { Amt(Plastic, 2) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltBarreUranium>()->PFSet(LOCTEXT("R_AltBarreU", "Alternative : barre d'uranium enrichi"), { Amt(UraniumEnrichi, 25), Amt(EncasedBeam, 5), Amt(ControlRod, 3) }, { Amt(FuelRod, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_AltBarreThorium>()->PFSet(LOCTEXT("R_AltBarreTh", "Alternative : barre au thorium"), { Amt(CelluleTh, 20), Amt(UraniumEnrichi, 10), Amt(EncasedBeam, 5), Amt(ControlRod, 3) }, { Amt(FuelRod, 1) }, 120.f, M_Manufacturer); // 2026-12-10 : cellules au thorium

	// ------------------------------------------- Chimie des minerais rares (2026-12-10)
	CDO<UPFRecipe_SaumureLithium>()->PFSet(LOCTEXT("R_Saumure", "Saumure de lithium"), { Amt(Lithium, 6), Amt(SulfuricAcid, 4) }, { Amt(Saumure, 6), Amt(Bore, 1) }, 6.f, M_Refinery);
	CDO<UPFRecipe_CarbonateLithium>()->PFSet(LOCTEXT("R_Carbonate", "Carbonate de lithium"), { Amt(Saumure, 6), Amt(CO2, 3) }, { Amt(Carbonate, 4), Amt(Water, 3) }, 6.f, M_Blender);
	CDO<UPFRecipe_LingotLithium>()->PFSet(LOCTEXT("R_LingotLi", "Lingot de lithium"), { Amt(Carbonate, 3), Amt(Coal, 1) }, { Amt(LingotLi, 2) }, 4.f, M_Foundry);
	// Acide sulfurique (jalon 7-5) et pas acide nitrique (8-5) : sinon le palier 8 était impossible (B1).
	CDO<UPFRecipe_SolutionTerresRares>()->PFSet(LOCTEXT("R_SolTR", "Solution de terres rares"), { Amt(TerresRares, 6), Amt(SulfuricAcid, 2) }, { Amt(SolutionTR, 6), Amt(Thorium, 1) }, 6.f, M_Refinery);
	CDO<UPFRecipe_OxydeTerresRares>()->PFSet(LOCTEXT("R_OxyTR", "Oxyde de terres rares"), { Amt(SolutionTR, 6) }, { Amt(Oxyde, 3), Amt(Water, 4) }, 6.f, M_Refinery);
	CDO<UPFRecipe_LingotNeodyme>()->PFSet(LOCTEXT("R_Neodyme", "Lingot de néodyme"), { Amt(Oxyde, 2), Amt(IronIngot, 3) }, { Amt(Neodyme, 3) }, 4.f, M_Foundry);
	// Les fours à ciment rejettent du CO2 : vraie source de CO2 pour le carbonate.
	CDO<UPFRecipe_BetonCalcine>()->PFSet(LOCTEXT("R_BetonCalc", "Béton calciné"), { Amt(Stone, 12) }, { Amt(Concrete, 4), Amt(CO2, 6) }, 6.f, M_Refinery);
	// Charbon normal (B6) ; le charbon compacté (recherche M.A.M.) est l'alternative plus efficace.
	CDO<UPFRecipe_EauChaude>()->PFSet(LOCTEXT("R_EauChaude", "Eau chaude"), { Amt(Water, 10), Amt(Coal, 1) }, { Amt(EauChaude, 10) }, 4.f, M_Refinery);
	CDO<UPFRecipe_AltEauChaudeCompacte>()->PFSet(LOCTEXT("R_AltEauChaude", "Alternative : eau chaude au charbon compacté"), { Amt(Water, 20), Amt(CompactedCoal, 1) }, { Amt(EauChaude, 20) }, 4.f, M_Refinery);
	CDO<UPFRecipe_AltSaumureEauChaude>()->PFSet(LOCTEXT("R_AltSaumure", "Alternative : saumure de lithium à l'eau chaude"), { Amt(Lithium, 6), Amt(SulfuricAcid, 3), Amt(EauChaude, 3) }, { Amt(Saumure, 8), Amt(Bore, 1) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltAlumineEauChaude>()->PFSet(LOCTEXT("R_AltAlumine", "Alternative : solution d'alumine à l'eau chaude"), { Amt(OreBauxite, 12), Amt(EauChaude, 12) }, { Amt(AluminaSolution, 12), Amt(Silica, 5) }, 4.f, M_Refinery);

	// ---------------------------------- Gaz : oxygène, méthane, gypse, eau lourde (2026-12-10)
	CDO<UPFRecipe_AltCaoutchoucMethane>()->PFSet(LOCTEXT("R_AltCaout", "Alternative : caoutchouc au méthane"), { Amt(Methane, 6), Amt(Stone, 2) }, { Amt(Rubber, 4), Amt(Water, 2) }, 6.f, M_Refinery);
	CDO<UPFRecipe_AltCarburantSynthese>()->PFSet(LOCTEXT("R_AltSynth", "Alternative : carburant de synthèse"), { Amt(Methane, 6), Amt(Oxygene, 3) }, { Amt(LiquidFuel, 5) }, 6.f, M_Blender); // 2026-12-11 : 4 → 5
	CDO<UPFRecipe_CarburantOxygene>()->PFSet(LOCTEXT("R_CarbOxy", "Carburant oxygéné"), { Amt(LiquidFuel, 4), Amt(Oxygene, 2) }, { Amt(CarbOxy, 5) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltAluminiumOxycoupe>()->PFSet(LOCTEXT("R_AltAlu", "Alternative : lingot d'aluminium oxycoupé"), { Amt(AluminumScrap, 6), Amt(Silica, 3), Amt(Oxygene, 2) }, { Amt(AluminumIngot, 5) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltTuyauOxycoupe>()->PFSet(LOCTEXT("R_AltTuyau", "Alternative : tuyau en acier oxycoupé"), { Amt(SteelIngot, 3), Amt(Oxygene, 1) }, { Amt(SteelPipe, 3) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltBetonGypse>()->PFSet(LOCTEXT("R_AltGypse", "Alternative : béton au gypse"), { Amt(Stone, 6), Amt(Gypse, 2) }, { Amt(Concrete, 5) }, 6.f, M_Assembler);
	CDO<UPFRecipe_AltLingotLithiumMethane>()->PFSet(LOCTEXT("R_AltLiMeth", "Alternative : lingot de lithium au méthane"), { Amt(Carbonate, 3), Amt(Methane, 2) }, { Amt(LingotLi, 2), Amt(CO2, 1) }, 4.f, M_Blender);
	// Méthane du marais et du grisou (2026-12-11) : il fallait des ressources limitées, sinon énergie infinie (1 collecteur
	// de 15 MW -> 420 MW). Pour 250 MW : 9,4 silice + 12,5 calcaire /min (≈ 11 MW par unité ; carburant du pétrole ≈ 8).
	CDO<UPFRecipe_EpurationMethane>()->PFSet(LOCTEXT("R_Epuration", "Épuration du méthane"), { Amt(MethaneBrut, 10), Amt(Stone, 4) }, { Amt(Methane, 8), Amt(Gypse, 2) }, 6.f, M_Refinery); // 2026-12-12 : raffinerie (palier 5) au lieu du mélangeur (7-5) ; silice retirée (1 solide max)

	// ------------------------------------------------ Nucléaire avancé (2026-12-10)
	CDO<UPFRecipe_VitrificationUranium>()->PFSet(LOCTEXT("R_VitrU", "Vitrification des déchets d'uranium"), { Amt(NuclearWaste, 10), Amt(Silica, 15) }, { Amt(Verre, 2) }, 12.f, M_Foundry);
	// 2026-12-11 : remplace la vitrification des déchets de plutonium (jamais utile : vitrifier l'uranium directement coûte moins).
	CDO<UPFRecipe_VitrificationIrradies>()->PFSet(LOCTEXT("R_VitrIrr", "Vitrification des déchets irradiés"), { Amt(DechetsIrr, 10), Amt(Silica, 15) }, { Amt(Verre, 2) }, 12.f, M_Foundry);
	CDO<UPFRecipe_CelluleThorium>()->PFSet(LOCTEXT("R_CellTh", "Cellule de thorium encastrée"), { Amt(Thorium, 4), Amt(Concrete, 2) }, { Amt(CelluleTh, 1) }, 12.f, M_Assembler);
	CDO<UPFRecipe_AcideBorique>()->PFSet(LOCTEXT("R_AcBor", "Acide borique"), { Amt(Bore, 2), Amt(Water, 4) }, { Amt(AcideBorique, 4) }, 6.f, M_Refinery);
	CDO<UPFRecipe_CarbureBore>()->PFSet(LOCTEXT("R_CarbBore", "Carbure de bore"), { Amt(Bore, 3) }, { Amt(CarbureBore, 1) }, 6.f, M_ConstructorH);
	CDO<UPFRecipe_AltCelluleBoree>()->PFSet(LOCTEXT("R_AltCellB", "Alternative : cellule d'uranium borée"), { Amt(UraniumEnrichi, 2), Amt(Concrete, 3), Amt(AcideBorique, 6) }, { Amt(UraniumCell, 6) }, 12.f, M_Blender);

	// ------------------------------------------- Ajoutées à d'autres jalons (2026-12-10)
	CDO<UPFRecipe_AltCarburantFusee>()->PFSet(LOCTEXT("R_AltFusee", "Alternative : carburant de fusée à l'oxygène"), { Amt(TurboFuel, 6), Amt(Oxygene, 3) }, { Amt(RocketFuel, 10) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltTritiumPlutonium>()->PFSet(LOCTEXT("R_AltTriPu", "Alternative : tritium au plutonium"), { Amt(LingotLi, 2), Amt(PlutoniumWaste, 1) }, { Amt(Tritium, 2) }, 12.f, M_Irr); // 2026-12-11 : déchets consommés (3 + 2 → 2 : jamais choisie)
	CDO<UPFRecipe_AltAimantSupraSAM>()->PFSet(LOCTEXT("R_AltSupraSAM", "Alternative : aimant supraconducteur au SAM"), { Amt(Aimant, 4), Amt(HeatSink, 1), Amt(SAMFluctuator, 2), Amt(CoolingSystem, 1) }, { Amt(AimantSupra, 1) }, 30.f, M_Manufacturer);

	// ------------------------------------------- Câbles thermiques (2026-12-11, tktoma)
	CDO<UPFRecipe_TigeCuivre>()->PFSet(LOCTEXT("R_TigeCu", "Tige de cuivre"), { Amt(CopperIngot, 1) }, { Amt(TigeCu, 1) }, 4.f, M_ConstructorH); // comme la tige de fer
	CDO<UPFRecipe_Graphite>()->PFSet(LOCTEXT("R_Graphite", "Graphite"), { Amt(PetroleumCoke, 4), Amt(Silica, 1) }, { Amt(Graphite, 2) }, 4.f, M_Foundry);
	CDO<UPFRecipe_NitrureBore>()->PFSet(LOCTEXT("R_Nitrure", "Nitrure de bore"), { Amt(Bore, 2), Amt(Nitrogen, 4) }, { Amt(NitrureBore, 2) }, 6.f, M_Refinery);
	// Autre usage du graphite, sinon il ne servirait qu'aux câbles (jeu : 5 tôles alclad + 3 tôles de cuivre).
	CDO<UPFRecipe_AltDissipateurGraphite>()->PFSet(LOCTEXT("R_AltDissGr", "Alternative : dissipateur au graphite"), { Amt(AluminumPlate, 4), Amt(Graphite, 2) }, { Amt(HeatSink, 1) }, 8.f, M_Assembler);

	// ------------------------------------------------ Versatilité (2026-12-24, demande de tktoma)
	// Le jeu réutilise ses pièces (6 recettes par objet), nos objets s'enchaînaient (2,6) : trois pièces communes et des alternatives.
	CDO<UPFRecipe_ElectrodeGraphite>()->PFSet(FText::GetEmpty(), { Amt(Graphite, 3), Amt(TigeCu, 1) }, { Amt(Electrode, 2) }, 6.f, M_AssemblerH); // pièce réutilisée
	CDO<UPFRecipe_PlaqueComposite>()->PFSet(FText::GetEmpty(), { Amt(CarbureBore, 1), Amt(AluminumPlate, 3) }, { Amt(PlaqueComposite, 2) }, 8.f, M_AssemblerH); // pièce réutilisée
	CDO<UPFRecipe_BobineAimants>()->PFSet(FText::GetEmpty(), { Amt(Aimant, 2), Amt(TigeCu, 3) }, { Amt(BobineAimants, 2) }, 6.f, M_AssemblerH); // pièce réutilisée
	CDO<UPFRecipe_AltAcierArc>()->PFSet(LOCTEXT("R_AltAcierArc", "Alternative : acier au four à arc"), { Amt(OreIron, 6), Amt(Electrode, 1) }, { Amt(SteelIngot, 6) }, 6.f, M_Foundry); // jeu : 3 minerais + 3 charbon → 3
	CDO<UPFRecipe_AltFerHydrogene>()->PFSet(LOCTEXT("R_AltFerHydrogene", "Alternative : fer réduit à l'hydrogène"), { Amt(OreIron, 6), Amt(Hydrogene, 6) }, { Amt(IronIngot, 9), Amt(Water, 4) }, 6.f, M_Refinery); // 2e usage de l'hydrogène dès le palier 6
	CDO<UPFRecipe_AltStatorAimants>()->PFSet(LOCTEXT("R_AltStatorAimants", "Alternative : stator à aimants"), { Amt(SteelPipe, 4), Amt(BobineAimants, 1) }, { Amt(Stator, 3) }, 12.f, M_Assembler); // jeu : 3 tuyaux + 8 fils → 1
	CDO<UPFRecipe_AltRotorNeodyme>()->PFSet(LOCTEXT("R_AltRotorNeodyme", "Alternative : rotor au néodyme"), { Amt(IronRod, 8), Amt(Neodyme, 1) }, { Amt(Rotor, 2) }, 10.f, M_Assembler); // jeu : 5 tiges + 25 vis → 1 (15 s)
	CDO<UPFRecipe_AltCadreComposite>()->PFSet(LOCTEXT("R_AltCadreComposite", "Alternative : cadre lourd composite"), { Amt(ModularFrame, 4), Amt(PlaqueComposite, 5), Amt(SteelPipe, 20) }, { Amt(HeavyFrame, 1) }, 30.f, M_Manufacturer); // jeu : 5 cadres + 20 tuyaux + 5 poutres encastrées + 120 vis
	CDO<UPFRecipe_AltCarbureBoreArc>()->PFSet(LOCTEXT("R_AltCarbureBoreArc", "Alternative : carbure de bore au four à arc"), { Amt(AcideBorique, 6), Amt(Electrode, 1) }, { Amt(CarbureBore, 2) }, 6.f, M_Refinery); // 6 acide = 3 bore : 2 au lieu de 1
	CDO<UPFRecipe_AltAluminiumElectrolyse>()->PFSet(LOCTEXT("R_AltAluminiumElectrolyse", "Alternative : aluminium par électrolyse"), { Amt(AluminaSolution, 10), Amt(Electrode, 1) }, { Amt(AluminumIngot, 11), Amt(CO2, 2) }, 6.f, M_Refinery); // jeu : 4 alumine → 6 débris ; 6 débris + 5 silice → 4 lingots
	CDO<UPFRecipe_AltVerreBorosilicate>()->PFSet(LOCTEXT("R_AltVerreBorosilicate", "Alternative : verre nucléaire borosilicaté"), { Amt(NuclearWaste, 10), Amt(Silica, 10), Amt(AcideBorique, 4) }, { Amt(Verre, 3) }, 12.f, M_Blender); // le vrai verre nucléaire contient du bore
	CDO<UPFRecipe_AltPoutreVerre>()->PFSet(LOCTEXT("R_AltPoutreVerre", "Alternative : poutre encastrée au verre nucléaire"), { Amt(SteelBeam, 3), Amt(Verre, 1) }, { Amt(EncasedBeam, 2) }, 10.f, M_Assembler); // débouché du verre. Jeu : 3 poutres + 6 béton → 1
	CDO<UPFRecipe_AltRefroidissementCarbo>()->PFSet(LOCTEXT("R_AltRefroidissementCarbo", "Alternative : système de refroidissement à la glace carbonique"), { Amt(HeatSink, 2), Amt(GlaceCarbo, 6), Amt(Water, 5) }, { Amt(CoolingSystem, 1) }, 10.f, M_Blender); // sans puits d'azote
	CDO<UPFRecipe_AltDissipateurNitrure>()->PFSet(LOCTEXT("R_AltDissipateurNitrure", "Alternative : dissipateur au nitrure de bore"), { Amt(AluminumPlate, 4), Amt(NitrureBore, 1) }, { Amt(HeatSink, 2) }, 12.f, M_Assembler);
	CDO<UPFRecipe_AltTurbomoteurNeodyme>()->PFSet(LOCTEXT("R_AltTurbomoteurNeodyme", "Alternative : turbomoteur au néodyme"), { Amt(Motor, 4), Amt(RadioControl, 1), Amt(BobineAimants, 6), Amt(HeatSink, 4) }, { Amt(TurboMotor, 1) }, 32.f, M_Manufacturer); // jeu : 4 systèmes de refroidissement + 2 unités + 4 moteurs + 24 caoutchouc
	CDO<UPFRecipe_AltCellulePlutoniumThorium>()->PFSet(LOCTEXT("R_AltCellulePlutoniumThorium", "Alternative : cellule de plutonium au thorium"), { Amt(PlutoniumPellet, 1), Amt(CelluleTh, 1) }, { Amt(PlutoniumCell, 1) }, 12.f, M_Assembler); // jeu : 2 pastilles + 4 béton → 1
	CDO<UPFRecipe_AltDiamantGraphite>()->PFSet(LOCTEXT("R_AltDiamantGraphite", "Alternative : diamant de graphite"), { Amt(Graphite, 6) }, { Amt(Diamond, 2) }, 4.f, M_Accelerator); // jeu : 20 charbon → 1
	CDO<UPFRecipe_AltOscillateurThorium>()->PFSet(LOCTEXT("R_AltOscillateurThorium", "Alternative : oscillateur de superposition à horloge nucléaire"), { Amt(Thorium, 4), Amt(CrystalOscillator, 1), Amt(DarkMatter, 3), Amt(QuantumEnergy, 25) }, { Amt(QuantumOscillator, 1), Amt(DarkEnergy, 25) }, 12.f, M_Encoder); // jeu : 6 matière noire + 9 tôles Alclad
	CDO<UPFRecipe_AltProcesseurPhotonique>()->PFSet(LOCTEXT("R_AltProcesseurPhotonique", "Alternative : processeur temporel photonique"), { Amt(BatteriePhotonique, 2), Amt(ComputerSuper, 1), Amt(FicsiteMesh, 10), Amt(QuantumEnergy, 25) }, { Amt(TemporalProcessor, 1), Amt(DarkEnergy, 25) }, 20.f, M_Encoder); // jeu : 5 cristaux de temps + 1 + 15
	CDO<UPFRecipe_AltAimantSupraHelium>()->PFSet(LOCTEXT("R_AltAimantSupraHelium", "Alternative : aimant supraconducteur refroidi à l'hélium"), { Amt(Aimant, 4), Amt(HeatSink, 2), Amt(Helium, 15), Amt(AzoteLiquide, 5) }, { Amt(AimantSupra, 1) }, 30.f, M_Blender); // sans système de refroidissement
	CDO<UPFRecipe_AltChargeNeutronsTritium>()->PFSet(LOCTEXT("R_AltChargeNeutronsTritium", "Alternative : charge de neutrons au tritium"), { Amt(ControlRod, 1), Amt(EncasedBeam, 4), Amt(Tritium, 2) }, { Amt(ChargeNeutrons, 3) }, 20.f, M_Accu); // sans SAM ni plasma
	CDO<UPFRecipe_AltPateBlocs>()->PFSet(LOCTEXT("R_AltPateBlocs", "Alternative : pâte nucléaire de blocs compressés"), { Amt(BlocCompresse, 10), Amt(PressureCube, 1), Amt(AzoteLiquide, 10) }, { Amt(NuclearPasta, 1) }, 120.f, M_Accelerator); // jeu : 200 poudre de cuivre
	CDO<UPFRecipe_AltPlasmaHelium3>()->PFSet(LOCTEXT("R_AltPlasmaHelium3", "Alternative : plasma quark-gluon à l'hélium-3"), { Amt(Helium3, 4), Amt(ChargeNeutrons, 1) }, { Amt(PlasmaQG, 40) }, 30.f, M_Accu); // collisions de noyaux légers
	CDO<UPFRecipe_AltCapsuleIridium>()->PFSet(LOCTEXT("R_AltCapsuleIridium", "Alternative : capsule orbitale à bouclier d'iridium"), { Amt(Balise, 1), Amt(Iridium, 80), Amt(ProcesseurQuarks, 2), Amt(ChargePropulsion, 2) }, { Amt(CapsuleOrbitale, 1) }, 180.f, M_Manufacturer); // sans sonde
	CDO<UPFRecipe_AltExotiqueEtoile>()->PFSet(LOCTEXT("R_AltExotiqueEtoile", "Alternative : matière exotique de poussière d'étoile"), { Amt(PoussiereEtoile, 1), Amt(DarkMatter, 2) }, { Amt(MatiereExotique, 4) }, 30.f, M_Accelerator); // sans SAM
	CDO<UPFRecipe_AltEclatStellaire>()->PFSet(LOCTEXT("R_AltEclatStellaire", "Alternative : éclats de puissance stellaires"), { Amt(CristalStellaire, 1), Amt(QuartzCrystal, 12), Amt(QuantumEnergy, 12) }, { Amt(PowerShard, 10), Amt(DarkEnergy, 12) }, 12.f, M_Encoder); // usage du cristal stellaire avant l'Arche
	CDO<UPFRecipe_AltCartoucheBore>()->PFSet(LOCTEXT("R_AltCartoucheBore", "Alternative : cartouches perforantes au carbure de bore"), { Amt(CarbureBore, 1), Amt(GunpowderMK2, 2) }, { Amt(Cartridge, 50) }, 12.f, M_Assembler); // jeu : 3 tôles de cuivre + 2 poudre → 15
	CDO<UPFRecipe_AltPoudreAmmoniac>()->PFSet(LOCTEXT("R_AltPoudreAmmoniac", "Alternative : poudre sans fumée à l'ammoniac"), { Amt(Gunpowder, 2), Amt(Ammoniac, 1) }, { Amt(GunpowderMK2, 2) }, 6.f, M_Refinery); // jeu : 2 poudre noire + 1 résidu de pétrole → 1
	CDO<UPFRecipe_AltSoufreClaus>()->PFSet(LOCTEXT("R_AltSoufreClaus", "Alternative : soufre du gaz toxique (procédé Claus)"), { Amt(GazToxique, 6), Amt(Oxygene, 3) }, { Amt(Sulfur, 3), Amt(Water, 2) }, 6.f, M_Blender); // 2e débouché du gaz toxique
	CDO<UPFRecipe_AltPoutreTrempee>()->PFSet(LOCTEXT("R_AltPoutreTrempee", "Alternative : poutre trempée à la glace"), { Amt(SteelIngot, 4), Amt(Glace, 3) }, { Amt(SteelBeam, 2) }, 6.f, M_Assembler); // jeu : 4 lingots → 1
	CDO<UPFRecipe_AltHydrogeneReformage>()->PFSet(LOCTEXT("R_AltHydrogeneReformage", "Alternative : hydrogène par vaporeformage"), { Amt(MethaneBrut, 6), Amt(Water, 6) }, { Amt(Hydrogene, 15), Amt(CO2, 3) }, 6.f, M_Blender); // sans électrolyseur ; le méthane brut garde sa limite (marais, grisou)
	CDO<UPFRecipe_AltBlindageComposite>()->PFSet(LOCTEXT("R_AltBlindageComposite", "Alternative : blindage étrange composite"), { Amt(MatiereEtrange, 2), Amt(PlaqueComposite, 20) }, { Amt(BlindageEtrange, 1) }, 40.f, M_Assembler); // sans plaque de neutronium
	CDO<UPFRecipe_AltBatterieGraphite>()->PFSet(LOCTEXT("R_AltBatterieGraphite", "Alternative : batterie à électrode de graphite"), { Amt(Carbonate, 2), Amt(Electrode, 1), Amt(SulfuricAcid, 2) }, { Amt(Battery, 2) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltUniteRadioAimants>()->PFSet(LOCTEXT("R_AltUniteRadioAimants", "Alternative : unité de radiocontrôle à bobines"), { Amt(AluminumCasing, 24), Amt(CrystalOscillator, 1), Amt(Computer, 1), Amt(BobineAimants, 2) }, { Amt(RadioControl, 2) }, 48.f, M_Manufacturer); // jeu : 32 boîtiers + 1 oscillateur + 2 ordinateurs (+ 4 aimants) → 2
	CDO<UPFRecipe_AltLimiteurNitrure>()->PFSet(LOCTEXT("R_AltLimiteurNitrure", "Alternative : limiteur d'IA au nitrure de bore"), { Amt(HighSpeedWire, 20), Amt(NitrureBore, 1) }, { Amt(AILimiter, 2) }, 12.f, M_Assembler); // jeu : 5 tôles de cuivre + 20 fils rapides → 1
	CDO<UPFRecipe_AltCarburantCatalyse>()->PFSet(LOCTEXT("R_AltCarburantCatalyse", "Alternative : carburant par craquage catalytique"), { Amt(HeavyOilResidue, 6), Amt(Oxyde, 1) }, { Amt(LiquidFuel, 9) }, 6.f, M_Refinery); // les terres rares sont le vrai catalyseur des raffineries
	CDO<UPFRecipe_AltChargeNeutronsTritium>()->PFSetVariablePower(PFBalance::AccuChargeNeutronsMW, 0.f);
	CDO<UPFRecipe_AltPlasmaHelium3>()->PFSetVariablePower(PFBalance::AccuPlasmaQGMW, 0.f);
	CDO<UPFRecipe_AltExotiqueEtoile>()->PFSetVariablePower(PFBalance::ExotiqueMinMW, PFBalance::ExotiquePlageMW);

	// ---------------------- Électricité variable (accélérateur) : copiée de la recette du jeu équivalente
	{
		const auto CopyVariablePower = [](UPFRecipeBase* Recipe, const TCHAR* GameRecipe)
		{
			const UFGRecipe* Ref = LoadGameCDO<UFGRecipe>(PFPaths::Game(GameRecipe));
			if (Recipe && Ref)
			{
				Recipe->PFSetVariablePower(Ref->GetPowerConsumptionConstant(), Ref->GetPowerConsumptionFactor());
			}
		};
		CopyVariablePower(CDO<UPFRecipe_PlutoniumIrradie>(), TEXT("Recipes/HadronCollider/Recipe_Plutonium"));
		CopyVariablePower(CDO<UPFRecipe_Plasma>(), TEXT("Recipes/Converter/Recipe_DarkEnergy")); // convertisseur (2026-12-11 soir)
		// Encodeur quantique et convertisseur : électricité variable selon la recette, copiée d'une recette du jeu proche.
		CopyVariablePower(CDO<UPFRecipe_EmetteurLaser>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_BatteriePhotonique>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_AltEclatExotique>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_AltCristalTempsPlasma>(), TEXT("Recipes/Converter/Recipe_TimeCrystal"));
		// Versatilité (2026-12-24)
		CopyVariablePower(CDO<UPFRecipe_AltDiamantGraphite>(), TEXT("Recipes/HadronCollider/Recipe_Diamond"));
		CopyVariablePower(CDO<UPFRecipe_AltPateBlocs>(), TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_9"));
		CopyVariablePower(CDO<UPFRecipe_AltOscillateurThorium>(), TEXT("Recipes/QuantumEncoder/Recipe_SuperpositionOscillator"));
		CopyVariablePower(CDO<UPFRecipe_AltProcesseurPhotonique>(), TEXT("Recipes/QuantumEncoder/Recipe_TemporalProcessor"));
		CopyVariablePower(CDO<UPFRecipe_AltEclatStellaire>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		// Paliers 10 et 11 (2026-12-12)
		CopyVariablePower(CDO<UPFRecipe_ProcesseurQuarks>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_ArcheCoeur>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_CristalStellaire>(), TEXT("Recipes/Converter/Recipe_TimeCrystal"));
	}

	// ------------------------------------ Contenu du 2026-12-11 (tktoma : « fait le »)
	// Tige de cuivre → fil → câble
	CDO<UPFRecipe_AltFilEtire>()->PFSet(LOCTEXT("R_AltFil", "Alternative : fil étiré"), { Amt(TigeCu, 2) }, { Amt(Wire, 5) }, 6.f, M_Constructor); // jeu : 1 lingot → 2 fils
	CDO<UPFRecipe_AltCableTorsade>()->PFSet(LOCTEXT("R_AltCabTors", "Alternative : câble torsadé"), { Amt(TigeCu, 3), Amt(Rubber, 1) }, { Amt(Cable, 4) }, 8.f, M_Assembler);
	// Alternatives chiffrées (liste « encore à chiffrer » du plan de contenu)
	CDO<UPFRecipe_AltDissipateurArgon>()->PFSet(LOCTEXT("R_AltDissAr", "Alternative : dissipateur soudé à l'argon"), { Amt(AluminumPlate, 5), Amt(CopperSheet, 3), Amt(Argon, 1) }, { Amt(HeatSink, 2) }, 12.f, M_Blender);
	CDO<UPFRecipe_AltTurbomoteurSupra>()->PFSet(LOCTEXT("R_AltTurbo", "Alternative : turbomoteur supraconducteur"), { Amt(Motor, 4), Amt(RadioControl, 2), Amt(AimantSupra, 1) }, { Amt(TurboMotor, 1) }, 32.f, M_Manufacturer); // jeu : 4 systèmes de refroidissement + 2 unités + 4 moteurs + 24 caoutchouc
	CDO<UPFRecipe_AltSupercalculateurRefroidi>()->PFSet(LOCTEXT("R_AltSuper", "Alternative : supercalculateur refroidi"), { Amt(Computer, 3), Amt(AILimiter, 2), Amt(HSConnector, 3), Amt(BidonAzote, 2) }, { Amt(ComputerSuper, 1) }, 32.f, M_Manufacturer); // jeu : 4 ordinateurs + 2 + 3 + 28 plastique
	CDO<UPFRecipe_AltCadreHelium>()->PFSet(LOCTEXT("R_AltCadreHe", "Alternative : cadre fusionné à l'hélium"), { Amt(HeavyFrame, 1), Amt(AluminumCasing, 40), Amt(Helium, 15) }, { Amt(FusedFrame, 1) }, 40.f, M_Blender); // jeu : 50 boîtiers + 25 azote
	CDO<UPFRecipe_AltCableSupra>()->PFSet(LOCTEXT("R_AltCabSupra", "Alternative : câble supraconducteur"), { Amt(Wire, 6), Amt(Oxyde, 1) }, { Amt(Cable, 5) }, 6.f, M_Assembler); // terres rares = supraconducteur (jeu : 2 fils → 1)
	// Combustible au deutérium : fusion D-D, sans tritium (donc sans chambre ni déchets). 24/12 : elle ne coûtait que 13 % des minerais de la pastille
	// normale ; pris au lithium (deutérure de lithium, le vrai combustible sec), elle en coûte environ 40 %.
	CDO<UPFRecipe_AltPastilleDD>()->PFSet(LOCTEXT("R_AltDD", "Alternative : pastille deutérium-deutérium"), { Amt(Deuterium, 8), Amt(Bore, 3), Amt(LingotLi, 5) }, { Amt(Pastille, 1) }, 24.f, M_Blender);
	CDO<UPFRecipe_AltAlcladLithium>()->PFSet(LOCTEXT("R_AltAlLi", "Alternative : tôle en alliage aluminium-lithium"), { Amt(AluminumIngot, 3), Amt(LingotLi, 1) }, { Amt(AluminumPlate, 4) }, 6.f, M_Assembler); // jeu : 3 alu + 1 cuivre → 3
	CDO<UPFRecipe_AltAlumineBoue>()->PFSet(LOCTEXT("R_AltAlBoue", "Alternative : alumine de boue rouge"), { Amt(BoueRouge, 15), Amt(Water, 10) }, { Amt(AluminaSolution, 6), Amt(Silica, 2) }, 6.f, M_Refinery);
	CDO<UPFRecipe_AltPlastiqueCO2>()->PFSet(LOCTEXT("R_AltPlCO2", "Alternative : plastique au CO2"), { Amt(PolymerResin, 6), Amt(CO2, 3), Amt(Water, 2) }, { Amt(Plastic, 5) }, 6.f, M_Blender); // jeu : 6 résine + 2 eau → 2
	// Purification du quartz : verre borosilicaté (silice + bore), au lieu de refaire les alternatives du jeu.
	CDO<UPFRecipe_AltQuartzBorosilicate>()->PFSet(LOCTEXT("R_AltQuartz", "Alternative : cristal borosilicaté"), { Amt(Silica, 4), Amt(Bore, 1) }, { Amt(QuartzCrystal, 3) }, 6.f, M_Foundry);
	// Stabilisateur de plasma : pièce de la centrale à fusion.
	CDO<UPFRecipe_StabilisateurPlasma>()->PFSet(FText::GetEmpty(), { Amt(AimantSupra, 2), Amt(NitrureBore, 4), Amt(FusedFrame, 2), Amt(ComputerSuper, 4) }, { Amt(Stabilisateur, 1) }, 60.f, M_ManufacturerH);

	// ------------------------------------ Sous-produits et minerais rares, suite (2026-12-11, idées 1 à 7 validées par tktoma)
	// Procédé Müller-Kühne : le gypse redevient acide sulfurique (et béton).
	CDO<UPFRecipe_MullerKuehne>()->PFSet(LOCTEXT("R_MullerK", "Procédé Müller-Kühne"), { Amt(Gypse, 4), Amt(Coal, 1), Amt(Water, 2) }, { Amt(SulfuricAcid, 2), Amt(Concrete, 2) }, 6.f, M_Blender);
	// La boue rouge est riche en oxyde de fer.
	CDO<UPFRecipe_FerBoueRouge>()->PFSet(LOCTEXT("R_FerBoue", "Fer de boue rouge"), { Amt(BoueRouge, 10), Amt(Coal, 2) }, { Amt(IronIngot, 4) }, 6.f, M_Foundry);
	CDO<UPFRecipe_LaineRoche>()->PFSet(LOCTEXT("R_Laine", "Laine de roche"), { Amt(Laitier, 5) }, { Amt(LaineRoche, 2) }, 4.f, M_ConstructorH);
	CDO<UPFRecipe_LaineRocheCalcaire>()->PFSet(LOCTEXT("R_LaineCalc", "Laine de roche au calcaire"), { Amt(Stone, 4), Amt(Coal, 1) }, { Amt(LaineRoche, 2) }, 4.f, M_Foundry); // 2026-12-12 : sans laitier (Gaz)
	// Filtre sans tissu (donc sans mycélium ramassé à la main). Jeu : 2 tissus + 4 charbon + 2 plaques de fer.
	CDO<UPFRecipe_AltFiltreLaine>()->PFSet(LOCTEXT("R_AltFiltre", "Alternative : filtre à la laine de roche"), { Amt(LaineRoche, 2), Amt(Coal, 4), Amt(IronPlate, 2) }, { Amt(GasFilter, 1) }, 8.f, M_Manufacturer);
	// Jeu (modifié par le mod) : 2 dissipateurs + 2 caoutchouc + 5 eau + 12 azote liquide.
	CDO<UPFRecipe_AltRefroidissementIsole>()->PFSet(LOCTEXT("R_AltRefrIso", "Alternative : système de refroidissement isolé"), { Amt(HeatSink, 2), Amt(LaineRoche, 2), Amt(Water, 5), Amt(AzoteLiquide, 6) }, { Amt(CoolingSystem, 1) }, 10.f, M_Blender);
	CDO<UPFRecipe_AltMoteurAimants>()->PFSet(LOCTEXT("R_AltMoteur", "Alternative : moteur à aimants permanents"), { Amt(Rotor, 2), Amt(Stator, 2), Amt(Aimant, 1) }, { Amt(Motor, 3) }, 12.f, M_Manufacturer); // jeu : 2 + 2 → 1
	// Niobate de lithium (vrais filtres radio). Jeu : 36 cristaux + 28 câbles + 5 plaques renforcées → 2 (120 s).
	CDO<UPFRecipe_AltOscillateurLithium>()->PFSet(LOCTEXT("R_AltOsc", "Alternative : oscillateur au niobate de lithium"), { Amt(QuartzCrystal, 18), Amt(Carbonate, 4), Amt(Cable, 20), Amt(ReinforcedPlate, 4) }, { Amt(CrystalOscillator, 2) }, 90.f, M_Manufacturer);
	CDO<UPFRecipe_AltFerOxygene>()->PFSet(LOCTEXT("R_AltFerO2", "Alternative : haut fourneau à l'oxygène"), { Amt(IronOre, 6), Amt(Oxygene, 3) }, { Amt(IronIngot, 9), Amt(CO2, 1) }, 6.f, M_Refinery);
	CDO<UPFRecipe_AltBoitierArgon>()->PFSet(LOCTEXT("R_AltBoitAr", "Alternative : boîtier soudé à l'argon"), { Amt(AluminumIngot, 6), Amt(Argon, 1) }, { Amt(AluminumCasing, 6) }, 4.f, M_Blender); // jeu : 3 → 2
	// Hydrogène et ammoniac (2026-12-11). Pas d'ammoniac carburant : l'hydrogène vient de l'électricité (pas de boucle d'énergie).
	CDO<UPFRecipe_ElectrolyseEau>()->PFSet(LOCTEXT("R_ElectroEau", "Électrolyse de l'eau"), { Amt(Water, 10) }, { Amt(Hydrogene, 10), Amt(Oxygene, 5) }, 6.f, M_Electro);
	CDO<UPFRecipe_SyntheseAmmoniac>()->PFSet(LOCTEXT("R_Ammoniac", "Synthèse de l'ammoniac (Haber-Bosch)"), { Amt(Hydrogene, 6), Amt(Nitrogen, 2) }, { Amt(Ammoniac, 4) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltAcideOstwald>()->PFSet(LOCTEXT("R_AltOstwald", "Alternative : acide nitrique (procédé Ostwald)"), { Amt(Ammoniac, 4), Amt(Oxygene, 6) }, { Amt(NitricAcid, 4) }, 6.f, M_Blender);
	// Le résidu de pétrole lourd reste la limite (pétrole) : 2,25 carburants par résidu contre 2 pour le carburant dilué du jeu.
	CDO<UPFRecipe_AltCarburantHydrocraquage>()->PFSet(LOCTEXT("R_AltHydrocraq", "Alternative : carburant par hydrocraquage"), { Amt(HeavyOilResidue, 4), Amt(Hydrogene, 4) }, { Amt(LiquidFuel, 9) }, 6.f, M_Blender);

	// ------------------------------------ Palier « Hautes énergies » (2026-12-11 soir, idées de tktoma)
	// Matière exotique : SAM + cristaux de matière noire du jeu dans l'accélérateur (électricité variable).
	CDO<UPFRecipe_MatiereExotique>()->PFSet(FText::GetEmpty(), { Amt(SAMOre, 10), Amt(DarkMatter, 2) }, { Amt(MatiereExotique, 1) }, 30.f, M_Accelerator);
	CDO<UPFRecipe_MatiereExotique>()->PFSetVariablePower(PFBalance::ExotiqueMinMW, PFBalance::ExotiquePlageMW);
	// Plasma (tktoma, 2026-12-11 soir : remplace les cellules d'uranium) : hydrogène ionisé par le SAM, dans le convertisseur.
	CDO<UPFRecipe_Plasma>()->PFSet(FText::GetEmpty(), { Amt(SAMIngot, 1), Amt(Hydrogene, 20) }, { Amt(Plasma, 10) }, 6.f, M_Converter);
	// Charge de neutrons : plasma + pièces du jeu classique (barre de contrôle, poutres encastrées).
	CDO<UPFRecipe_ChargeNeutrons>()->PFSet(FText::GetEmpty(), { Amt(ControlRod, 1), Amt(EncasedBeam, 4), Amt(Plasma, 10) }, { Amt(ChargeNeutrons, 2) }, 20.f, M_Accu);
	CDO<UPFRecipe_ChargeNeutrons>()->PFSetVariablePower(PFBalance::AccuChargeNeutronsMW, 0.f);
	CDO<UPFRecipe_CapsuleTrouNoir>()->PFSet(FText::GetEmpty(), { Amt(AimantSupra, 2), Amt(Stabilisateur, 1), Amt(FicsiteMesh, 20), Amt(QuantumOscillator, 1) }, { Amt(CapsuleTrouNoir, 1) }, 60.f, M_ManufacturerH);
	// Trou noir : la matière exotique s'effondre ; une partie ressort (sous-produit).
	CDO<UPFRecipe_TrouNoir>()->PFSet(FText::GetEmpty(), { Amt(MatiereExotique, 4) }, { Amt(TrouNoir, 1), Amt(MatiereExotique, 1) }, 120.f, M_Accu);
	CDO<UPFRecipe_TrouNoir>()->PFSetVariablePower(PFBalance::AccuTrouNoirMinMW, PFBalance::AccuTrouNoirPlageMW);
	CDO<UPFRecipe_TrouNoirEncapsule>()->PFSet(FText::GetEmpty(), { Amt(CapsuleTrouNoir, 1), Amt(TrouNoir, 1) }, { Amt(TrouNoirEncapsule, 1) }, 10.f, M_Assembler);
	// Encodeur quantique du jeu : la matière photonique ressort en résidu de matière noire, comme ses recettes.
	CDO<UPFRecipe_EmetteurLaser>()->PFSet(FText::GetEmpty(), { Amt(Diamond, 2), Amt(ChargeNeutrons, 1), Amt(FicsiteMesh, 5), Amt(QuantumEnergy, 20) }, { Amt(EmetteurLaser, 1), Amt(DarkEnergy, 20) }, 30.f, M_Encoder);
	CDO<UPFRecipe_BatteriePhotonique>()->PFSet(FText::GetEmpty(), { Amt(Battery, 1), Amt(TimeCrystal, 1), Amt(QuantumEnergy, 20) }, { Amt(BatteriePhotonique, 1), Amt(DarkEnergy, 20) }, 12.f, M_Encoder);
	// Alternative : cellules de singularité d'un trou noir (jeu : pâte nucléaire + 20 matière noire + 100 plaques + 200 béton → 10).
	CDO<UPFRecipe_AltSingulariteTrouNoir>()->PFSet(LOCTEXT("R_AltSingTN", "Alternative : cellules de singularité d'un trou noir"), { Amt(TrouNoirEncapsule, 1), Amt(IronPlate, 100), Amt(Concrete, 200) }, { Amt(SingularityCell, 20) }, 60.f, M_Manufacturer);
	// Alternatives de fin de partie (tktoma, 2026-12-11 19:54)
	// Éclat synthétique (jeu : 2 cristaux de temps + 2 matière noire + 12 cristaux de quartz + 12 matière photonique → 1 + 12 résidu).
	CDO<UPFRecipe_AltEclatExotique>()->PFSet(LOCTEXT("R_AltEclatExo", "Alternative : éclat de puissance à la matière exotique"), { Amt(MatiereExotique, 1), Amt(DarkMatter, 2), Amt(QuartzCrystal, 12), Amt(QuantumEnergy, 12) }, { Amt(PowerShard, 1), Amt(DarkEnergy, 12) }, 12.f, M_Encoder);
	// Cristal de temps (jeu : 2 diamants → 1, 10 s, convertisseur). « Un peu plus dur » : moins de diamants, mais du plasma et plus lent.

	// ------------------------------------------------ Paliers 10 et 11 (2026-12-12, PLAN_CONTENU section 8)
	// Matière dégénérée (10-2)
	CDO<UPFRecipe_PlasmaQG>()->PFSet(FText::GetEmpty(), { Amt(Plasma, 20), Amt(ChargeNeutrons, 1) }, { Amt(PlasmaQG, 10) }, 30.f, M_Accu);
	CDO<UPFRecipe_PlasmaQG>()->PFSetVariablePower(PFBalance::AccuPlasmaQGMW, 0.f);
	CDO<UPFRecipe_BlocCompresseFer>()->PFSet(LOCTEXT("R_BlocFer", "Bloc compressé de fer"), { Amt(OreIron, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_BlocCompresseCuivre>()->PFSet(LOCTEXT("R_BlocCuivre", "Bloc compressé de cuivre"), { Amt(OreCopper, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_BlocCompresseCalcaire>()->PFSet(LOCTEXT("R_BlocCalcaire", "Bloc compressé de calcaire"), { Amt(Stone, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_BlocCompresseCharbon>()->PFSet(LOCTEXT("R_BlocCharbon", "Bloc compressé de charbon"), { Amt(Coal, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_Neutronium>()->PFSet(FText::GetEmpty(), { Amt(BlocCompresse, 25), Amt(SingularityCell, 1), Amt(PlasmaQG, 10) }, { Amt(Neutronium, 1) }, 60.f, M_Accu);
	CDO<UPFRecipe_Neutronium>()->PFSetVariablePower(PFBalance::AccuNeutroniumMW, 0.f);
	CDO<UPFRecipe_PlaqueNeutronium>()->PFSet(FText::GetEmpty(), { Amt(Neutronium, 1), Amt(EncasedBeam, 10) }, { Amt(PlaqueNeutronium, 4) }, 30.f, M_AssemblerH);
	// Magnétisme extrême (10-3) ; processeur à quarks et stabilisateur de champ avancés ici (pas de bâtiment requis)
	CDO<UPFRecipe_Monopole>()->PFSet(FText::GetEmpty(), { Amt(AimantSupra, 2), Amt(Neutronium, 1), Amt(PlasmaQG, 10) }, { Amt(Monopole, 1) }, 60.f, M_Accelerator);
	CDO<UPFRecipe_Monopole>()->PFSetVariablePower(PFBalance::MonopoleMinMW, PFBalance::MonopolePlageMW);
	CDO<UPFRecipe_BobineMonopolaire>()->PFSet(FText::GetEmpty(), { Amt(Monopole, 1), Amt(AimantSupra, 2), Amt(FicsiteMesh, 10) }, { Amt(BobineMonopolaire, 1) }, 60.f, M_ManufacturerH);
	CDO<UPFRecipe_MatiereEtrange>()->PFSet(FText::GetEmpty(), { Amt(Neutronium, 1), Amt(PlasmaQG, 10) }, { Amt(MatiereEtrange, 2) }, 60.f, M_Accelerator);
	CDO<UPFRecipe_MatiereEtrange>()->PFSetVariablePower(PFBalance::EtrangeMinMW, PFBalance::EtrangePlageMW);
	CDO<UPFRecipe_BlindageEtrange>()->PFSet(FText::GetEmpty(), { Amt(MatiereEtrange, 2), Amt(PlaqueNeutronium, 4) }, { Amt(BlindageEtrange, 1) }, 40.f, M_AssemblerH);
	CDO<UPFRecipe_ProcesseurQuarks>()->PFSet(FText::GetEmpty(), { Amt(MatiereEtrange, 1), Amt(TemporalProcessor, 2), Amt(QuantumEnergy, 10) }, { Amt(ProcesseurQuarks, 1), Amt(DarkEnergy, 10) }, 60.f, M_Encoder);
	CDO<UPFRecipe_StabilisateurChamp>()->PFSet(FText::GetEmpty(), { Amt(BobineMonopolaire, 2), Amt(Stabilisateur, 1), Amt(TrouNoirEncapsule, 1) }, { Amt(StabilisateurChamp, 1) }, 90.f, M_Manufacturer);
	// Matériaux spatiaux (11-3) : iridium, poussière d'étoile et hélium-3 viendront des sondes (11-2)
	CDO<UPFRecipe_AlliageIrNeutronium>()->PFSet(FText::GetEmpty(), { Amt(Iridium, 2), Amt(Neutronium, 1) }, { Amt(AlliageIrNeutronium, 2) }, 20.f, M_Foundry);
	CDO<UPFRecipe_CristalStellaire>()->PFSet(FText::GetEmpty(), { Amt(PoussiereEtoile, 5), Amt(TimeCrystal, 1), Amt(PlasmaQG, 10) }, { Amt(CristalStellaire, 1) }, 30.f, M_Converter);
	CDO<UPFRecipe_PastilleDHe3>()->PFSet(FText::GetEmpty(), { Amt(Deuterium, 2), Amt(Helium3, 2), Amt(Bore, 1) }, { Amt(PastilleDHe3, 1) }, 24.f, M_Blender);
	// Antimatière (10-4) : piège magnétique et convoyeur magnétique obligatoires (voir APFSpaceSubsystem)
	CDO<UPFRecipe_Antimatiere>()->PFSet(FText::GetEmpty(), { Amt(PlasmaQG, 20), Amt(Monopole, 2) }, { Amt(Antimatiere, 1) }, 120.f, M_Accu);
	CDO<UPFRecipe_Antimatiere>()->PFSetVariablePower(PFBalance::AntimatiereMinMW, PFBalance::AntimatierePlageMW);
	CDO<UPFRecipe_ChargePropulsion>()->PFSet(FText::GetEmpty(), { Amt(Antimatiere, 1), Amt(PlaqueNeutronium, 2), Amt(BobineMonopolaire, 1) }, { Amt(ChargePropulsion, 1) }, 60.f, M_Manufacturer);
	// Catapulte orbitale (11-1) et prospection spatiale (11-2)
	CDO<UPFRecipe_SondeExtraction>()->PFSet(FText::GetEmpty(), { Amt(PlaqueNeutronium, 4), Amt(ProcesseurQuarks, 1), Amt(TurboMotor, 2), Amt(BatteriePhotonique, 10) }, { Amt(SondeExtraction, 1) }, 120.f, M_Manufacturer);
	// Capsules (25/12, tktoma) : sonde + charge de propulsion, plus une balise (butin extraterrestre) ou des batteries photoniques (disques durs).
	CDO<UPFRecipe_Balise>()->PFSet(FText::GetEmpty(), { Amt(RadioControl, 1), Amt(AluminumCasing, 5) }, { Amt(Balise, 2) }, 30.f, M_Assembler);
	CDO<UPFRecipe_CapsuleOrbitale>()->PFSet(FText::GetEmpty(), { Amt(Balise, 1), Amt(SondeExtraction, 2), Amt(ChargePropulsion, 2) }, { Amt(CapsuleOrbitale, 1) }, 120.f, M_Manufacturer); // 25/12, tktoma : Somersloops plus chers et plus longs
	CDO<UPFRecipe_CapsuleRessources>()->PFSet(FText::GetEmpty(), { Amt(SondeExtraction, 1), Amt(ChargePropulsion, 1) }, { Amt(CapsuleRessources, 1) }, 60.f, M_Assembler);
	CDO<UPFRecipe_CapsuleDisque>()->PFSet(FText::GetEmpty(), { Amt(SondeExtraction, 1), Amt(ChargePropulsion, 1), Amt(BatteriePhotonique, 5) }, { Amt(CapsuleDisque, 1) }, 60.f, M_Manufacturer);
	// Lancements. La récolte d'abord, la capsule cassée ensuite : le HUB et la liste des recettes ne montrent que le premier produit.
	CDO<UPFRecipe_LancementCapsule>()->PFSet(LOCTEXT("R_Lancement", "Lancement d'une capsule orbitale"), { Amt(CapsuleOrbitale, 1) }, {}, 600.f, M_Catapulte); // aussi long qu'une mission
	CDO<UPFRecipe_MissionIridium>()->PFSet(LOCTEXT("R_MissionIr", "Mission : iridium"), { Amt(CapsuleRessources, 1) }, { Amt(Iridium, 200), Amt(CapsuleCassee, 1) }, 600.f, M_Catapulte);
	CDO<UPFRecipe_MissionPoussiere>()->PFSet(LOCTEXT("R_MissionPous", "Mission : poussière d'étoile"), { Amt(CapsuleRessources, 1) }, { Amt(PoussiereEtoile, 100), Amt(CapsuleCassee, 1) }, 600.f, M_Catapulte);
	CDO<UPFRecipe_MissionHelium3>()->PFSet(LOCTEXT("R_MissionHe3", "Mission : hélium-3"), { Amt(CapsuleRessources, 1) }, { Amt(Helium3, 300), Amt(CapsuleCassee, 1) }, 600.f, M_Catapulte);
	// Épaves en orbite (2026-12-24) : 5 disques durs. Avec nos alternatives, les 118 disques de la carte ne suffisent plus ; le jeu en vend aussi à la boutique (100 coupons).
	const auto DisqueDur = LoadItem(TEXT("/Game/FactoryGame/Resource/Environment/CrashSites/Desc_HardDrive.Desc_HardDrive_C"));
	CDO<UPFRecipe_MissionEpaves>()->PFSet(LOCTEXT("R_MissionEpaves", "Mission : épaves en orbite"), { Amt(CapsuleDisque, 1) }, { Amt(DisqueDur, 5), Amt(CapsuleCassee, 1) }, 600.f, M_Catapulte);
	// Capsules cassées, réparties par l'essai du 25/12 (100 missions, coût des sondes rendu : 30 %, 20 %, 32 % ; 65 % au plus avec des Somersloops,
	// donc jamais de sonde gratuite). Métaux ou électronique : la moitié de ce que la sonde contenait, d'un seul côté. Remise en état : un tiers de tout.
	CDO<UPFRecipe_RecycleCapsuleTri>()->PFSet(LOCTEXT("R_RecycleTri", "Recyclage de capsule : métaux"), { Amt(CapsuleCassee, 1) }, { Amt(PlaqueNeutronium, 2), Amt(TurboMotor, 1) }, 30.f, M_Tri);
	CDO<UPFRecipe_RecycleCapsuleElectronique>()->PFSet(LOCTEXT("R_RecycleElectronique", "Recyclage de capsules : électronique"), { Amt(CapsuleCassee, 2) }, { Amt(ProcesseurQuarks, 1), Amt(BatteriePhotonique, 10) }, 60.f, M_Tri);
	CDO<UPFRecipe_SondeRemiseEnEtat>()->PFSet(LOCTEXT("R_SondeRemise", "Sonde remise en état"), { Amt(CapsuleCassee, 3), Amt(BatteriePhotonique, 10) }, { Amt(SondeExtraction, 1) }, 120.f, M_Assembler);
	for (UPFRecipeBase* Launch : { (UPFRecipeBase*)CDO<UPFRecipe_LancementCapsule>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionIridium>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionPoussiere>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionHelium3>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionEpaves>() })
	{
		Launch->PFSetVariablePower(PFBalance::CatapultMinMW, PFBalance::CatapultPlageMW);
	}
	// L'Arche (11-4) : les 4 pièces à livrer par l'ascenseur (phase 6)
	CDO<UPFRecipe_ArcheCoque>()->PFSet(FText::GetEmpty(), { Amt(AlliageIrNeutronium, 10), Amt(BlindageEtrange, 4), Amt(FusedFrame, 20), Amt(StabilisateurChamp, 1) }, { Amt(ArcheCoque, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_ArchePropulseur>()->PFSet(FText::GetEmpty(), { Amt(ChargePropulsion, 4), Amt(BobineMonopolaire, 2), Amt(CoolingSystem, 10), Amt(AlliageIrNeutronium, 2) }, { Amt(ArchePropulseur, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_ArcheMoteur>()->PFSet(FText::GetEmpty(), { Amt(TrouNoirEncapsule, 1), Amt(StabilisateurChamp, 4), Amt(Monopole, 4), Amt(MatiereExotique, 1) }, { Amt(ArcheMoteur, 1) }, 180.f, M_Manufacturer);
	CDO<UPFRecipe_ArcheCoeur>()->PFSet(FText::GetEmpty(), { Amt(ProcesseurQuarks, 2), Amt(CristalStellaire, 2), Amt(TemporalProcessor, 1), Amt(QuantumEnergy, 20) }, { Amt(ArcheCoeur, 1), Amt(DarkEnergy, 20) }, 120.f, M_Encoder);
	CDO<UPFRecipe_AltCristalTempsPlasma>()->PFSet(LOCTEXT("R_AltCTPlasma", "Alternative : cristal de temps au plasma"), { Amt(Diamond, 5), Amt(Plasma, 20) }, { Amt(TimeCrystal, 3) }, 20.f, M_Converter);
	// Refroidisseur à la matière photonique excitée (le convertisseur la produit sans ingrédient).
	CDO<UPFRecipe_Refroid_Photonique>()->PFSet(LOCTEXT("R_RfPhoto", "Refroidissement à la matière photonique"), { Amt(QuantumEnergy, 4) }, { Amt(DarkEnergy, 4) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Photonique>()->CoolingCapacity = PFBalance::Cooling_Photonique;

	// ------------------------------------ Nucléaire classique un peu affaibli (2026-12-11)
	if (FuelRod)
	{
		float& RodEnergy = UPFItemBase::PFEnergyOf(FuelRod->GetDefaultObject<UFGItemDescriptor>());
		RodEnergy *= PFBalance::UraniumRodEnergyFactor;
		UE_LOG(LogProjetFusion, Display, TEXT("Barre d'uranium : %.0f MJ (x %.2f)"), RodEnergy, PFBalance::UraniumRodEnergyFactor);
	}

	// ------------------------------------ Conditionneur du jeu (2026-12-10, B5)
	// Comme le jeu : gaz = 4 m³ par bouteille de gaz (1 s) ; liquides = 2 m³ pour 2 bidons (2 s).
	{
		struct FPack { UPFRecipeBase* Pack; UPFRecipeBase* Unpack; TSubclassOf<UFGItemDescriptor> Fluid; TSubclassOf<UFGItemDescriptor> Packed; FText PackName; FText UnpackName; };
		const FPack Gases[] = {
			{ CDO<UPFRecipe_ConditionnerOxygene>(), CDO<UPFRecipe_DeconditionnerOxygene>(), Oxygene, I<UPFDesc_BidonOxygene>(), LOCTEXT("R_POx", "Oxygène conditionné"), LOCTEXT("R_UOx", "Déconditionnement de l'oxygène") },
			{ CDO<UPFRecipe_ConditionnerArgon>(), CDO<UPFRecipe_DeconditionnerArgon>(), Argon, I<UPFDesc_BidonArgon>(), LOCTEXT("R_PAr", "Argon conditionné"), LOCTEXT("R_UAr", "Déconditionnement de l'argon") },
			{ CDO<UPFRecipe_ConditionnerMethane>(), CDO<UPFRecipe_DeconditionnerMethane>(), Methane, I<UPFDesc_BidonMethane>(), LOCTEXT("R_PMe", "Méthane conditionné"), LOCTEXT("R_UMe", "Déconditionnement du méthane") },
			{ CDO<UPFRecipe_ConditionnerHelium>(), CDO<UPFRecipe_DeconditionnerHelium>(), Helium, I<UPFDesc_BidonHelium>(), LOCTEXT("R_PHe", "Hélium conditionné"), LOCTEXT("R_UHe", "Déconditionnement de l'hélium") },
			{ CDO<UPFRecipe_ConditionnerDeuterium>(), CDO<UPFRecipe_DeconditionnerDeuterium>(), Deuterium, I<UPFDesc_BidonDeuterium>(), LOCTEXT("R_PDe", "Deutérium conditionné"), LOCTEXT("R_UDe", "Déconditionnement du deutérium") },
			{ CDO<UPFRecipe_ConditionnerTritium>(), CDO<UPFRecipe_DeconditionnerTritium>(), Tritium, I<UPFDesc_BidonTritium>(), LOCTEXT("R_PTr", "Tritium conditionné"), LOCTEXT("R_UTr", "Déconditionnement du tritium") },
		};
		for (const FPack& P : Gases)
		{
			P.Pack->PFSet(P.PackName, { Amt(P.Fluid, 4), Amt(GasTank, 1) }, { Amt(P.Packed, 1) }, 1.f, M_Packager);
			P.Unpack->PFSet(P.UnpackName, { Amt(P.Packed, 1) }, { Amt(P.Fluid, 4), Amt(GasTank, 1) }, 1.f, M_Packager);
		}
		const FPack Liquids[] = {
			{ CDO<UPFRecipe_ConditionnerAzoteLiquide>(), CDO<UPFRecipe_DeconditionnerAzoteLiquide>(), AzoteLiquide, I<UPFDesc_BidonAzoteLiquide>(), LOCTEXT("R_PLN", "Azote liquide conditionné"), LOCTEXT("R_ULN", "Déconditionnement de l'azote liquide") },
			{ CDO<UPFRecipe_ConditionnerEauLourde>(), CDO<UPFRecipe_DeconditionnerEauLourde>(), EauLourde, I<UPFDesc_BidonEauLourde>(), LOCTEXT("R_PEL", "Eau lourde conditionnée"), LOCTEXT("R_UEL", "Déconditionnement de l'eau lourde") },
			{ CDO<UPFRecipe_ConditionnerCarburantOxygene>(), CDO<UPFRecipe_DeconditionnerCarburantOxygene>(), CarbOxy, I<UPFDesc_BidonCarburantOxygene>(), LOCTEXT("R_PCO", "Carburant oxygéné conditionné"), LOCTEXT("R_UCO", "Déconditionnement du carburant oxygéné") },
		};
		for (const FPack& P : Liquids)
		{
			P.Pack->PFSet(P.PackName, { Amt(P.Fluid, 2), Amt(FluidCanister, 2) }, { Amt(P.Packed, 2) }, 2.f, M_Packager);
			P.Unpack->PFSet(P.UnpackName, { Amt(P.Packed, 2) }, { Amt(P.Fluid, 2), Amt(FluidCanister, 2) }, 1.f, M_Packager);
		}
	}
}

// Recettes du jeu modifiées (2026-12-10)
void PFData::ApplyGameRecipes()
{
	using namespace PFPaths;

	// Les ressources du mod passent d'abord par les machines du jeu ; ces recettes utilisent les produits transformés.
	{
		const auto Recipe = [](const TCHAR* RelativePath) { return LoadGameCDO<UFGRecipe>(PFPaths::Game(RelativePath)); };
		// Nucléaire : l'uranium doit être enrichi (même quantité de minerai au total : 1 enrichi = 5 minerais).
		PFChangeIngredient(Recipe(TEXT("Recipes/Assembler/Recipe_UraniumCell")), OreUranium, Amt(UraniumEnrichi, 2));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/Parts/Recipe_Alternate_UraniumCell_1")), OreUranium, Amt(UraniumEnrichi, 1));
		// Électronique : oxyde de terres rares.
		PFChangeIngredient(Recipe(TEXT("Recipes/Manufacturer/Recipe_HighSpeedConnector")), nullptr, Amt(Oxyde, 2));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/Parts/Recipe_Alternate_HighSpeedConnector")), nullptr, Amt(Oxyde, 3));
		// Unité de radiocontrôle : aimants permanents.
		PFChangeIngredient(Recipe(TEXT("Recipes/Manufacturer/Recipe_RadioControlUnit")), nullptr, Amt(Aimant, 4));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/Parts/Recipe_Alternate_RadioControlUnit_1")), nullptr, Amt(Aimant, 2));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/New_Update4/Recipe_Alternate_RadioControlSystem")), Rubber, Amt(Aimant, 6));
		// Batteries : carbonate de lithium.
		PFChangeIngredient(Recipe(TEXT("Recipes/Manufacturer/Recipe_Battery")), nullptr, Amt(Carbonate, 1));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/New_Update4/Recipe_Alternate_ClassicBattery")), Wire, Amt(Carbonate, 2));
		// Systèmes de refroidissement : azote liquide (12 m³ = 24 m³ d'azote liquéfié).
		PFChangeIngredient(Recipe(TEXT("Recipes/Blender/Recipe_CoolingSystem")), Nitrogen, Amt(AzoteLiquide, 12));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/New_Update4/Recipe_Alternate_CoolingDevice")), Nitrogen, Amt(AzoteLiquide, 12));
		// Machines du jeu (2026-12-11) : centrale nucléaire au carbure de bore, accélérateur aux aimants permanents.
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_GeneratorNuclear")), nullptr, Amt(CarbureBore, 20));
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_HadronCollider")), nullptr, Amt(Aimant, 20));
		// 2026-12-24 (versatilité) : foreuse Mk3 au néodyme (tuyaux d'acier remplacés), portail sur batteries photoniques (jalon 9-4 → « Hautes énergies »).
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_MinerMk3")), SteelPipe, Amt(Neodyme, 20));
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_Portal")), SAMFluctuator, Amt(BatteriePhotonique, 10));
		// Pièces de l'ascenseur spatial (2026-12-11) : le contenu du mod entre dans les livraisons.
		PFChangeIngredient(Recipe(TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_4")), nullptr, Amt(TigeCu, 10));     // moteur modulaire (phase 2 : avant les aimants) : bobinages
		PFChangeIngredient(Recipe(TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_6")), ControlRod, Amt(Aimant, 4));    // générateur de champ magnétique : 2 aimants par barre de contrôle remplacée
		PFChangeIngredient(Recipe(TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_9")), nullptr, Amt(AzoteLiquide, 10)); // pâte nucléaire : place fluide libre
		// Barre de ficsonium : étape obligatoire par les charges de neutrons (tktoma, 2026-12-11 soir). Jalon 9-5 → prérequis « Hautes énergies ».
		PFChangeIngredient(Recipe(TEXT("Recipes/HadronCollider/Recipe_FicsoniumFuelRod")), ControlRod, Amt(ChargeNeutrons, 2));
	}
}

#undef LOCTEXT_NAMESPACE
