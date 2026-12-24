#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PFGasLeak.generated.h"

class UAudioComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Fuite de gaz du marais (2026-12-24, tktoma : « fuites de gaz près des sources d'hélium »). Une croûte fendue : elle siffle doucement, puis les
 * plaques tremblent et le sol gronde deux secondes, et le jet part. Dégâts de gaz du jeu : le masque protège, et son filtre s'use.
 * Le rythme vient de l'horloge du serveur et de l'endroit : tout le monde voit le même jet, sans rien envoyer sur le réseau.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API APFGasLeak : public AActor
{
	GENERATED_BODY()
public:
	APFGasLeak();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	enum class EStage : uint8 { Calm, Rumble, Jet };
	EStage GetStage(float& OutProgress) const;
	void Hurt(float DeltaSeconds);
	void BuildVisual();
	void Show(EStage Stage, float Progress, float DeltaSeconds);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Origin;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Crust;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Geyser;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GeyserMaterial;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Puff;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Hiss;
	float Period = 16.f;
	float Offset = 0.f;
	float HurtTimer = 0.f;
	float Lift = 0.f;                // 0 à 1 : plaques soulevées
	float Force = 0.f;               // 0 à 1 : jet
	float Time = 0.f;
	float PuffTimer = 0.f;
	EStage Last = EStage::Calm;
	bool bBuilt = false;
};
