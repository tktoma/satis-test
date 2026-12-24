#pragma once

#include "CoreMinimal.h"
#include "FGConstructDisqualifier.h"
#include "PFSupportPlacement.generated.h"

/** Refus : le support de plafond ne va qu'au plafond. */
UCLASS()
class PROJETFUSION_API UPFCDCeilingOnly : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDCeilingOnly() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDCeilingOnly", "À fixer au plafond : pour un mur, prenez le support mural"); }
};

/** Refus : le support mural ne va qu'au mur. */
UCLASS()
class PROJETFUSION_API UPFCDWallOnly : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDWallOnly() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDWallOnly", "À fixer au mur : pour un plafond, prenez le support de plafond"); }
};

/**
 * Supports de câble mural et de plafond (2026-12-25, tktoma : « le support de plafond se met au mur aussi »). Les deux Blueprints utilisent
 * l'hologramme mural du jeu, qui accepte les deux surfaces : chacun ne garde que la sienne.
 */
namespace PFSupportPlacement
{
	void InstallHooks();
}
