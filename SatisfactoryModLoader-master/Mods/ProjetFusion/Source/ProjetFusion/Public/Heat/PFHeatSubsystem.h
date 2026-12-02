#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "PFHeatSubsystem.generated.h"

class AFGBuildableFactory;

/** Niveau de difficulté du système de chaleur. */
UENUM(BlueprintType)
enum class EPFHeatDifficulty : uint8
{
	Off        UMETA(DisplayName = "Désactivé"),
	Easy       UMETA(DisplayName = "Facile"),
	Realistic  UMETA(DisplayName = "Réaliste")
};

/** État thermique d'une machine. */
USTRUCT(BlueprintType)
struct FPFMachineHeat
{
	GENERATED_BODY()

	/** Température actuelle (°C). */
	UPROPERTY(BlueprintReadOnly) float Temperature = 25.f;
	/** Température vers laquelle la machine tend (°C). */
	UPROPERTY(BlueprintReadOnly) float TargetTemperature = 25.f;
	/** Refroidissement reçu des radiateurs et refroidisseurs (°C). */
	UPROPERTY(BlueprintReadOnly) float Cooling = 0.f;
	/** Multiplicateur de vitesse appliqué (1 = normal, 0 = arrêt). */
	UPROPERTY(BlueprintReadOnly) float SpeedMultiplier = 1.f;
	/** Arrêt de sécurité en cours. */
	UPROPERTY(BlueprintReadOnly) bool bShutdown = false;
};

/**
 * Simule la chaleur de toutes les machines overclockables (fabricants et extracteurs).
 * Tourne sur le serveur ET sur les clients (pour l'interface) ; seul le serveur applique la pénalité.
 * Gère aussi le passage à 6 emplacements de Power Shards.
 */
UCLASS()
class PROJETFUSION_API APFHeatSubsystem : public AModSubsystem
{
	GENERATED_BODY()
public:
	APFHeatSubsystem();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static APFHeatSubsystem* Get(const UObject* WorldContext);

	/** Appelé par les hooks à chaque tick de production : rapide, sans allocation. */
	static float GetSpeedMultiplier(const AFGBuildableFactory* Factory);

	/** État thermique d'une machine (valeurs par défaut si non suivie). */
	FPFMachineHeat GetHeat(const AFGBuildableFactory* Factory) const;

	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	EPFHeatDifficulty GetDifficulty() const { return Difficulty; }

	/** Change la difficulté (serveur uniquement) et la mémorise dans la config. */
	void SetDifficulty(EPFHeatDifficulty NewDifficulty);

	/** Nombre de machines suivies, pour la commande de diagnostic. */
	int32 GetTrackedCount() const { return HeatStates.Num(); }

protected:
	void UpdateHeat(float Dt);
	void ApplyShardSlots();

	UFUNCTION()
	void OnSchematicPurchased(TSubclassOf<class UFGSchematic> Schematic);

	UPROPERTY(Replicated)
	EPFHeatDifficulty Difficulty = EPFHeatDifficulty::Realistic;

private:
	static TWeakObjectPtr<APFHeatSubsystem> Instance;

	float Accumulator = 0.f;
	TMap<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat> HeatStates;
	/** Copie rapide pour les hooks (clé = pointeur brut, reconstruite à chaque mise à jour). */
	TMap<const AFGBuildableFactory*, float> SpeedMap;
};
