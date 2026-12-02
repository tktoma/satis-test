#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFHeatLibrary.generated.h"

class AFGBuildableFactory;

/** Fonctions utilisables dans tes widgets (jauge de température, alerte de surchauffe). */
UCLASS()
class PROJETFUSION_API UPFHeatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** État thermique complet d'une machine. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static FPFMachineHeat GetMachineHeat(AFGBuildableFactory* Machine);

	/** Température en °C (25 si la machine n'est pas suivie). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static float GetMachineTemperature(AFGBuildableFactory* Machine);

	/** Température ramenée entre 0 (ambiante) et 1 (arrêt de sécurité) : pratique pour une barre de progression. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static float GetMachineHeatRatio(AFGBuildableFactory* Machine);

	/** Couleur de la jauge, du bleu (froid) au rouge (arrêt). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static FLinearColor GetMachineHeatColor(AFGBuildableFactory* Machine);

	/** Vrai si la machine est ralentie ou arrêtée par la chaleur. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static bool IsMachineOverheating(AFGBuildableFactory* Machine);
};
