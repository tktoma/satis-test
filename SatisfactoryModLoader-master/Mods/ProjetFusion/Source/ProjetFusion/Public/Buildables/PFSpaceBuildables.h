#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturerVariablePower.h"
#include "HAL/ThreadSafeCounter.h"
#include "PFSpaceBuildables.generated.h"

class UFGInventoryComponent;
class UFGFactoryConnectionComponent;

/**
 * Piège magnétique (palier 10, 2026-12-12) : stocke l'antimatière.
 *  - Entrée tapis : n'accepte que l'antimatière (convoyeur magnétique conseillé, voir APFSpaceSubsystem).
 *  - Sortie(s) tapis : l'antimatière stockée.
 *  - 500 MW en permanence. Coupure de courant avec de l'antimatière dedans = explosion (tous les joueurs meurent,
 *    l'antimatière disparaît, aucun bâtiment détruit).
 * Parent du Blueprint Build_PiegeMagnetique (1 entrée tapis, 1 sortie tapis, 1 prise électrique).
 */
UCLASS()
class PROJETFUSION_API APFMagneticTrap : public AFGBuildableFactory
{
	GENERATED_BODY()
public:
	APFMagneticTrap();
	virtual void BeginPlay() override;
	virtual void Factory_Tick(float dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Antimatière stockée (affichage). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Antimatière")
	int32 GetStoredAntimatter() const { return StoredCount; }
	/** Capacité du piège. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Antimatière")
	int32 GetTrapCapacity() const;
	/** Vrai si le piège est alimenté. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Antimatière")
	bool IsTrapPowered() const { return bTrapPowered; }

	/** Thread de jeu, serveur : met à jour l'affichage, renvoie l'antimatière stockée. */
	int32 GameThreadUpdate();
	/** Serveur : l'antimatière stockée disparaît (explosion). */
	void DestroyAntimatter();

protected:
	virtual bool CanProduce_Implementation() const override { return true; }

	UPROPERTY(SaveGame, VisibleAnywhere, Category = "Projet Fusion")
	TObjectPtr<UFGInventoryComponent> Storage;

	UPROPERTY() TArray<TObjectPtr<UFGFactoryConnectionComponent>> BeltInputs;

	UPROPERTY(Replicated) int32 StoredCount = 0;
	UPROPERTY(Replicated) bool bTrapPowered = false;
};

/**
 * Catapulte orbitale (palier 11, 2026-12-12) : machine à recettes à électricité variable.
 *  - Lancement de capsule : la capsule retombe au hasard sur la carte, dans une caisse marquée (butin extraterrestre).
 *  - Missions de sonde : la sonde revient avec de l'iridium, de la poussière d'étoile ou de l'hélium-3.
 * Parent du Blueprint Build_CatapulteOrbitale (2 entrées tapis, 2 sorties tapis, 1 sortie tuyau, prise, courbe d'électricité).
 */
UCLASS()
class PROJETFUSION_API APFOrbitalCatapult : public AFGBuildableManufacturerVariablePower
{
	GENERATED_BODY()
public:
	/** Lancements de capsule terminés depuis le dernier appel (thread de jeu, APFSpaceSubsystem). */
	int32 TakePendingLaunches() { return PendingLaunches.Set(0); }

protected:
	virtual void Factory_TickProducing(float dt) override;
	/** Recette sans produit (lancement de capsule) : rien à répartir sur les sorties. */
	virtual bool AssignOutputAccessIndices(TSubclassOf<UFGRecipe> Recipe) override;

	FThreadSafeCounter PendingLaunches;
	float LastProgress = 0.f;
};
