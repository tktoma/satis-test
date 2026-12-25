#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFVehicleTurbo.generated.h"

class UAudioComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Propulseurs photoniques des véhicules (2026-12-25, tktoma : « effet particulier de turbo avec la batterie photonique »). Deux nacelles à
 * l'arrière (Modeles3D/Equipements/turbo.py), visibles tant que la batterie entamée est photonique. Pendant le turbo : jets, anneaux de choc,
 * lumière au sol, sons du hover Mk2, et champ de vision élargi pour le conducteur. Local à chaque ordinateur, rien n'est sauvegardé.
 */
UCLASS()
class PROJETFUSION_API UPFVehicleTurboFx : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFVehicleTurboFx();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** bDriver : ce joueur conduit le véhicule. */
	void SetTurbo(bool bOn, bool bDriver);

private:
	static constexpr int32 RingsPerPod = 3;
	bool Build();
	void UpdateCamera(float DeltaTime);
	void UpdateSound();

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pods;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Jets;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glow;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> JetMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RingMaterial;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Voice;
	TWeakObjectPtr<UCameraComponent> Camera;
	/** Sortie des tuyères : x, ± y, z dans le repère du véhicule, et taille des nacelles. */
	FVector Mount = FVector::ZeroVector;
	float Size = 1.f;
	float Power = 0.f;           // 0 éteint, 1 pleine poussée
	float Phase = 0.f;
	float BaseFov = 0.f;         // champ de vision d'avant le turbo ; 0 = pas touché
	bool bTurbo = false;
	bool bDriving = false;
	bool bPhotonic = false;
	bool bBuilt = false;
	bool bFailed = false;
};
