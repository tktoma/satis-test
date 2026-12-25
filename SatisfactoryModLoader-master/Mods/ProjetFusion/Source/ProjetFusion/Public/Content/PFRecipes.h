#pragma once

#include "CoreMinimal.h"
#include "Content/PFContentBase.h"
#include "PFRecipes.generated.h"

// Une classe par recette : le jeu identifie les recettes par leur classe.
// Les données (ingrédients, produits, durée, machine) sont dans PFContent.cpp.

// --------------------------------------------------------- Collecteur de gaz
UCLASS()
class PROJETFUSION_API UPFRecipe_AirAmbiant : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_GazToxique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_GazHelium : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ------------------------------------------- Versatilité (2026-12-24) : pièces réutilisées, alternatives, bidon
UCLASS() class PROJETFUSION_API UPFRecipe_ElectrodeGraphite : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_PlaqueComposite : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_BobineAimants : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltAcierArc : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltFerHydrogene : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltStatorAimants : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltRotorNeodyme : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltCadreComposite : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltCarbureBoreArc : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltAluminiumElectrolyse : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltVerreBorosilicate : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltPoutreVerre : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltRefroidissementCarbo : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltDissipateurNitrure : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltTurbomoteurNeodyme : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltCellulePlutoniumThorium : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltDiamantGraphite : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltOscillateurThorium : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltProcesseurPhotonique : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltAimantSupraHelium : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltChargeNeutronsTritium : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltPateBlocs : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltPlasmaHelium3 : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltCapsuleIridium : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltExotiqueEtoile : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltEclatStellaire : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltCartoucheBore : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltPoudreAmmoniac : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltSoufreClaus : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltPoutreTrempee : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltHydrogeneReformage : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltBlindageComposite : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltBatterieGraphite : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltUniteRadioAimants : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltLimiteurNitrure : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_AltCarburantCatalyse : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_ConditionnerCarburantOxygene : public UPFRecipeBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFRecipe_DeconditionnerCarburantOxygene : public UPFRecipeBase { GENERATED_BODY() };

// ----------------------------------------------------------- Machine de tri
UCLASS()
class PROJETFUSION_API UPFRecipe_TriAir : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TriEauLourde : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TriHelium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TriUF6 : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ------------------------------------------ Raffinerie (ancien convertisseur)
UCLASS()
class PROJETFUSION_API UPFRecipe_LiquefactionAzote : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_VaporisationAzote : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_UF6 : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ------------------------------------------------ Laveur, électrolyseur, froid
UCLASS()
class PROJETFUSION_API UPFRecipe_Laveur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Electrolyse : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Glace : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_GlaceCarbonique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TourRefroidissement : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TurbineVapeur : public UPFRecipeBase
{
	GENERATED_BODY()
};

// --------------------------------------------- Refroidisseur à fluide (froid)
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_Eau : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_Glace : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_GlaceCarbonique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_EauLourde : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_Azote : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_Ammoniac : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------------------------------- Fusion
UCLASS()
class PROJETFUSION_API UPFRecipe_Tritium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AimantPermanent : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AimantSupra : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_PastilleFusion : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ------------------------------------------------- Sous-produits et alternatives
UCLASS()
class PROJETFUSION_API UPFRecipe_FerRecupere : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_FerMagnetique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BetonLaitier : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TerresRaresSecours : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltBatterieLithium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAcierOxygene : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltPoutreArgon : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltBarreControleBore : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltPlastiqueMethane : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltBarreUranium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltBarreThorium : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------- Chimie des minerais rares (2026-12-10)
UCLASS()
class PROJETFUSION_API UPFRecipe_SaumureLithium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CarbonateLithium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_LingotLithium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_SolutionTerresRares : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_OxydeTerresRares : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_LingotNeodyme : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BetonCalcine : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_EauChaude : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltEauChaudeCompacte : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltSaumureEauChaude : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAlumineEauChaude : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------- Gaz : nouvelles recettes à l'oxygène, au méthane, au gypse (2026-12-10)
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCaoutchoucMethane : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCarburantSynthese : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CarburantOxygene : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAluminiumOxycoupe : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltTuyauOxycoupe : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltBetonGypse : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltLingotLithiumMethane : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerEauLourde : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerEauLourde : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------- Nucléaire avancé (2026-12-10)
UCLASS()
class PROJETFUSION_API UPFRecipe_VitrificationUranium : public UPFRecipeBase
{
	GENERATED_BODY()
};
/** Remplace la vitrification des déchets de plutonium (2026-12-11). */
UCLASS()
class PROJETFUSION_API UPFRecipe_VitrificationIrradies : public UPFRecipeBase
{
	GENERATED_BODY()
};
// ------------------------------ Équilibrage du 2026-12-11 (validé par tktoma à 00:25)
UCLASS()
class PROJETFUSION_API UPFRecipe_EpurationMethane : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_PlutoniumIrradie : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TigeCuivre : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Graphite : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_NitrureBore : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltDissipateurGraphite : public UPFRecipeBase
{
	GENERATED_BODY()
};
// ------------------------------ Contenu du 2026-12-11 (alternatives, stabilisateur, quartz)
UCLASS()
class PROJETFUSION_API UPFRecipe_MullerKuehne : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_FerBoueRouge : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_LaineRoche : public UPFRecipeBase
{
	GENERATED_BODY()
};
/** 2026-12-12 : laine de roche sans laitier (le laitier n'existe qu'avec le module de foreuse, sur foreuse Mk3 = 8-4). */
UCLASS()
class PROJETFUSION_API UPFRecipe_LaineRocheCalcaire : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltFiltreLaine : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltRefroidissementIsole : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltMoteurAimants : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltOscillateurLithium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltFerOxygene : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltBoitierArgon : public UPFRecipeBase
{
	GENERATED_BODY()
};
// 2026-12-11 soir : palier « Hautes énergies »
UCLASS()
class PROJETFUSION_API UPFRecipe_MatiereExotique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ChargeNeutrons : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CapsuleTrouNoir : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TrouNoir : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_TrouNoirEncapsule : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_EmetteurLaser : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BatteriePhotonique : public UPFRecipeBase
{
	GENERATED_BODY()
};
// Équipements sur batterie (2026-12-24), à l'atelier d'équipement
UCLASS()
class PROJETFUSION_API UPFRecipe_HoverMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_LamesMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Bouclier : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_PistoletLaser : public UPFRecipeBase
{
	GENERATED_BODY()
};
// Nobélisques (2026-12-24)
UCLASS()
class PROJETFUSION_API UPFRecipe_NobeliskTrouNoir : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_NobeliskNeutrons : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltSingulariteTrouNoir : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Refroid_Photonique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltEclatExotique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCristalTempsPlasma : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Plasma : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_Accumulateur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_Accumulateur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Accumulateur();
};
// 2026-12-11 : hydrogène et ammoniac
UCLASS()
class PROJETFUSION_API UPFRecipe_ElectrolyseEau : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_SyntheseAmmoniac : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAcideOstwald : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCarburantHydrocraquage : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltFilEtire : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCableTorsade : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltDissipateurArgon : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltTurbomoteurSupra : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltSupercalculateurRefroidi : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCadreHelium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCableSupra : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltPastilleDD : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAlcladLithium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAlumineBoue : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltPlastiqueCO2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_StabilisateurPlasma : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltQuartzBorosilicate : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CelluleThorium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AcideBorique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CarbureBore : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCelluleBoree : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------- Conditionnement des gaz : ajouté au jalon 8-2 du jeu (bouteilles de gaz)
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerOxygene : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerOxygene : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerArgon : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerArgon : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerMethane : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerMethane : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerHelium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerHelium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerDeuterium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerDeuterium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerTritium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerTritium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ConditionnerAzoteLiquide : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_DeconditionnerAzoteLiquide : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------- Ajoutées à d'autres jalons (8-5 du jeu, Fusion)
UCLASS()
class PROJETFUSION_API UPFRecipe_AltCarburantFusee : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltTritiumPlutonium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AltAimantSupraSAM : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ------------------------------------------------- Recettes de construction
UCLASS()
class PROJETFUSION_API UPFBuild_Radiateur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_ReservoirFroid : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_Refroidisseur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_TourRefroidissement : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_TurbineVapeur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_CollecteurGaz : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_Cheminee : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_MachineTri : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_Electrolyseur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_ModuleForeuse : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_ChambreIrradiation : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_CentraleFusion : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ------------------------------------------ Réseau thermique (recettes de construction)
UCLASS()
class PROJETFUSION_API UPFBuild_CableThermiqueMk1 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_CableThermiqueMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_CableThermiqueMk3 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_TuyauMk3 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_TuyauMk3SansIndicateur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_SupportCable : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_SupportCableMural : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_SupportCablePlafond : public UPFRecipeBase
{
	GENERATED_BODY()
};
// Jonction thermique (garde le nom de classe « Fusionneur » pour ne pas casser le Blueprint)
UCLASS()
class PROJETFUSION_API UPFBuild_FusionneurThermique : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------------------- Descripteurs de bâtiments
UCLASS()
class PROJETFUSION_API UPFDescB_ReservoirFroid : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ReservoirFroid();
};
UCLASS()
class PROJETFUSION_API UPFDescB_Radiateur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Radiateur();
};
UCLASS()
class PROJETFUSION_API UPFDescB_Refroidisseur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Refroidisseur();
};
UCLASS()
class PROJETFUSION_API UPFDescB_TourRefroidissement : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_TourRefroidissement();
};
UCLASS()
class PROJETFUSION_API UPFDescB_TurbineVapeur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_TurbineVapeur();
};
UCLASS()
class PROJETFUSION_API UPFDescB_CollecteurGaz : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_CollecteurGaz();
};
UCLASS()
class PROJETFUSION_API UPFDescB_Cheminee : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Cheminee();
};
UCLASS()
class PROJETFUSION_API UPFDescB_MachineTri : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_MachineTri();
};
UCLASS()
class PROJETFUSION_API UPFDescB_Electrolyseur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Electrolyseur();
};
UCLASS()
class PROJETFUSION_API UPFDescB_ModuleForeuse : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ModuleForeuse();
};
UCLASS()
class PROJETFUSION_API UPFDescB_ChambreIrradiation : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ChambreIrradiation();
};
UCLASS()
class PROJETFUSION_API UPFDescB_CentraleFusion : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_CentraleFusion();
};

// -------------------------------------------- Réseau thermique (descripteurs)
UCLASS()
class PROJETFUSION_API UPFDescB_CableThermiqueMk1 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_CableThermiqueMk1();
};
UCLASS()
class PROJETFUSION_API UPFDescB_CableThermiqueMk2 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_CableThermiqueMk2();
};
UCLASS()
class PROJETFUSION_API UPFDescB_CableThermiqueMk3 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_CableThermiqueMk3();
};
/** Tuyau Mk3 (1 200 m³/min). Blueprint : enfant de Build_PipelineMK2 du jeu. */
UCLASS()
class PROJETFUSION_API UPFDescB_TuyauMk3 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_TuyauMk3();
};
/** Tuyau Mk3 sans indicateur de débit (2026-12-11). Blueprint : enfant de Build_PipelineMK2_NoIndicator du jeu. */
UCLASS()
class PROJETFUSION_API UPFDescB_TuyauMk3SansIndicateur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_TuyauMk3SansIndicateur();
};
UCLASS()
class PROJETFUSION_API UPFDescB_SupportCable : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_SupportCable();
};
UCLASS()
class PROJETFUSION_API UPFDescB_SupportCableMural : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_SupportCableMural();
};
UCLASS()
class PROJETFUSION_API UPFDescB_SupportCablePlafond : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_SupportCablePlafond();
};
UCLASS()
class PROJETFUSION_API UPFDescB_FusionneurThermique : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_FusionneurThermique();
};

// ------------------------------------------------------------------ Jalons
/** Palier 3 (2026-12-12, demande de tktoma) : radiateur, tiges de cuivre, câble thermique Mk1 et supports, bien avant la Thermodynamique. */
UCLASS()
class PROJETFUSION_API UPFSchematic_Refroidissement : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Thermodynamique : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Gaz : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_ThermoAvancee : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_HautesEnergies : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Fusion : public UPFSchematicBase
{
	GENERATED_BODY()
};
/** Nouveau (2026-12-10, B2) : palier 7, prérequis du jalon 7-5 du jeu (qui donne aussi 7-4-1). */
UCLASS()
class PROJETFUSION_API UPFSchematic_Chimie : public UPFSchematicBase
{
	GENERATED_BODY()
};
/** Nouveau (2026-12-10, B3) : palier 8, demande « Gaz », prérequis du jalon 8-1 du jeu. */
UCLASS()
class PROJETFUSION_API UPFSchematic_NucleaireAvance : public UPFSchematicBase
{
	GENERATED_BODY()
};

// ------------------------------------------------------------------ Paliers 10 et 11 (2026-12-12)
UCLASS()
class PROJETFUSION_API UPFRecipe_PlasmaQG : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BlocCompresseFer : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BlocCompresseCuivre : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BlocCompresseCalcaire : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BlocCompresseCharbon : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Neutronium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_PlaqueNeutronium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_Monopole : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BobineMonopolaire : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_MatiereEtrange : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_BlindageEtrange : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ProcesseurQuarks : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_StabilisateurChamp : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_AlliageIrNeutronium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CristalStellaire : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_PastilleDHe3 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ArcheCoque : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ArchePropulseur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ArcheMoteur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ArcheCoeur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_MatiereDegeneree : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Magnetisme : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_MateriauxSpatiaux : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Arche : public UPFSchematicBase
{
	GENERATED_BODY()
};

// ------------------------------------------------------------------ Bâtiments des paliers 10 et 11 (2026-12-12)
UCLASS()
class PROJETFUSION_API UPFRecipe_Antimatiere : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_ChargePropulsion : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CapsuleOrbitale : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_SondeExtraction : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_LancementCapsule : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_MissionIridium : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_MissionPoussiere : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_MissionHelium3 : public UPFRecipeBase
{
	GENERATED_BODY()
};
/** Capsules de la catapulte (2026-12-25) : balise, capsules, et recyclage des capsules cassées. */
UCLASS()
class PROJETFUSION_API UPFRecipe_Balise : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CapsuleRessources : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_CapsuleDisque : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_RecycleCapsuleTri : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_RecycleCapsuleElectronique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFRecipe_SondeRemiseEnEtat : public UPFRecipeBase
{
	GENERATED_BODY()
};
/** Disques durs récupérés sur les épaves restées en orbite (2026-12-24, choix de tktoma). */
UCLASS()
class PROJETFUSION_API UPFRecipe_MissionEpaves : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_ExtractionLaser1 : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Antimatiere : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_ExtractionLaser2 : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Catapulte : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFSchematic_Prospection : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_ForeuseLaser : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ForeuseLaser : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ForeuseLaser();
};
UCLASS()
class PROJETFUSION_API UPFBuild_ExtracteurLaser : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ExtracteurLaser : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ExtracteurLaser();
};
UCLASS()
class PROJETFUSION_API UPFBuild_ModuleForeuseMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ModuleForeuseMk2 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ModuleForeuseMk2();
};
UCLASS()
class PROJETFUSION_API UPFBuild_ModuleForeuseMk3 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ModuleForeuseMk3 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ModuleForeuseMk3();
};
UCLASS()
class PROJETFUSION_API UPFBuild_ModuleExtracteurMk1 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ModuleExtracteurMk1 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ModuleExtracteurMk1();
};
UCLASS()
class PROJETFUSION_API UPFBuild_ModuleExtracteurMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ModuleExtracteurMk2 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ModuleExtracteurMk2();
};
UCLASS()
class PROJETFUSION_API UPFBuild_PiegeMagnetique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_PiegeMagnetique : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_PiegeMagnetique();
};
UCLASS()
class PROJETFUSION_API UPFBuild_ConvoyeurMagnetique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_ConvoyeurMagnetique : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ConvoyeurMagnetique();
};
UCLASS()
class PROJETFUSION_API UPFBuild_CatapulteOrbitale : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_CatapulteOrbitale : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_CatapulteOrbitale();
};

// ------------------------------------------------------------------ Train Mk2 (2026-12-23) : palier 8, demande « Chimie » (aimants permanents)
UCLASS()
class PROJETFUSION_API UPFSchematic_TransportRapide : public UPFSchematicBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_LocomotiveMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescV_LocomotiveMk2 : public UPFVehicleDescBase
{
	GENERATED_BODY()
public:
	UPFDescV_LocomotiveMk2();
};
/** Wagon Mk2 (2026-12-24) : 64 emplacements ou 4 cuves de 1 200 m³, deux fois le wagon du jeu. */
UCLASS()
class PROJETFUSION_API UPFBuild_WagonMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescV_WagonMk2 : public UPFVehicleDescBase
{
	GENERATED_BODY()
public:
	UPFDescV_WagonMk2();
};
UCLASS()
class PROJETFUSION_API UPFBuild_GareMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_GareMk2 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_GareMk2();
};
UCLASS()
class PROJETFUSION_API UPFBuild_QuaiFretMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_QuaiFretMk2 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_QuaiFretMk2();
};
UCLASS()
class PROJETFUSION_API UPFBuild_QuaiFluideMk2 : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFDescB_QuaiFluideMk2 : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_QuaiFluideMk2();
};
