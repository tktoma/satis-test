#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "Subsystem/ModSubsystem.h"
#include "PFHeatSubsystem.generated.h"

class AFGBuildableFactory;
class APFDrillModule;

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
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") float Temperature = 25.f;
	/** Température vers laquelle la machine tend (°C). */
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") float TargetTemperature = 25.f;
	/** Refroidissement reçu des radiateurs et refroidisseurs (°C). */
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") float Cooling = 0.f;
	/** Multiplicateur de vitesse appliqué (1 = normal, 0 = arrêt). */
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") float SpeedMultiplier = 1.f;
	/** Arrêt de sécurité en cours. */
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") bool bShutdown = false;
};

/**
 * Sous-système principal du mod, sur le thread de jeu :
 *  - simule la chaleur des machines overclockables (serveur et clients, pour l'interface) ;
 *  - publie les multiplicateurs de vitesse lus par les hooks (depuis les threads de production) ;
 *  - fait les recherches dans le monde dont ont besoin le collecteur, la chambre d'irradiation
 *    et le module de foreuse (ces recherches ne sont PAS sûres pendant la production parallèle) ;
 *  - passe à 2 shards par emplacement d'overclock après « Thermodynamique avancée ».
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

	/**
	 * Multiplicateur de vitesse d'une machine. Appelé par les hooks depuis les threads de production :
	 * protégé par un verrou en lecture, sans allocation.
	 */
	static float GetSpeedMultiplier(const AFGBuildableFactory* Factory);

	/** État thermique d'une machine (valeurs par défaut si non suivie). Thread de jeu uniquement. */
	FPFMachineHeat GetHeat(const AFGBuildableFactory* Factory) const;

	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	EPFHeatDifficulty GetDifficulty() const { return Difficulty; }

	/** Change la difficulté (serveur uniquement) et la mémorise dans la config. */
	void SetDifficulty(EPFHeatDifficulty NewDifficulty);

	/** Vrai si la machine est soumise à la chaleur (fabricant ou extracteur overclockable, hors appareils du mod). */
	static bool IsHeatedMachine(const AFGBuildableFactory* Factory);

	/** Nombre de machines suivies, pour la commande de diagnostic. */
	int32 GetTrackedCount() const { return HeatStates.Num(); }

protected:
	void UpdateHeat(float Dt, const TArray<AFGBuildableFactory*>& AllFactories);
	void UpdateWorldServices(const TArray<AFGBuildableFactory*>& AllFactories);
	void TryInitSchematics();
	void ApplyShardSlots();
	/** Agrandit les emplacements d'overclock des machines (serveur, une fois par seconde). */
	void UpdateShardSlots(const TArray<AFGBuildableFactory*>& AllFactories);

	UFUNCTION()
	void OnSchematicPurchased(TSubclassOf<class UFGSchematic> Schematic);

	UPROPERTY(Replicated)
	EPFHeatDifficulty Difficulty = EPFHeatDifficulty::Realistic;

private:
	static void PublishSpeeds(TMap<const AFGBuildableFactory*, float>&& NewSpeeds);

	/** Table lue par les hooks. Écrite uniquement sur le thread de jeu. */
	static FRWLock SpeedLock;
	static TMap<const AFGBuildableFactory*, float> SpeedMap;

	float HeatAccumulator = 0.f;
	float SiteAccumulator = 0.f;
	bool bSchematicsReady = false;
	bool bShardUpgrade = false;

	TMap<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat> HeatStates;

	/** Modules de foreuse, mis à jour à chaque image (transferts d'inventaire sur le thread de jeu). */
	TArray<TWeakObjectPtr<APFDrillModule>> DrillModules;
};
