#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "Subsystem/ModSubsystem.h"
#include "FGSaveInterface.h"
#include "PFHeatSubsystem.generated.h"

class AFGBuildableFactory;
class APFDrillModule;

/** Niveau de difficulté du système de chaleur. */
UENUM(BlueprintType)
enum class EPFHeatDifficulty : uint8
{
	Off        UMETA(DisplayName = "Désactivé"),
	Easy       UMETA(DisplayName = "Facile"),
	Realistic  UMETA(DisplayName = "Difficile"),
	Extreme    UMETA(DisplayName = "Extrême")
};

/** Température d'une machine dans la sauvegarde (2026-12-24 : tout repartait à 25 °C au chargement). */
USTRUCT()
struct FPFSavedHeat
{
	GENERATED_BODY()
	UPROPERTY(SaveGame) TObjectPtr<AFGBuildableFactory> Machine = nullptr;
	UPROPERTY(SaveGame) float Temperature = 25.f;
	UPROPERTY(SaveGame) bool bShutdown = false;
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
	/** Rendement appliqué à la production (1 = normal, 0 = arrêt de sécurité). La machine garde sa vitesse. */
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") float SpeedMultiplier = 1.f;
	/** Arrêt de sécurité en cours. */
	UPROPERTY(BlueprintReadOnly, Category = "Projet Fusion") bool bShutdown = false;
};

/**
 * État d'une machine envoyé par le serveur aux clients (valeurs compactes, ×10 pour les °C).
 * Les clients n'ont pas de quoi le calculer eux-mêmes : le jeu ne leur réplique l'activité d'une machine
 * que si son interface est ouverte (réplication conditionnelle, doc §N.3).
 */
USTRUCT()
struct FPFReplicatedHeat
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<AFGBuildableFactory> Machine = nullptr;
	UPROPERTY() uint16 Temperature10 = 250;
	UPROPERTY() uint16 Target10 = 250;
	UPROPERTY() uint16 Cooling10 = 0;
	UPROPERTY() uint8 SpeedPercent = 100;
	UPROPERTY() bool bShutdown = false;
	/** Index dans ReplicatedNetworks, -1 si la machine n'est reliée à rien. */
	UPROPERTY() int16 Network = -1;
};

/** Refroidisseur envoyé aux clients : réseau et capacité actuelle. */
USTRUCT()
struct FPFReplicatedCooler
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<AFGBuildableFactory> Cooler = nullptr;
	UPROPERTY() uint16 Capacity10 = 0;
	UPROPERTY() int16 Network = -1;
};

/** Bilan d'un réseau envoyé aux clients. */
USTRUCT()
struct FPFReplicatedNetwork
{
	GENERATED_BODY()
	UPROPERTY() uint32 Demand10 = 0;
	UPROPERTY() uint32 Supply10 = 0;
	UPROPERTY() uint32 Flow10 = 0;
	UPROPERTY() uint16 CableCount = 0;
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
class PROJETFUSION_API APFHeatSubsystem : public AModSubsystem, public IFGSaveInterface
{
	GENERATED_BODY()
public:
	APFHeatSubsystem();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static APFHeatSubsystem* Get(const UObject* WorldContext);

	// IFGSaveInterface : difficulté de la partie et températures
	virtual void PreSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override;
	virtual void PostSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& out_dependentObjects) override {}
	virtual bool ShouldSave_Implementation() const override { return true; }
	virtual bool NeedTransform_Implementation() override { return false; }

	/** Rôles d'une classe de bâtiment pour la chaleur (calculés une fois par classe). */
	enum EKind : uint16
	{
		KindLoad = 1 << 0,        // chauffe et se branche au réseau thermique
		KindHeated = 1 << 1,      // machine à overclock étendu (fabricant, extracteur)
		KindGenerator = 1 << 2,   // centrale du jeu (charbon, carburant, nucléaire)
		KindFusion = 1 << 3,
		KindCooler = 1 << 4,
		KindReservoir = 1 << 5,
		KindDrillModule = 1 << 6,
		KindCollector = 1 << 7,
		KindMod = 1 << 8,         // autre bâtiment du mod (électricité à surveiller)
		KindWell = 1 << 9,        // extracteur de puits : suit aussi son pressuriseur
	};
	static uint16 KindOf(const AFGBuildableFactory* Factory);
	/** °C par unité de charge pour une difficulté. */
	static float GetHeatPerLoad(EPFHeatDifficulty Level);
	/** Part de la chaleur normale (1 = machine) : l'eau des centrales au charbon et nucléaires en emporte déjà. */
	static float GetHeatFactor(const AFGBuildableFactory* Factory);

	/**
	 * Multiplicateur de vitesse d'une machine. Appelé par les hooks depuis les threads de production :
	 * protégé par un verrou en lecture, sans allocation.
	 */
	static float GetSpeedMultiplier(const AFGBuildableFactory* Factory);

	/** État thermique d'une machine (valeurs par défaut si non suivie). Thread de jeu uniquement. */
	FPFMachineHeat GetHeat(const AFGBuildableFactory* Factory) const;

	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Chaleur")
	EPFHeatDifficulty GetDifficulty() const { return Difficulty; }

	/** Change la difficulté de la partie (serveur uniquement, gardée dans la sauvegarde). */
	void SetDifficulty(EPFHeatDifficulty NewDifficulty);

	/** Vrai si la machine est soumise à la chaleur (fabricant ou extracteur overclockable, hors appareils du mod). */
	static bool IsHeatedMachine(const AFGBuildableFactory* Factory);

	/** Vrai si le bâtiment chauffe et se branche au réseau thermique : machines ci-dessus + centrale à fusion
	 *  (qui, elle, n'a ni shards supplémentaires ni panneau d'overclock). */
	static bool IsThermalLoad(const AFGBuildableFactory* Factory);

	/** Chaleur des aimants de la centrale à fusion selon la difficulté (0 si chaleur désactivée). */
	float GetFusionHeat() const;

	/** Refroidissement libre pour un bâtiment : refroidissement de son réseau moins la chaleur des autres (°C). */
	float GetFreeCooling(const AFGBuildableFactory* Factory, float OwnHeat) const;

	/** Test (/pf_temperature) : impose la température d'une machine ; elle évolue ensuite normalement. Serveur. */
	void DebugSetTemperature(AFGBuildableFactory* Factory, float Temperature);

	/** Nombre de machines suivies, pour la commande de diagnostic. */
	int32 GetTrackedCount() const { return HeatStates.Num(); }

	/** Réseau thermique d'un bâtiment (machine, refroidisseur, câble, raccord), ou nullptr. Thread de jeu. */
	const FPFThermalNetwork* GetNetworkOf(const AActor* Actor) const;

	/** Vrai pour un radiateur ou un refroidisseur à fluide. */
	static bool IsCoolerDevice(const AFGBuildableFactory* Factory);
	/** Port thermique automatique : emplacement choisi en jeu (/pf_port) pour une classe, mémorisé dans GameUserSettings.ini. */
	static void SetPortSpotOverride(const FString& ClassName, const FVector& Location, float Yaw);
	static bool ClearPortSpotOverride(const FString& ClassName);
	/** Emplacement du port automatique d'une classe de machine (choisi en jeu, sinon table du mod). Faux si aucun. */
	static bool FindPortSpot(const UClass* Class, FVector& OutLocation, FRotator& OutRotation);
	/** Refroidissement fourni par un appareil (°C), 0 sinon. Calcul local (serveur). */
	static float GetCoolerCapacity(const AFGBuildableFactory* Factory);
	/** Refroidissement à afficher : calcul local sur le serveur, valeur envoyée par le serveur sur un client. */
	float GetDisplayedCoolerCapacity(const AFGBuildableFactory* Factory) const;

protected:
	void UpdateHeat(float Dt, const TArray<AFGBuildableFactory*>& AllFactories);
	/** Ajoute un port thermique aux machines qui chauffent et aux refroidisseurs qui n'en ont pas. */
	void EnsureThermalPorts(const TArray<AFGBuildableFactory*>& AllFactories);
	void EnsurePortVisual(AFGBuildableFactory* Factory, class UPFThermalConnection* Port);
	/** Deuxième port par machine, après la recherche « Double raccord thermique » (2026-12-24), et son collecteur. */
	void EnsureSecondPorts(const TArray<AFGBuildableFactory*>& AllFactories);
	void EnsureManifold(AFGBuildableFactory* Factory, class UPFThermalConnection* Second, float Roll);
	/** Ports automatiques déjà vérifiés (créés ou remis en état depuis le chargement). */
	TSet<TWeakObjectPtr<class UPFThermalConnection>> CheckedPorts;
	/**
	 * Calcule les réseaux thermiques : refroidissement reçu par chaque machine, débit et charge des câbles.
	 * @param HeatProduced chaleur produite par chaque machine (°C)
	 */
	void SolveThermalNetworks(float Dt, const TArray<AFGBuildableFactory*>& AllFactories,
		const TMap<AFGBuildableFactory*, float>& HeatProduced, TMap<AFGBuildableFactory*, float>& OutCooling);
	void UpdateWorldServices(const TArray<AFGBuildableFactory*>& AllFactories);
	/** Supports : point d'accroche tourné dans le prolongement du seul câble posé dessus (serveur et clients). */
	void OrientSnapPoints(const TArray<class APFThermalCable*>& Cables);
	/** Serveur : prépare les tableaux répliqués à partir de la dernière simulation. */
	void BuildReplicatedHeat();
	/** Client : reconstruit l'affichage (machines, réseaux) à partir des tableaux reçus. */
	void ApplyReplicatedHeat();
	void TryInitSchematics();
	void ApplyShardSlots();
	/** Recherches du M.A.M. « thermique » achetées : réduction de la chaleur et seuil de charge. */
	void ApplyResearch();
	/**
	 * Scanner de ressources : lithium et terres rares dès le jalon « Chimie des minerais rares » (ou « Gaz », pour les
	 * parties d'avant). Scanner d'objets : zones de gaz toxique et d'hélium dès le jalon « Gaz ».
	 */
	void ApplyScannableResources();
	/**
	 * Partie chargée : donne les recettes ajoutées par le mod aux jalons déjà achetés (nouvelles recettes des jalons
	 * du mod, liquéfaction et conditionnement ajoutés au 8-2 du jeu…). Sans ça, elles n'arriveraient jamais.
	 */
	void ApplyModUnlocks();
	/** Agrandit les emplacements d'overclock des machines (serveur, une fois par seconde). */
	void UpdateShardSlots(const TArray<AFGBuildableFactory*>& AllFactories);

	UFUNCTION()
	void OnSchematicPurchased(TSubclassOf<class UFGSchematic> Schematic);

	UPROPERTY(Replicated)
	EPFHeatDifficulty Difficulty = EPFHeatDifficulty::Realistic;

	/** Difficulté enregistrée dans la partie (-1 : partie d'avant le 2026-12-24, ou neuve). */
	UPROPERTY(SaveGame)
	int32 SavedDifficulty = -1;
	UPROPERTY(SaveGame)
	TArray<FPFSavedHeat> SavedHeat;

	UFUNCTION()
	void OnBuildableListChanged(class AFGBuildable* Buildable);

	UPROPERTY(Replicated) TArray<FPFReplicatedHeat> ReplicatedHeat;
	UPROPERTY(Replicated) TArray<FPFReplicatedCooler> ReplicatedCoolers;
	UPROPERTY(Replicated) TArray<FPFReplicatedNetwork> ReplicatedNetworks;

private:
	static void PublishSpeeds(TMap<const AFGBuildableFactory*, float>&& NewSpeeds);

	/** Table lue par les hooks. Écrite uniquement sur le thread de jeu. */
	static FRWLock SpeedLock;
	static TMap<const AFGBuildableFactory*, float> SpeedMap;

	/**
	 * Bâtiments utiles, gardés en mémoire (2026-12-24, point 25) : le jeu prévient quand un bâtiment est posé ou démonté, et on relit tout
	 * toutes les 10 s par sécurité. Avant, tous les bâtiments de la partie étaient parcourus quatre fois à chaque calcul.
	 */
	void RefreshLists();
	bool bListsDirty = true;
	bool bListsBound = false;
	double LastListRefresh = -1000.0;
	TArray<TWeakObjectPtr<AFGBuildableFactory>> KnownFactories;
	TArray<TWeakObjectPtr<class APFThermalCable>> KnownCables;
	TArray<TWeakObjectPtr<class APFThermalJunction>> KnownJunctions;
	/** Ports thermiques de chaque bâtiment. Une machine neuve est vue tout de suite, les autres à tour de rôle (toutes en 5 s). */
	using FPortList = TArray<TWeakObjectPtr<class UPFThermalConnection>, TInlineAllocator<4>>;
	TMap<TWeakObjectPtr<const AActor>, FPortList> PortCache;
	const FPortList& PortsOf(const AActor* Actor);
	uint32 PortPass = 0;
	uint32 SnapPass = 0;

	float HeatAccumulator = 0.f;
	float SiteAccumulator = 0.f;
	bool bSchematicsReady = false;
	bool bShardUpgrade = false;
	float ResearchHeatReduction = 0.f;
	float ResearchLoadThreshold = 0.f;

	/** Alerte de surchauffe dans le chat (serveur, 2026-12-11) : au plus une toutes les OverheatAlertInterval secondes. */
	void AlertOverheat(const TArray<AFGBuildableFactory*>& NewShutdowns);
	double LastOverheatAlertTime = -1.0e9;
	/** Arrêts d'urgence non annoncés depuis la dernière alerte (regroupés dans la suivante). */
	int32 PendingOverheatCount = 0;

	TMap<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat> HeatStates;

	/** Réseaux thermiques de la dernière mise à jour. */
	TArray<FPFThermalNetwork> Networks;
	TMap<TWeakObjectPtr<const AActor>, int32> NetworkIndex;

	/** Client : capacité des refroidisseurs reçue du serveur. */
	TMap<TWeakObjectPtr<const AFGBuildableFactory>, float> ClientCoolerCapacity;

	/** Modules de foreuse, mis à jour à chaque image (transferts d'inventaire sur le thread de jeu). */
	TArray<TWeakObjectPtr<APFDrillModule>> DrillModules;
};
