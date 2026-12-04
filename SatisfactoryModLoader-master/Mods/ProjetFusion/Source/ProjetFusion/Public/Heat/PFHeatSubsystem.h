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

/** Un réseau thermique : machines et refroidisseurs reliés par des câbles et raccords. */
struct FPFThermalNetwork
{
	TArray<TWeakObjectPtr<AFGBuildableFactory>> Machines;
	TArray<TWeakObjectPtr<AFGBuildableFactory>> Coolers;
	/** Chaleur produite par les machines (°C cumulés). */
	float Demand = 0.f;
	/** Refroidissement disponible (°C cumulés). */
	float Supply = 0.f;
	/** Chaleur réellement évacuée = min(Demand, Supply). */
	float Flow = 0.f;
	int32 CableCount = 0;
};

/**
 * Sous-système principal du mod, sur le thread de jeu :
 *  - simule la chaleur des machines overclockables (serveur et clients, pour l'interface) ;
 *  - calcule les réseaux thermiques (câbles, raccords, refroidisseurs) ;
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

	/** Réseau thermique d'un bâtiment (machine, refroidisseur, câble, raccord), ou nullptr. Thread de jeu. */
	const FPFThermalNetwork* GetNetworkOf(const AActor* Actor) const;

	/** Vrai pour un radiateur ou un refroidisseur à fluide. */
	static bool IsCoolerDevice(const AFGBuildableFactory* Factory);
	/** Refroidissement fourni par un appareil (°C), 0 sinon. */
	static float GetCoolerCapacity(const AFGBuildableFactory* Factory);

protected:
	void UpdateHeat(float Dt, const TArray<AFGBuildableFactory*>& AllFactories);
	/** Ajoute un port thermique aux machines qui chauffent et aux refroidisseurs qui n'en ont pas. */
	void EnsureThermalPorts(const TArray<AFGBuildableFactory*>& AllFactories);
	void EnsurePortVisual(AFGBuildableFactory* Factory, class UPFThermalConnection* Port);
	/** Ports automatiques déjà vérifiés (créés ou remis en état depuis le chargement). */
	TSet<TWeakObjectPtr<class UPFThermalConnection>> CheckedPorts;
	/**
	 * Calcule les réseaux thermiques : refroidissement reçu par chaque machine, débit et charge des câbles.
	 * @param HeatProduced chaleur produite par chaque machine (°C)
	 */
	void SolveThermalNetworks(float Dt, const TArray<AFGBuildableFactory*>& AllFactories,
		const TMap<AFGBuildableFactory*, float>& HeatProduced, TMap<AFGBuildableFactory*, float>& OutCooling);
	void UpdateWorldServices(const TArray<AFGBuildableFactory*>& AllFactories);
	void TryInitSchematics();
	void ApplyShardSlots();
	/** Agrandit les emplacements d'overclock des machines (serveur, une fois par seconde). */
	void UpdateShardSlots(const TArray<AFGBuildableFactory*>& AllFactories);
	/**
	 * Machines dont la recette demande un objet solide du mod : fixe la taille des cases d'entrée.
	 * Sinon l'inventaire d'entrée ne trouve aucune taille (« Can't find a slot size … InputInventory »)
	 * et refuse l'objet qui arrive par tapis (glace bloquée devant le refroidisseur).
	 */
	void UpdateModInputSlots(const TArray<AFGBuildableFactory*>& AllFactories);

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

	/** Réseaux thermiques de la dernière mise à jour. */
	TArray<FPFThermalNetwork> Networks;
	TMap<TWeakObjectPtr<const AActor>, int32> NetworkIndex;

	/** Modules de foreuse, mis à jour à chaque image (transferts d'inventaire sur le thread de jeu). */
	TArray<TWeakObjectPtr<APFDrillModule>> DrillModules;
};
