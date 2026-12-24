#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "PFBuildables.generated.h"

class UStaticMeshComponent;

/** Fixe la consommation électrique d'une machine (le champ du jeu est privé). */
PROJETFUSION_API void PFSetFactoryPowerConsumption(AFGBuildableFactory* Factory, float MW);
/**
 * Bâtiment du mod posé (serveur, toutes les secondes) : réapplique la consommation de PFBalance, relie les
 * connexions électriques sans info électrique, et écrit l'état électrique dans le log si bLog (trace [Courant]).
 */
PROJETFUSION_API void PFCheckBuildingPower(AFGBuildableFactory* Factory, bool bLog);

/** Câbles électriques de machine à machine (jeu 1.2, recherche du M.A.M. « Upgraded Power Connectors », arbre du caterium) : marque les
 *  prises d'une machine du mod comme celles du jeu. Le jeu y accepte alors 2 câbles dès que la recherche est faite, 1 avant (2026-12-23). */
void PFAllowDaisyChaining(AFGBuildableFactory* Factory);
/** Consommation = valeur d'origine de la classe + ExtraMW (modules de foreuse), demande au réseau recalculée. Serveur. */
PROJETFUSION_API void PFSetFactoryExtraPower(AFGBuildableFactory* Factory, float ExtraMW);
/** Thermostat (2026-12-24) : part (0 à 1) du froid d'un radiateur ou d'un refroidisseur que son réseau demande. Son électricité et son fluide la suivent. Serveur. */
void PFSetThermostat(AFGBuildableFactory* Cooler, float Share);
/** Part demandée à cet appareil (1 pour tout autre bâtiment). */
float PFGetThermostat(const AFGBuildableFactory* Cooler);
/** Consommation totale imposée à 100 % (foreuse et extracteur laser), demande au réseau recalculée. Serveur, sans trace. */
PROJETFUSION_API void PFSetFactoryTotalPower(AFGBuildableFactory* Factory, float MW);

/**
 * Radiateur : refroidit les machines dans un rayon de 8 m contre de l'électricité.
 * Le curseur de vitesse règle sa puissance (pas besoin de Power Shard en dessous de 100 %).
 * Parent du Blueprint Build_Radiateur.
 */
UCLASS()
class PROJETFUSION_API APFRadiator : public AFGBuildableFactory
{
	GENERATED_BODY()
public:
	APFRadiator();
	/** °C retirés, partagés entre les machines de son réseau thermique. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	float GetCoolingCapacity() const;
	/** Vitesse actuelle du ventilateur, en degrés par seconde (affichage). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	float GetFanSpeed() const { return FanSpeed; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Thermostat : voir PFSetThermostat. */
	UPROPERTY(Replicated) float ThermostatShare = 1.f;
protected:
	virtual void BeginPlay() override;
	virtual bool CanProduce_Implementation() const override;
	/** Composant Static Mesh du Blueprint dont le nom (ou le mesh) contient « Ventilateur » : tourne autour de Z
	 *  selon le curseur (0 à 250 %) quand le radiateur est alimenté. Visuel seulement (pas sur un serveur dédié). */
	TWeakObjectPtr<UStaticMeshComponent> Fan;
	float FanSpeed = 0.f;
	float BudgetTimer = 0.f;
};

/**
 * Réservoir de froid (2026-12-11) : sur un réseau thermique, il stocke le refroidissement en trop
 * (refroidisseurs plus forts que la chaleur des machines) et le rend quand les machines en demandent plus
 * que les refroidisseurs n'en donnent (pics, démarrage). Sans électricité. Parent du Blueprint Build_ReservoirFroid.
 */
UCLASS()
class PROJETFUSION_API APFColdReservoir : public AFGBuildableFactory
{
	GENERATED_BODY()
public:
	APFColdReservoir();
	virtual void Tick(float DeltaSeconds) override;
	/** Froid stocké, en °C·s. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	float GetStoredCold() const { return StoredCold; }
	/** Remplissage de 0 à 1. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	float GetFillRatio() const;
	/** Dernier échange avec le réseau, en °C : positif = en charge, négatif = rend du froid. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	float GetLastExchange() const { return LastExchange; }
	/** Historique des échanges (°C, moyenne sur ExchangeSampleSeconds), du plus ancien au plus récent.
	 *  Tenu en continu par le réservoir, pour que le graphique de sa fenêtre ne reparte pas de zéro. Non sauvegardé. */
	const TArray<float>& GetExchangeHistory() const { return ExchangeHistory; }
	static constexpr int32 ExchangeHistoryLength = 24;
	static constexpr float ExchangeSampleSeconds = 5.f;

	/** Ce que le réservoir peut rendre (°C) pendant Dt secondes. */
	float GetAvailableRelease(float Dt) const;
	/** Ce que le réservoir peut encore absorber (°C) pendant Dt secondes. */
	float GetAvailableCharge(float Dt) const;
	/** Échange du pas de calcul : Exchange en °C (+ charge, - décharge). Le stock ne change que sur le serveur. */
	void ApplyExchange(float Exchange, float Dt, bool bAuthority);
	/** Test (/pf_remplir) : remplissage imposé, de 0 à 1. */
	void DebugSetFill(float Ratio);
protected:
	virtual bool CanProduce_Implementation() const override { return true; }
	virtual void BeginPlay() override;
	UPROPERTY(SaveGame)
	float StoredCold = 0.f;
	float LastExchange = 0.f;
	TArray<float> ExchangeHistory;
	float HistorySum = 0.f;
	float HistoryTime = 0.f;
	/** Composant Static Mesh du Blueprint dont le nom (ou le mesh) contient « Jauge » : étiré en hauteur (échelle Z)
	 *  selon le froid stocké, de 1 % à 100 %. Visuel seulement (pas sur un serveur dédié). */
	TWeakObjectPtr<UStaticMeshComponent> Gauge;
	float GaugeFill = -1.f;
	float BudgetTimer = 0.f;
};

/**
 * Refroidisseur à fluide : une machine à recettes (fluide froid -> fluide chaud).
 * Tant qu'une recette de refroidissement tourne, il refroidit les machines de son réseau thermique.
 * Parent du Blueprint Build_Refroidisseur.
 */
UCLASS()
class PROJETFUSION_API APFFluidCooler : public AFGBuildableManufacturer
{
	GENERATED_BODY()
public:
	APFFluidCooler();
	/** °C disponibles, partagés entre les machines de son réseau thermique (0 si aucune recette de refroidissement ne tourne). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Refroidissement")
	float GetCoolingCapacity() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Thermostat : voir PFSetThermostat. */
	UPROPERTY(Replicated) float ThermostatShare = 1.f;
protected:
	/** Le fluide passe au rythme du thermostat : à l'arrêt quand rien n'est chaud. */
	virtual void Factory_TickProducing(float dt) override;
	virtual void BeginPlay() override;
};

/**
 * Tour de refroidissement : machine à recettes (eau chaude -> eau) qui ne chauffe pas.
 * Parent du Blueprint Build_TourRefroidissement.
 */
UCLASS()
class PROJETFUSION_API APFCoolingTower : public AFGBuildableManufacturer
{
	GENERATED_BODY()
};

/**
 * Turbine à vapeur : machine à recettes (eau chaude -> eau) qui PRODUIT de l'électricité en marche.
 * Parent du Blueprint Build_TurbineVapeur (il lui faut une connexion électrique).
 */
UCLASS()
class PROJETFUSION_API APFSteamTurbine : public AFGBuildableManufacturer
{
	GENERATED_BODY()
public:
	APFSteamTurbine();
	virtual void Factory_Tick(float dt) override;
};

/**
 * Collecteur de gaz : machine à recettes sans ingrédient.
 * Les recettes « gaz toxique » et « gaz riche en hélium » ne tournent que près du site correspondant.
 * Parent du Blueprint Build_CollecteurGaz.
 */
UCLASS()
class PROJETFUSION_API APFGasCollector : public AFGBuildableManufacturer
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	bool IsNearToxicSite() const { return bNearToxicSite; }
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	bool IsNearHeliumSite() const { return bNearHeliumSite; }

	/** Appelé par le sous-système sur le thread de jeu (toutes les 5 s). */
	void SetSites(bool bToxic, bool bHelium) { bNearToxicSite = bToxic; bNearHeliumSite = bHelium; }

	/** Ressource captée selon l'endroit : hélium près d'une source d'hélium, gaz toxique près d'un pilier de gaz, sinon air ambiant. */
	TSubclassOf<UFGRecipe> GetSiteRecipe() const;
	/** Serveur : impose la recette de l'endroit (le joueur ne choisit pas). Appelé après SetSites. */
	void UpdateAutoRecipe();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	/** Connexions de tuyau laissées en « Any » dans le Blueprint -> « Producer » (le collecteur n'a que des sorties). */
	virtual void PostInitializeComponents() override;
	virtual bool CanProduce_Implementation() const override;
	/** Recettes sans ingrédient (captage de gaz) : rien à répartir sur les entrées. */
	virtual bool AssignInputAccessIndices(TSubclassOf<UFGRecipe> Recipe) override;
	virtual bool AssignOutputAccessIndices(TSubclassOf<UFGRecipe> Recipe) override;

	UPROPERTY(Replicated) bool bNearToxicSite = false;
	UPROPERTY(Replicated) bool bNearHeliumSite = false;

private:
	/** Dernière recette refusée par le jeu (pour ne l'écrire qu'une fois dans le log). */
	TSubclassOf<UFGRecipe> LastRefusedRecipe;
};

/**
 * Chambre d'irradiation : produit le tritium. La source de neutrons est un ingrédient (déchets nucléaires), pas une centrale voisine.
 * Parent du Blueprint Build_ChambreIrradiation.
 */
UCLASS()
class PROJETFUSION_API APFIrradiationChamber : public AFGBuildableManufacturer
{
	GENERATED_BODY()
};

/**
 * Cheminée de dégazage : relâche dans la nature tout gaz reçu par ses ports de tuyau.
 * Refuse les liquides (ils restent dans le tuyau). Parent du Blueprint Build_Cheminee.
 */
UCLASS()
class PROJETFUSION_API APFGasVent : public AFGBuildableFactory
{
	GENERATED_BODY()
public:
	APFGasVent();
	virtual void BeginPlay() override;
	virtual void Factory_Tick(float dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- Interface (touche E) : BPW_Cheminee, Cast de mInteractObject vers PFGasVent
	/** Gaz relâché, en m³/min (moyenne sur 2 s). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Cheminée")
	float GetVentedPerMinute() const { return VentedPerMinute; }
	/** Débit maximal de la cheminée, en m³/min. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Cheminée")
	float GetMaxVentPerMinute() const;
	/** Noms des gaz relâchés (« Aucun » si rien ne passe). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Cheminée")
	FText GetVentedGasNames() const;
	/** Vrai si la cheminée est alimentée en électricité (sans courant, elle ne relâche rien). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Cheminée")
	bool IsVentPowered() const { return bVentPowered; }
	/** Débit relâché (m³/min, moyenne sur FlowSampleSeconds), du plus ancien au plus récent : FlowHistoryLength relevés.
	 *  Tenu en continu par la cheminée (répliqué), pour que le graphique de sa fenêtre ne reparte pas de zéro. Non sauvegardé. */
	const TArray<float>& GetFlowHistory() const { return FlowHistory; }
	static constexpr int32 FlowHistoryLength = 24;
	static constexpr float FlowSampleSeconds = 5.f;
	/** Ports de tuyau de la cheminée (pour sa fenêtre). */
	const TArray<TObjectPtr<class UFGPipeConnectionComponent>>& GetPipeInputs() const { return PipeInputs; }

protected:
	virtual bool CanProduce_Implementation() const override { return true; }

	UPROPERTY() TArray<TObjectPtr<class UFGPipeConnectionComponent>> PipeInputs;

	UPROPERTY(Replicated) float VentedPerMinute = 0.f;
	UPROPERTY(Replicated) TArray<TSubclassOf<class UFGItemDescriptor>> VentedGases;
	UPROPERTY(Replicated) bool bVentPowered = false;
	/** Taille fixe (FlowHistoryLength) : décalée sur place, jamais réallouée (Factory_Tick tourne hors du thread de jeu). */
	UPROPERTY(Replicated) TArray<float> FlowHistory;

private:
	int64 PulledSinceSample = 0;
	float TimeSinceSample = 0.f;
	/** Cumul serveur entre deux mises à jour de l'affichage. */
	int64 PulledSinceUpdate = 0;
	float TimeSinceUpdate = 0.f;
	TArray<TSubclassOf<class UFGItemDescriptor>> GasesSinceUpdate;
};
