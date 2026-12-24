#pragma once

#include "CoreMinimal.h"
#include "Content/PFContentBase.h"
#include "PFAlternates.generated.h"

/**
 * Recettes alternatives du mod dans les disques durs (2026-12-24, décision de tktoma), tirées au sort avec celles du jeu.
 * Un schéma par alternative, comme dans le jeu : c'est lui que le M.A.M. propose. Prérequis et recettes : PFAlternates.cpp.
 */
UCLASS(Abstract)
class PROJETFUSION_API UPFAltSchematicBase : public UPFSchematicBase
{
	GENERATED_BODY()
public:
	/** Recipes : l'alternative (qui donne son nom au schéma), puis la pièce qui va avec. Catégorie et icône d'une alternative du jeu (Model). */
	void PFSetAlternate(const TArray<TSubclassOf<UFGRecipe>>& Recipes, const TArray<TSubclassOf<UFGSchematic>>& Required, const UFGSchematic* Model);
};

// ---- palier 5
UCLASS() class PROJETFUSION_API UPFSchematic_AltCableTorsade : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltFilEtire : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPoutreTrempee : public UPFAltSchematicBase { GENERATED_BODY() };
// ---- palier 6
UCLASS() class PROJETFUSION_API UPFSchematic_AltAcierArc : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBetonGypse : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCaoutchoucMethane : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltFerHydrogene : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltFerOxygene : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltFiltreLaine : public UPFAltSchematicBase { GENERATED_BODY() };
// ---- palier 7
UCLASS() class PROJETFUSION_API UPFSchematic_AltAcierOxygene : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltAlcladLithium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltAlumineEauChaude : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltAluminiumElectrolyse : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltAluminiumOxycoupe : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBatterieGraphite : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBatterieLithium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBoitierArgon : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCableSupra : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCadreComposite : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCarburantCatalyse : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCarburantHydrocraquage : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCarburantSynthese : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCarbureBoreArc : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltDissipateurArgon : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltDissipateurGraphite : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltEauChaudeCompacte : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltHydrogeneReformage : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltLingotLithiumMethane : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltMoteurAimants : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltOscillateurLithium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPlastiqueCO2 : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPlastiqueMethane : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPoutreArgon : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltQuartzBorosilicate : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltRotorNeodyme : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltSaumureEauChaude : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltSoufreClaus : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltStatorAimants : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltTuyauOxycoupe : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltUniteRadioAimants : public UPFAltSchematicBase { GENERATED_BODY() };
// ---- palier 8
UCLASS() class PROJETFUSION_API UPFSchematic_AltAcideOstwald : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltAlumineBoue : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBarreControleBore : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBarreThorium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltBarreUranium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCadreHelium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCarburantFusee : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCelluleBoree : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCellulePlutoniumThorium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltDissipateurNitrure : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltLimiteurNitrure : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltRefroidissementCarbo : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltRefroidissementIsole : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltSupercalculateurRefroidi : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltTurbomoteurNeodyme : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltVerreBorosilicate : public UPFAltSchematicBase { GENERATED_BODY() };
// ---- palier 9
UCLASS() class PROJETFUSION_API UPFSchematic_AltAimantSupraHelium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltAimantSupraSAM : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltChargeNeutronsTritium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltCristalTempsPlasma : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltDiamantGraphite : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltEclatExotique : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltOscillateurThorium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPastilleDD : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltProcesseurPhotonique : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltSingulariteTrouNoir : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltTritiumPlutonium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltTurbomoteurSupra : public UPFAltSchematicBase { GENERATED_BODY() };
// ---- palier 10
UCLASS() class PROJETFUSION_API UPFSchematic_AltBlindageComposite : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPateBlocs : public UPFAltSchematicBase { GENERATED_BODY() };
// ---- palier 11
UCLASS() class PROJETFUSION_API UPFSchematic_AltCapsuleIridium : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltEclatStellaire : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltExotiqueEtoile : public UPFAltSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFSchematic_AltPlasmaHelium3 : public UPFAltSchematicBase { GENERATED_BODY() };

namespace PFAlternates
{
	/** Depuis FPFContent::Apply, après les recettes et les jalons. */
	void Apply();
	/** Tous les schémas, pour l'enregistrement par SML. */
	TArray<TSubclassOf<UFGSchematic>> AllSchematics();
}
