#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "PFDrillModule.generated.h"

class AFGBuildableResourceExtractor;
class UFGInventoryComponent;
class UFGFactoryConnectionComponent;
class UFGPipeConnectionComponent;

/**
 * Module de foreuse Mk3.
 * À poser près d'une foreuse Mk3 (15 m max) : il s'y rattache tout seul.
 *  - Sortie tapis : surplus du minerai (quand la foreuse sature) + sous-produit solide, mélangés.
 *  - Port de tuyau : sous-produit gazeux (CO2, méthane, gaz toxique, hélium).
 * Sous-produit = production réelle × 10 % × overclock^0,44 (soit base × 0,1 × overclock^1,44).
 * Parent du Blueprint Build_ModuleForeuse (1 sortie tapis + 1 port de tuyau en sortie).
 *
 * Sûreté : la production du jeu tourne en parallèle sur plusieurs threads. Tout ce qui touche
 * à la foreuse (lecture de son état, transfert depuis son inventaire) se fait dans
 * GameThreadUpdate, appelé par le sous-système sur le thread de jeu. Factory_Tick ne touche
 * qu'aux inventaires et au tuyau du module lui-même.
 */
UCLASS()
class PROJETFUSION_API APFDrillModule : public AFGBuildableFactory
{
	GENERATED_BODY()
public:
	APFDrillModule();
	virtual void BeginPlay() override;
	virtual void Factory_Tick(float dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Thread de jeu uniquement (appelé par APFHeatSubsystem à chaque image, sur le serveur). */
	void GameThreadUpdate(float Dt);

	/** Remplacé sur place par un module d'un autre niveau (23/12) : le nouveau reprend la foreuse et les raccords au même endroit. */
	virtual void Upgrade_Implementation(AActor* newActor) override;
	/** Serveur : la foreuse a été remplacée sur place par celle-ci. */
	void RelinkMiner(AFGBuildableResourceExtractor* Miner);

	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	AFGBuildableResourceExtractor* GetLinkedMiner() const { return LinkedMiner.Get(); }

	/** Sous-produit actuel (nul si aucune foreuse ou ressource sans sous-produit). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	TSubclassOf<class UFGItemDescriptor> GetCurrentByproduct() const { return CurrentByproduct; }

	/** Débit de sous-produit (par minute, m³ pour un gaz). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetByproductPerMinute() const { return ByproductPerMinute; }

	/** Niveau du module : 1, 2 ou 3 (fixé par la classe C++ parente du Blueprint). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	int32 GetModuleTier() const { return ModuleTier; }
	/** Module d'extracteur de pétrole (fluide) plutôt que de foreuse. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	bool IsFluidModule() const { return bFluidModule; }
	/** Sorties ajoutées à l'extracteur laser : tapis de sortie (foreuse) ou tuyaux de sortie (extracteur) du Blueprint. */
	int32 GetExtraOutputs() const;
	/** Électricité ajoutée à l'extracteur rattaché (MW à 100 %). */
	float GetModulePowerMW() const;
	/** Vrai si ce module peut se fixer sur cet extracteur (Mk3 ou laser selon le niveau). */
	bool CanAttachTo(const AActor* Extractor) const;

	// ---- Fenêtre du module (UPFThermalWindow) : valeurs calculées par le serveur et répliquées.
	/** Extraction réelle de la foreuse rattachée (objets/min, m³/min pour un extracteur). */
	float GetMinerPerMinute() const { return MinerPerMinute; }
	/** Surplus de la foreuse passé par le module (objets/min ou m³/min, moyenne sur 2 s). */
	float GetOverflowPerMinute() const { return OverflowPerMinute; }
	/** Remplissage de la réserve de sortie du module (0-1). */
	float GetBufferFill() const { return BufferFill; }
	/** Contenu de la réserve : quantité et capacité (objets, ou m³). */
	float GetBufferAmount() const { return BufferAmount; }
	float GetBufferCapacity() const { return BufferCapacity; }
	bool IsMinerProducing() const { return bMinerProducingRep; }
	/** Surplus (par minute) des 2 dernières minutes, relevé toutes les HistorySampleSeconds, du plus ancien au plus récent. */
	const TArray<float>& GetOverflowHistory() const { return OverflowHistory; }
	static constexpr int32 HistoryLength = 24;
	static constexpr float HistorySampleSeconds = 5.f;
	const TArray<TObjectPtr<UFGFactoryConnectionComponent>>& GetBeltOutputs() const { return BeltOutputs; }
	const TArray<TObjectPtr<UFGPipeConnectionComponent>>& GetPipeOutputs() const { return PipeOutputs; }
	/** Où poser ce module (texte pour la fenêtre quand aucune foreuse n'est rattachée). */
	FText GetLinkHint() const;

	/** Foreuse laser ou extracteur de pétrole laser (Blueprints du mod enfants de Build_MinerMk3 / Build_OilPump). */
	static bool IsLaserDrill(const AActor* Actor);
	static bool IsLaserPump(const AActor* Actor);
	/** Serveur : le jeu verse au plus 600 m³/min par raccord de sortie (réglage mInventoryStackToFluidRate) ; monté au débit d'un tuyau Mk3. */
	static void RaisePipeRate(UFGPipeConnectionComponent* Pipe);

protected:
	int32 ModuleTier = 1;
	bool bFluidModule = false;

	virtual bool CanProduce_Implementation() const override;
	void TryLinkMiner();

	/** Sortie solide : surplus de minerai + sous-produit solide. */
	UPROPERTY(SaveGame, VisibleAnywhere, Category = "Projet Fusion")
	TObjectPtr<UFGInventoryComponent> OutputInventory;

	/** Sortie gaz. */
	UPROPERTY(SaveGame, VisibleAnywhere, Category = "Projet Fusion")
	TObjectPtr<UFGInventoryComponent> GasInventory;

	UPROPERTY() TArray<TObjectPtr<UFGFactoryConnectionComponent>> BeltOutputs;
	UPROPERTY() TArray<TObjectPtr<UFGPipeConnectionComponent>> PipeOutputs;

	UPROPERTY(Replicated) TSubclassOf<class UFGItemDescriptor> CurrentByproduct;
	UPROPERTY(Replicated) float ByproductPerMinute = 0.f;

	/** Répliquée : les autres joueurs voient aussi la foreuse rattachée dans la fenêtre. */
	UPROPERTY(Replicated) TWeakObjectPtr<AFGBuildableResourceExtractor> LinkedMiner;
	/** Copie de l'état de la foreuse, lue depuis le thread de production. */
	bool bMinerProducing = false;

	UPROPERTY(Replicated) bool bMinerProducingRep = false;
	UPROPERTY(Replicated) float MinerPerMinute = 0.f;
	UPROPERTY(Replicated) float OverflowPerMinute = 0.f;
	UPROPERTY(Replicated) float BufferFill = 0.f;
	UPROPERTY(Replicated) float BufferAmount = 0.f;
	UPROPERTY(Replicated) float BufferCapacity = 0.f;
	/** Taille fixe (HistoryLength), décalée sur place. */
	UPROPERTY(Replicated) TArray<float> OverflowHistory;
	/** Statistiques de la fenêtre (thread de jeu, serveur). */
	void UpdateStats(float Dt, float Overflow);
	float OverflowSinceUpdate = 0.f;
	float OverflowSinceSample = 0.f;
	float StatsTimer = 0.f;
	float SampleTimer = 0.f;
	float LinkTimer = 0.f;
	float Accumulated = 0.f;
	/** Sous-produit solide à qui la dernière case de la réserve est gardée (nul : aucune). */
	TSubclassOf<class UFGItemDescriptor> ReservedByproduct;
	void ReserveByproductSlot(TSubclassOf<class UFGItemDescriptor> Item);
};

/** Module de foreuse Mk2 (2026-12-12) : sur une foreuse laser seulement, 2 sorties tapis (+ sous-produits). Parent de Build_ModuleForeuseMk2. */
UCLASS()
class PROJETFUSION_API APFDrillModuleMk2 : public APFDrillModule
{
	GENERATED_BODY()
public:
	APFDrillModuleMk2() { ModuleTier = 2; }
};

/** Module de foreuse Mk3 (2026-12-12) : sur une foreuse laser seulement, 3 sorties tapis (+ sous-produits). Parent de Build_ModuleForeuseMk3. */
UCLASS()
class PROJETFUSION_API APFDrillModuleMk3 : public APFDrillModule
{
	GENERATED_BODY()
public:
	APFDrillModuleMk3() { ModuleTier = 3; }
};

/** Module d'extracteur Mk1 (2026-12-12) : sur un extracteur laser, 1 sortie tuyau, sans sous-produit. Parent de Build_ModuleExtracteurMk1. */
UCLASS()
class PROJETFUSION_API APFExtractorModuleMk1 : public APFDrillModule
{
	GENERATED_BODY()
public:
	APFExtractorModuleMk1() { ModuleTier = 1; bFluidModule = true; }
};

/** Module d'extracteur Mk2 (2026-12-12) : sur un extracteur laser, 2 sorties tuyau. Parent de Build_ModuleExtracteurMk2. */
UCLASS()
class PROJETFUSION_API APFExtractorModuleMk2 : public APFDrillModule
{
	GENERATED_BODY()
public:
	APFExtractorModuleMk2() { ModuleTier = 2; bFluidModule = true; }
};
