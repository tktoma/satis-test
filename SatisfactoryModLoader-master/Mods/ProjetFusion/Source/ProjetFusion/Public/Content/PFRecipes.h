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

// ------------------------------------------------------------ Convertisseur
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

// ------------------------------------------------- Recettes de construction
UCLASS()
class PROJETFUSION_API UPFBuild_Radiateur : public UPFRecipeBase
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
class PROJETFUSION_API UPFBuild_Congelateur : public UPFRecipeBase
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
class PROJETFUSION_API UPFBuild_ReservoirPetit : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_ReservoirGros : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_MachineTri : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_Convertisseur : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_Laveur : public UPFRecipeBase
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
UCLASS()
class PROJETFUSION_API UPFBuild_FusionneurThermique : public UPFRecipeBase
{
	GENERATED_BODY()
};
UCLASS()
class PROJETFUSION_API UPFBuild_RepartiteurThermique : public UPFRecipeBase
{
	GENERATED_BODY()
};

// ---------------------------------------------------- Descripteurs de bâtiments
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
class PROJETFUSION_API UPFDescB_Congelateur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Congelateur();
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
class PROJETFUSION_API UPFDescB_ReservoirPetit : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ReservoirPetit();
};
UCLASS()
class PROJETFUSION_API UPFDescB_ReservoirGros : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_ReservoirGros();
};
UCLASS()
class PROJETFUSION_API UPFDescB_MachineTri : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_MachineTri();
};
UCLASS()
class PROJETFUSION_API UPFDescB_Convertisseur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Convertisseur();
};
UCLASS()
class PROJETFUSION_API UPFDescB_Laveur : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_Laveur();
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
UCLASS()
class PROJETFUSION_API UPFDescB_RepartiteurThermique : public UPFBuildingDescBase
{
	GENERATED_BODY()
public:
	UPFDescB_RepartiteurThermique();
};

// ------------------------------------------------------------------ Jalons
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
class PROJETFUSION_API UPFSchematic_Fusion : public UPFSchematicBase
{
	GENERATED_BODY()
};
