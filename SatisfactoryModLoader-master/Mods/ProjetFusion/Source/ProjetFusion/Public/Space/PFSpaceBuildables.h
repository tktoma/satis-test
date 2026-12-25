#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturerVariablePower.h"
#include "HAL/ThreadSafeCounter.h"
#include "PFSpaceBuildables.generated.h"

class UFGInventoryComponent;
class UFGFactoryConnectionComponent;
class AFGBuildableManufacturer;

/**
 * Piège magnétique (palier 10, 2026-12-12) : stocke l'antimatière.
 *  - 2026-12-16 (tktoma) : MODULE DE L'ACCUMULATEUR. Il se pose contre un accumulateur (hologramme APFMagneticTrapHologram,
 *    place PFBalance::TrapAttachOffset) et prend directement l'antimatière dans l'inventaire de sortie de l'accumulateur,
 *    seulement quand il est alimenté. Plus d'entrée tapis (une entrée laissée dans le Blueprint marche encore).
 *    Rattaché : la liaison (SM_PiegeMagnetique_Liaison) est affichée chez tous les joueurs.
 *  - 2026-12-16 13:59 : plus de poteau électrique. La prise du Blueprint (FGPowerConnection) est gardée mais cachée ; une
 *    fois rattaché, elle est reliée (connexion cachée du jeu, comme les quais de gare) à la prise de l'accumulateur :
 *    les 500 MW du piège passent par le câble de l'accumulateur.
 *  - Sortie(s) tapis : l'antimatière stockée. C'est la seule sortie possible (25/12, tktoma) : les tapis de l'accumulateur
 *    ne reçoivent pas d'antimatière, et il n'en fabrique que si un piège est posé contre lui (APFSpaceSubsystem::UpdateAccumulators).
 *  - Fenêtre : contenu, état, accumulateur, sortie (UPFThermalWindow).
 *  - 500 MW en permanence. Coupure de courant avec de l'antimatière dedans = explosion (tous les joueurs meurent,
 *    l'antimatière disparaît, aucun bâtiment détruit).
 * Parent du Blueprint Build_PiegeMagnetique (1 sortie tapis, 1 prise électrique).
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
	/** Relié à un circuit qui a du courant (HasPower() seul peut être vrai sans câble). */
	bool IsReallyPowered() const;
	/** Vrai si le piège est alimenté (répliqué, mis à jour par GameThreadUpdate). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Antimatière")
	bool IsTrapPowered() const { return bTrapPowered; }

	/** Accumulateur auquel le piège est rattaché (nul sinon). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Antimatière")
	AFGBuildableManufacturer* GetLinkedAccumulator() const { return LinkedAccumulator.Get(); }
	/** Vrai si le piège est rattaché à un accumulateur (répliqué). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Antimatière")
	bool IsLinked() const { return bLinked; }

	/** Accumulateur du mod (Blueprint Build_Accumulateur). */
	static bool IsAccumulator(const AActor* Actor);
	/** Machine réglée sur l'antimatière. */
	static bool MakesAntimatter(const AFGBuildableManufacturer* Machine);
	/** Accumulateur réglé sur l'antimatière sans piège contre lui : il ne produit pas. Appelé depuis les threads de l'usine. */
	static bool IsWaitingForTrap(const AFGBuildableManufacturer* Machine);
	/** Serveur : accumulateurs qui ont un piège contre eux (APFSpaceSubsystem). */
	static void SetServedAccumulators(TSet<const AFGBuildableManufacturer*>&& Machines);
	/** Serveur, thread de jeu : ferme les tapis de sortie d'un accumulateur qui fait de l'antimatière, les rouvre pour les autres recettes. */
	static void UpdateNormalOutputs(AFGBuildableManufacturer* Machine);
	/** Vrai si le piège est à sa place contre cet accumulateur. */
	bool IsAgainst(const AActor* Accumulator) const;
	/** Place du piège rattaché à cet accumulateur. */
	static FTransform GetAttachTransform(const AActor* Accumulator);

	/** Thread de jeu, serveur : rattache le piège, prend l'antimatière de l'accumulateur, met à jour l'affichage,
	 *  renvoie l'antimatière stockée. */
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

	UPROPERTY(ReplicatedUsing = OnRep_Linked) bool bLinked = false;
	UFUNCTION() void OnRep_Linked() { UpdateLinkVisual(); }
	/** Affiche ou cache la liaison avec l'accumulateur (maillage créé à la première liaison). */
	void UpdateLinkVisual();
	void TryLinkAccumulator();
	/** Serveur : relie la prise cachée du piège à celle de l'accumulateur rattaché (une seule fois). */
	void LinkPower(AFGBuildableManufacturer* Accumulator);

	UPROPERTY() TObjectPtr<class UStaticMeshComponent> LinkMesh;
	/** Répliqué : la fenêtre des autres joueurs montre aussi l'accumulateur. */
	UPROPERTY(Replicated) TWeakObjectPtr<AFGBuildableManufacturer> LinkedAccumulator;
	double NextLinkTry = 0.0;
};

/**
 * Catapulte orbitale (palier 11, 2026-12-12) : machine à recettes à électricité variable.
 * Trois capsules (25/12, tktoma), fabriquées à partir d'une sonde et d'une charge de propulsion :
 *  - orbitale (avec une balise) : ne revient pas ici. Après CapsuleFlightSeconds, elle retombe à 100 m du tir ou plus, avec des
 *    Somersloops et des sphères de Mercer (caisse du jeu + APFLandedCapsule) ;
 *  - de ressources : 3 missions (iridium, poussière d'étoile, hélium-3), revient sous parachute ;
 *  - de récupération (avec des batteries photoniques) : disques durs des épaves en orbite, revient aussi.
 * Toutes reviennent cassées : UPFDesc_CapsuleCassee, à recycler ou à broyer.
 * Parent du Blueprint Build_CatapulteOrbitale (2 entrées tapis, 2 sorties tapis, 1 sortie tuyau, prise, courbe d'électricité).
 */
UCLASS()
class PROJETFUSION_API APFOrbitalCatapult : public AFGBuildableManufacturerVariablePower
{
	GENERATED_BODY()
public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Dismantle_Implementation() override;
	virtual void BeginPlay() override;
	virtual void Factory_StartProducing() override;

	/** Étapes d'un cycle, en secondes : tir, retour au-dessus de la catapulte (parachute), pose, descente dans le tube. Partagé par les
	 *  animations, les sons et la fenêtre. */
	struct FFlightPlan { float Launch = 0.f; float Return = 0.f; float Descent = 0.f; float Slide = 0.f; };
	static FFlightPlan PlanFlight(float Cycle, bool bReturns);
	/** Capsules orbitales encore en l'air : secondes avant leur chute (répliqué). */
	const TArray<float>& GetFlights() const { return Flights; }
	/** Serveur, thread de jeu : nouveaux tirs, temps qui passe ; renvoie le nombre de capsules qui retombent maintenant. */
	int32 UpdateFlights(float Dt);

protected:
	virtual void Factory_TickProducing(float dt) override;
	/** Recette sans produit (lancement de capsule) : rien à répartir sur les sorties. */
	virtual bool AssignOutputAccessIndices(TSubclassOf<UFGRecipe> Recipe) override;

	/** La puissance monte jusqu'au tir, puis retombe au minimum : déplace les clés de la courbe selon la recette et la durée du cycle. */
	void AimPowerCurve();

	/** Lancements terminés, comptés par le thread de l'usine. */
	FThreadSafeCounter PendingLaunches;
	UPROPERTY(SaveGame, Replicated) TArray<float> Flights;
	float LastProgress = 0.f;
};
