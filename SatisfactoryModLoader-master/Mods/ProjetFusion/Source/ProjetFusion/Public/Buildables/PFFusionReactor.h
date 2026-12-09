#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "PFFusionReactor.generated.h"

/**
 * Centrale à fusion : générateur qui brûle des pastilles D-T et consomme de l'hélium
 * (refroidissement des aimants). Avant de produire, le plasma doit être allumé :
 * 60 s pendant lesquelles la centrale CONSOMME 1 500 MW sur le réseau.
 * Si le combustible ou l'hélium manque, le plasma s'éteint sans danger : il faudra le rallumer.
 * Parent du Blueprint Build_CentraleFusion.
 */
UCLASS()
class PROJETFUSION_API APFFusionReactor : public AFGBuildableGeneratorFuel
{
	GENERATED_BODY()
public:
	APFFusionReactor();
	virtual void BeginPlay() override;
	virtual void Factory_Tick(float dt) override;

	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	bool IsPlasmaLit() const { return bPlasmaLit; }

	/** Progression de l'allumage, de 0 à 1. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetIgnitionProgress() const;

	// ---- Interface (touche E) : BPW_CentraleFusion, Cast de mInteractObject vers PFFusionReactor
	/** Hélium réellement présent dans la centrale (m³). L'écran du jeu affiche 0 pour l'hélium du mod. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetHeliumInBuilding() const;
	/** Capacité de la case d'hélium (m³). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetHeliumCapacity() const;
	/** Pastilles en réserve dans la centrale. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	int32 GetPelletCount() const;
	/** Puissance produite en ce moment (MW). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetCurrentPowerMW() const;
	/** Puissance maximale (MW). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetMaxPowerMW() const { return GetPowerProductionCapacity(); }

protected:
	virtual bool CanStartPowerProduction_Implementation() const override;
	virtual void Factory_StopPowerProduction_Implementation() override;

	UPROPERTY(SaveGame, Replicated) bool bPlasmaLit = false;
	UPROPERTY(SaveGame, Replicated) float IgnitionTime = 0.f;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
