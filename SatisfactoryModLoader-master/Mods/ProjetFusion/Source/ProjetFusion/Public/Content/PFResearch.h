#pragma once

#include "CoreMinimal.h"
#include "FGResearchTree.h"
#include "Content/PFContentBase.h"
#include "PFResearch.generated.h"

/**
 * Arbre M.A.M. « Projet Fusion : thermique » (2026-12-11, demande de tktoma).
 * Les arbres du jeu sont des Blueprints : celui-ci est une classe C++ dont les nœuds (classe BPD_ResearchTreeNode
 * du jeu) sont créés au démarrage, sans Blueprint à faire. Traits entre les nœuds : table ChildrenAndRoads (25/12).
 *  - Dissipation I à IV : chaleur produite -5 % par niveau (-20 %).
 *  - Seuil thermique I à IV : la charge ne chauffe qu'au-delà de +5 % par niveau (+20 %) ; surchauffe décalée d'autant.
 */
UCLASS()
class PROJETFUSION_API UPFResearchTree : public UFGResearchTree
{
	GENERATED_BODY()
public:
	/** Remplit l'arbre (nom, icône, nœuds). Une fois, depuis FPFContent::Apply. */
	static void PFBuild();
};

UCLASS() class PROJETFUSION_API UPFResearch_Dissipation1 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Dissipation2 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Dissipation3 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Dissipation4 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Seuil1 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Seuil2 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Seuil3 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Seuil4 : public UPFSchematicBase { GENERATED_BODY() };
/** Double raccord thermique (2026-12-24) : deux câbles thermiques par machine, comme « Upgraded Power Connectors » pour le courant. */
UCLASS() class PROJETFUSION_API UPFResearch_DoubleRaccord : public UPFSchematicBase { GENERATED_BODY() };

/** Arbre M.A.M. « Projet Fusion : matériaux » (2026-12-24) : gaz toxique (détection, captage, lavage), munitions, poudre, verre. Après « Gaz ». */
UCLASS()
class PROJETFUSION_API UPFResearchTree_Materiaux : public UFGResearchTree
{
	GENERATED_BODY()
public:
	static void PFBuild();
};
UCLASS() class PROJETFUSION_API UPFResearch_GazToxique : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Munitions : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Poudre : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_VerreBlinde : public UPFSchematicBase { GENERATED_BODY() };

/** Arbre M.A.M. « Projet Fusion : hautes énergies » (2026-12-24) : équipements sur batterie, après le jalon IV. */
UCLASS()
class PROJETFUSION_API UPFResearchTree_Energies : public UFGResearchTree
{
	GENERATED_BODY()
public:
	static void PFBuild();
};
UCLASS() class PROJETFUSION_API UPFResearch_HoverMk2 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_LamesMk2 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Bouclier : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_PistoletLaser : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_NobeliskTrouNoir : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_NobeliskNeutrons : public UPFSchematicBase { GENERATED_BODY() };

/** Arbre M.A.M. « Projet Fusion : véhicules » (2026-12-25) : quatre vitesses, +25 % de la vitesse max chacune (Vehicles/PFVehicleDrive.h). */
UCLASS()
class PROJETFUSION_API UPFResearchTree_Vehicules : public UFGResearchTree
{
	GENERATED_BODY()
public:
	static void PFBuild();
};
UCLASS() class PROJETFUSION_API UPFResearch_Vitesse1 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Vitesse2 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Vitesse3 : public UPFSchematicBase { GENERATED_BODY() };
UCLASS() class PROJETFUSION_API UPFResearch_Vitesse4 : public UPFSchematicBase { GENERATED_BODY() };

namespace PFResearch
{
	/** Recherches du M.A.M. à enregistrer (module de monde). */
	TArray<TSubclassOf<UFGSchematic>> AllSchematics();
	/** Effets achetés dans une partie : réduction de la chaleur (0 à 0,2) et seuil de charge (0 à 0,2). */
	void GetHeatModifiers(UWorld* World, float& OutReduction, float& OutThreshold);
	/** Recherche « Double raccord thermique » achetée : deux câbles thermiques par machine. */
	bool HasDoubleCable(UWorld* World);
	/** Vitesses de véhicule recherchées, de 0 à 4. */
	int32 GetVehicleGears(UWorld* World);
	/** Recherche « Gaz toxique » achetée : le scanner montre les piliers et le collecteur capte le gaz. */
	bool HasToxicGas(UWorld* World);
}
