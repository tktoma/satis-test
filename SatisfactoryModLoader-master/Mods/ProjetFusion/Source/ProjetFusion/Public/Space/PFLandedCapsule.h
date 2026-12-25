#pragma once

#include "CoreMinimal.h"
#include "FGActorRepresentationInterface.h"
#include "FGSaveInterface.h"
#include "GameFramework/Actor.h"
#include "PFLandedCapsule.generated.h"

class AFGCrate;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMeshComponent;
class UTexture2D;

/**
 * Capsule orbitale retombée sur la carte (2026-12-25, tktoma : « elle pop sur la map… avec une balise dessus »). Décor posé à côté de la caisse
 * de butin du jeu : la capsule cassée, sa balise à éclats et un trait de lumière visible de loin. Sauvegardée ; disparaît avec la caisse.
 *
 * Posée dès le tir, invisible, à l'endroit où la capsule retombera : elle porte le repère de la carte et de la boussole (« chute dans 8 min »).
 * Une fois retombée, la caisse n'apparaît que quand le terrain est chargé autour d'elle : jamais dans le sol ni en l'air.
 */
UCLASS(NotPlaceable)
class PROJETFUSION_API APFLandedCapsule : public AActor, public IFGSaveInterface, public IFGActorRepresentationInterface
{
	GENERATED_BODY()
public:
	APFLandedCapsule();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Serveur, avant l'apparition : la capsule vient de partir, elle sera là dans tant de secondes. */
	void Launch(AActor* InLauncher, float InFallIn, const FVector& NodeLocation);
	/** Serveur : la capsule est retombée ; la caisse est posée dès que le sol est connu. */
	void Land();
	bool HasLanded() const { return bLanded; }
	AActor* GetLauncher() const { return Launcher; }
	float GetFallIn() const { return FallIn; }
	/** Serveur : temps restant avant la chute (met à jour le texte du repère à chaque minute). */
	void SetFallIn(float Seconds);

	// IFGActorRepresentationInterface : repère de la carte et de la boussole
	virtual bool AddAsRepresentation() override;
	virtual bool UpdateRepresentation() override;
	virtual bool RemoveAsRepresentation() override;
	virtual bool IsActorStatic() override { return false; }     // descend au sol quand le terrain est chargé
	virtual FVector GetRealActorLocation() override { return GetActorLocation(); }
	virtual FRotator GetRealActorRotation() override { return FRotator::ZeroRotator; }
	virtual UTexture2D* GetActorRepresentationTexture() override;
	virtual UMaterialInterface* GetActorRepresentationCompassMaterial() override;
	virtual FText GetActorRepresentationText() override;
	virtual FLinearColor GetActorRepresentationColor() override { return FLinearColor::White; }
	virtual ERepresentationType GetActorRepresentationType() override { return ERepresentationType::RT_DismantleCrate; }
	virtual bool GetActorShouldShowInCompass() override { return true; }
	virtual bool GetActorShouldShowOnMap() override { return true; }

	// IFGSaveInterface
	virtual void PreSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& out_dependentObjects) override {}
	virtual bool ShouldSave_Implementation() const override { return true; }
	virtual bool NeedTransform_Implementation() override { return true; }

private:
	/** Serveur : gisement le plus proche, pour les capsules des parties d'avant (retombées sous la carte). */
	void FindAnchor();
	/** Serveur : cherche le sol quand un joueur approche, et pose la caisse. */
	void TryPlaceCrate();
	static int32 Minutes(float Seconds) { return FMath::Max(1, FMath::CeilToInt(Seconds / 60.f)); }

	UPROPERTY(SaveGame)
	TObjectPtr<AFGCrate> Crate;
	/** Catapulte qui a tiré (tant que la capsule est en l'air). */
	UPROPERTY(SaveGame)
	TObjectPtr<AActor> Launcher;
	UPROPERTY(SaveGame)
	float FallIn = 0.f;
	/** Gisement près duquel la capsule tombe : la bonne hauteur du sol, même quand le terrain n'est pas chargé. */
	UPROPERTY(SaveGame)
	FVector Anchor = FVector::ZeroVector;
	// Valeurs par défaut = épaves des parties d'avant le 25/12 au soir : retombées, avec leur caisse, mais à une hauteur fausse, donc à reposer.
	UPROPERTY(SaveGame, Replicated)
	bool bLanded = true;
	/** Sur un sol vérifié. */
	UPROPERTY(SaveGame, Replicated)
	bool bPlaced = false;
	/** Le butin a déjà été tiré : une caisse disparue a été vidée, on n'en refait pas une. */
	UPROPERTY(SaveGame)
	bool bCrateMade = true;

	UPROPERTY() TObjectPtr<UTexture2D> MapIcon;
	UPROPERTY() TObjectPtr<UMaterialInterface> CompassMaterial;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Capsule;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	float CheckTimer = 5.f;
	/** Secondes passées par un joueur tout près sans que le sol soit trouvé. */
	int32 BlindChecks = 0;
	bool bCrateMarkRemoved = false;
};
