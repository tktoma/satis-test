#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Thermal/PFHeatSubsystem.h"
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

	/** Refroidissement total fourni (°C), partagé entre les machines de son réseau thermique. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	static float GetCoolingCapacity(AFGBuildableFactory* Device);

	/** Obsolète (le refroidissement passe par les câbles) : renvoie toujours 0. Gardé pour les anciens Blueprints. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	static float GetCoolingRadiusMeters(AFGBuildableFactory* Device);

	/** Machines qui chauffent reliées à l'appareil par le réseau thermique. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Refroidissement")
	static TArray<AFGBuildableFactory*> GetCooledMachines(AFGBuildableFactory* Device);

	/** Refroidissement moyen reçu par chaque machine du réseau (°C). */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Refroidissement")
	static float GetCoolingPerMachine(AFGBuildableFactory* Device);

	/**
	 * Bilan du réseau thermique d'un bâtiment (machine, refroidisseur, câble ou raccord).
	 * @return faux si le bâtiment n'est relié à aucun réseau.
	 */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Réseau thermique")
	static bool GetThermalNetwork(AActor* Building, float& HeatProduced, float& CoolingAvailable, float& HeatRemoved,
		int32& MachineCount, int32& CoolerCount, int32& CableCount);

	/** Nom lisible d'une machine (celui du menu de construction). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	static FText GetMachineDisplayName(AFGBuildableFactory* Machine);

	/** Vrai si la machine est ralentie ou arrêtée par la chaleur. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	static bool IsMachineOverheating(AFGBuildableFactory* Machine);
};
