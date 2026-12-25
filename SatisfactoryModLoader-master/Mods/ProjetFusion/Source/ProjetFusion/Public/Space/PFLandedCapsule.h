#pragma once

#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "GameFramework/Actor.h"
#include "PFLandedCapsule.generated.h"

class AFGCrate;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Capsule orbitale retombée sur la carte (2026-12-25, tktoma : « elle pop sur la map… avec une balise dessus »). Décor posé à côté de la caisse
 * de butin du jeu : la capsule cassée, sa balise à éclats et un trait de lumière visible de loin. Sauvegardée ; disparaît avec la caisse.
 */
UCLASS(NotPlaceable)
class PROJETFUSION_API APFLandedCapsule : public AActor, public IFGSaveInterface
{
	GENERATED_BODY()
public:
	APFLandedCapsule();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Serveur : la caisse que cette balise signale. */
	void SetCrate(AFGCrate* NewCrate);

	// IFGSaveInterface
	virtual void PreSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& out_dependentObjects) override {}
	virtual bool ShouldSave_Implementation() const override { return true; }
	virtual bool NeedTransform_Implementation() override { return true; }

private:
	UPROPERTY(SaveGame)
	TObjectPtr<AFGCrate> Crate;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Capsule;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	float CheckTimer = 5.f;
};
