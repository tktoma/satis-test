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

	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	AFGBuildableResourceExtractor* GetLinkedMiner() const { return LinkedMiner.Get(); }

	/** Sous-produit actuel (nul si aucune foreuse ou ressource sans sous-produit). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	TSubclassOf<class UFGItemDescriptor> GetCurrentByproduct() const { return CurrentByproduct; }

	/** Débit de sous-produit (par minute, m³ pour un gaz). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	float GetByproductPerMinute() const { return ByproductPerMinute; }

protected:
	virtual bool CanProduce_Implementation() const override;
	void TryLinkMiner();

	/** Sortie solide : surplus de minerai + sous-produit solide. */
	UPROPERTY(SaveGame, VisibleAnywhere, Category = "Projet Fusion")
	TObjectPtr<UFGInventoryComponent> OutputInventory;

	/** Sortie gaz. */
	UPROPERTY(SaveGame, VisibleAnywhere, Category = "Projet Fusion")
	TObjectPtr<UFGInventoryComponent> GasInventory;

	UPROPERTY() TObjectPtr<UFGFactoryConnectionComponent> BeltOutput;
	UPROPERTY() TObjectPtr<UFGPipeConnectionComponent> PipeOutput;

	UPROPERTY(Replicated) TSubclassOf<class UFGItemDescriptor> CurrentByproduct;
	UPROPERTY(Replicated) float ByproductPerMinute = 0.f;

	TWeakObjectPtr<AFGBuildableResourceExtractor> LinkedMiner;
	/** Copie de l'état de la foreuse, lue depuis le thread de production. */
	bool bMinerProducing = false;
	float LinkTimer = 0.f;
	float Accumulated = 0.f;
};
