#pragma once

#include "CoreMinimal.h"
#include "FGPipeConnectionComponent.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildablePipeBase.h"
#include "FGBuildablePolePipe.h"
#include "Materials/MaterialInterface.h"
#include "PFThermal.generated.h"

/**
 * Port thermique. Classe à part (comme les hypertubes) : un câble thermique ne peut se brancher
 * que sur un port thermique, jamais sur un tuyau de fluide.
 *
 * - Sur les machines du jeu qui chauffent et sur les radiateurs / refroidisseurs : ajouté
 *   automatiquement par le mod (au-dessus de la machine) s'il n'y en a pas déjà un dans le Blueprint.
 * - Sur les câbles, supports et raccords : à mettre dans le Blueprint (composant « PFThermalConnection »).
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class PROJETFUSION_API UPFThermalConnection : public UFGPipeConnectionComponentBase
{
	GENERATED_BODY()
public:
	UPFThermalConnection();

	// Un port thermique ne s'accroche qu'à un autre port thermique (jamais à un tuyau de fluide),
	// et toujours s'il est libre (supports compris).
	virtual bool CanSnapTo(UFGPipeConnectionComponentBase* OtherConnection) const override;
	virtual bool CanConnectTo(const UFGPipeConnectionComponentBase* OtherConnection) const override;
	virtual bool CheckCompatibility(UFGPipeConnectionComponentBase* OtherConnection, class AFGHologram* BuildStepOwner) override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Points d'accroche de supports (« Snap Only ») existants : supports au sol, muraux, etc. */
	static const TSet<TWeakObjectPtr<UPFThermalConnection>>& GetSnapPoints() { return SnapPoints; }

private:
	static TSet<TWeakObjectPtr<UPFThermalConnection>> SnapPoints;
};

/**
 * Câble thermique : se pose comme un tuyau (même hologramme, supports, longueur max),
 * transporte la chaleur des machines vers les refroidisseurs.
 *
 * Chaque niveau a un débit maximal (°C de refroidissement transportés). Au-delà, la charge du
 * câble monte (avec inertie) ; à 100 % il passe en surcharge : il est considéré comme débranché
 * jusqu'à redescendre à 50 % de charge.
 *
 * Ne pas utiliser directement : parents des Blueprints = APFThermalCableMk1 / Mk2 / Mk3.
 */
UCLASS(Abstract)
class PROJETFUSION_API APFThermalCable : public AFGBuildablePipeBase
{
	GENERATED_BODY()
public:
	/** Crée les deux connexions du câble (comme le fait chaque type de tuyau du jeu). */
	APFThermalCable();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	// Affichage : le jeu dessine ses tuyaux en « instances légères » déformées par un matériau
	// spécial (absent du projet de mod). On les désactive et on dessine le câble nous-mêmes
	// avec des spline meshes standard : n'importe quel mesh et matériau fonctionnent.
	// (Pas de surcharge renvoyant TArray<FInstanceData> : son destructeur n'est pas exporté par le jeu.)
	virtual bool DoesContainLightweightInstances_Native() const override { return false; }

	/** Débit maximal (°C de refroidissement transportés). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Câble thermique")
	float GetMaxHeatFlow() const { return MaxHeatFlow; }

	/** Charge du câble : 0 = vide, 1 = surcharge. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Câble thermique")
	float GetCharge() const { return ReplicatedChargePercent / 100.f; }

	/** Vrai si le câble est en surcharge (débranché). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Câble thermique")
	bool IsOverloaded() const { return bOverloaded; }

	/** Débit actuel (°C transportés), calculé à chaque mise à jour. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Câble thermique")
	float GetHeatFlow() const { return HeatFlow; }

	UPFThermalConnection* GetThermalConnection(int32 Index) const;

	/** Nombre de bouts de câble thermique posés à cet endroit (ex. sur un support). */
	static int32 CountEndsAt(const UObject* WorldContext, const FVector& Location);

	/** Serveur : met à jour la charge avec le débit calculé, et l'état de surcharge. */
	void ServerUpdateCharge(float Flow, float Dt);
	/** Thread de jeu : débit calculé (serveur et clients, pour l'affichage). */
	void SetHeatFlow(float Flow) { HeatFlow = Flow; }

	/** Serveur : mémorise les bâtiments branchés, et rebranche après un chargement de partie. */
	void ServerMaintainLinks();

	/** Remplacé sur place par un câble d'un autre niveau (23/12) : le nouveau reprend ses branchements. */
	virtual void Upgrade_Implementation(AActor* newActor) override;
	/** Ce bout est-il branché (ou à rebrancher) sur ce bâtiment ? */
	bool IsLinkedTo(int32 Index, const AActor* Building) const;
	/** Serveur : ce bout se rebranchera sur ce bâtiment (ancien bâtiment remplacé sur place). */
	void RelinkTo(int32 Index, AActor* Building);

	/**
	 * Effet visuel (2026-12-11) : un matériau « overlay » posé par-dessus tous les meshes du câble, quelle que soit leur forme.
	 * Froid qui circule : bleu, plus fort avec la charge ; près de la limite : orange ; en surcharge : rouge.
	 * Paramètres du matériau : « Couleur » (vecteur) et « Intensite » (scalaire). Vide : M_PFEffetCable du mod.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Projet Fusion|Câble thermique")
	TObjectPtr<UMaterialInterface> EffectMaterial;

protected:
	virtual TSubclassOf<UFGPipeConnectionComponentBase> GetConnectionType_Implementation() override;

	/** Débit maximal, fixé par les sous-classes Mk1 / Mk2 / Mk3. */
	float MaxHeatFlow = 100.f;

private:
	/** Charge exacte (serveur). */
	float Charge = 0.f;
	float HeatFlow = 0.f;

	/** Crée les spline meshes qui dessinent le câble (pas sur un serveur dédié). */
	void BuildVisualMeshes();
	/** Place les deux connexions aux bouts du tracé, tournées vers l'extérieur. */
	void PlaceConnectionsAtEnds();

	UPROPERTY(Transient)
	TArray<TObjectPtr<class USplineMeshComponent>> VisualMeshes;

	UPROPERTY(ReplicatedUsing = OnRep_ThermalState)
	uint8 ReplicatedChargePercent = 0;

	UPROPERTY(ReplicatedUsing = OnRep_ThermalState)
	bool bOverloaded = false;

	UFUNCTION()
	void OnRep_ThermalState();
	/** Met à jour l'effet visuel (pas sur un serveur dédié). */
	void UpdateHeatEffect();

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> EffectMID;

	/**
	 * Bâtiments branchés à chaque bout. Les ports ajoutés par le mod aux machines du jeu
	 * n'existent pas encore au chargement d'une partie : on rebranche grâce à ces références.
	 */
	UPROPERTY(SaveGame)
	TObjectPtr<AActor> LinkedActor0;
	UPROPERTY(SaveGame)
	TObjectPtr<AActor> LinkedActor1;
	/** Passages de suite où le seul port libre était loin de ce bout (24/12) : le 2e port de la machine arrive peut-être. */
	uint8 FarPortWaits[2] = { 0, 0 };
};

UCLASS()
class PROJETFUSION_API APFThermalCableMk1 : public APFThermalCable
{
	GENERATED_BODY()
public:
	APFThermalCableMk1();
};

UCLASS()
class PROJETFUSION_API APFThermalCableMk2 : public APFThermalCable
{
	GENERATED_BODY()
public:
	APFThermalCableMk2();
};

UCLASS()
class PROJETFUSION_API APFThermalCableMk3 : public APFThermalCable
{
	GENERATED_BODY()
public:
	APFThermalCableMk3();
};

/**
 * Raccord thermique (fusionneur / répartiteur) : relie entre eux tous ses ports thermiques.
 * Ports à mettre dans le Blueprint (composants PFThermalConnection, 3 ou 4).
 * La chaleur circule dans les deux sens : fusionneur et répartiteur ont la même logique.
 */
UCLASS()
class PROJETFUSION_API APFThermalJunction : public AFGBuildable
{
	GENERATED_BODY()
};

/**
 * Support de câble thermique (au sol) : support de tuyau du jeu dont le point d'accroche
 * est un port thermique. Parent du Blueprint Build_SupportCable (copie de Build_PipelineSupport
 * dont on change la classe parente).
 */
UCLASS()
class PROJETFUSION_API APFThermalSupport : public AFGBuildablePolePipe
{
	GENERATED_BODY()
public:
	APFThermalSupport();
	virtual void BeginPlay() override;
};
