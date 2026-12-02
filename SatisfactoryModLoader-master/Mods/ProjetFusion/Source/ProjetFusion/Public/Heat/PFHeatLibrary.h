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

	// ------------------------------------------------ Appareils de refroidissement

	/** Vrai si c'est un radiateur ou un refroidisseur à fluide. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	static bool IsCoolingDevice(AFGBuildableFactory* Device);

	/** Refroidissement total fourni (°C), partagé entre les machines dans le rayon. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	static float GetCoolingCapacity(AFGBuildableFactory* Device);

	/** Rayon d'action en mètres (8 pour un radiateur, 12 pour un refroidisseur). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	static float GetCoolingRadiusMeters(AFGBuildableFactory* Device);

	/** Machines qui chauffent dans le rayon de l'appareil. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Refroidissement")
	static TArray<AFGBuildableFactory*> GetCooledMachines(AFGBuildableFactory* Device);

	/** Refroidissement reçu par chaque machine du rayon (°C) : capacité / nombre de machines. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Refroidissement")
	static float GetCoolingPerMachine(AFGBuildableFactory* Device);

	/** Nom lisible d'une machine (celui du menu de construction). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	static FText GetMachineDisplayName(AFGBuildableFactory* Machine);

	/** Vrai si la machine est ralentie ou arrêtée par la chaleur. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static bool IsMachineOverheating(AFGBuildableFactory* Machine);
};
