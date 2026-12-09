#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "PFFusionReactor.generated.h"

/**
 * Centrale à fusion : générateur qui brûle des pastilles D-T et consomme de l'hélium
 * (refroidissement des aimants). Avant de produire, le plasma doit être allumé :
 * 60 s pendant lesquelles la centrale CONSOMME 1 500 MW sur le réseau.
 * Si le combustible ou l'hélium manque, le plasma s'éteint sans danger : il faudra le rallumer.
 * Option C (2026-12-09) : les aimants supraconducteurs chauffent et doivent être refroidis par le réseau thermique,
 * et s'usent (1 aimant toutes les 10 min, pris sur les tapis). Surchauffe = quench : plasma éteint, un aimant détruit.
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

	// ---- Aimants supraconducteurs et cryogénie (option C)
	/** Aimants en réserve (celui en service compris). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	int32 GetMagnetCount() const { return MagnetCount; }
	/** Vie restante de l'aimant en service (0 à 1). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetMagnetLife() const { return MagnetCount > 0 ? FMath::Clamp(1.f - MagnetWear, 0.f, 1.f) : 0.f; }
	/** Température des aimants (°C). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetMagnetTemperature() const;
	/** Refroidissement libre sur le réseau thermique de la centrale (°C). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetFreeCooling() const;
	/** Refroidissement nécessaire pour lancer l'allumage (°C). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetRequiredCooling() const;
	/** Vrai pendant l'allumage et tant que le plasma est allumé : les aimants chauffent. */
	bool AreMagnetsEnergized() const { return bPlasmaLit || IgnitionTime > 0.f; }

protected:
	virtual bool CanStartPowerProduction_Implementation() const override;
	virtual void Factory_StopPowerProduction_Implementation() override;

	UPROPERTY(SaveGame, Replicated) bool bPlasmaLit = false;
	UPROPERTY(SaveGame, Replicated) float IgnitionTime = 0.f;
	UPROPERTY(SaveGame, Replicated) int32 MagnetCount = 0;
	/** Usure de l'aimant en service (0 à 1). */
	UPROPERTY(SaveGame, Replicated) float MagnetWear = 0.f;

	/** Extinction du plasma (surchauffe ou plus d'aimant). */
	void Quench(const TCHAR* Reason, int32 MagnetsLost);
	/** Vrai si les aimants sont en arrêt de sécurité thermique. */
	bool IsOverheated() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
