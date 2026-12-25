#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFDoubleJump.generated.h"

class AFGCharacterPlayer;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Blade Runners Mk2 (2026-12-25, tktoma : « un Décathlon Mk2 qui permet un double saut, avec un choix de priorité entre double saut, jetpack et
 * hover Mk1, Mk2 »). Équipement des jambes, enfant de celui du jeu (Outils/pf_equipements.py) : même vitesse, même hauteur de saut, plus un
 * deuxième saut en l'air. La règle est dans APFPlayerBattery::UpdateDoubleJump, avec le choix du joueur (sauvegardé) :
 *  - double saut d'abord : la touche fait le deuxième saut ; tenue, elle lance ensuite le sac, comme après un saut normal ;
 *  - sac à dos d'abord : la touche lance le sac ; le deuxième saut ne sert que si le sac ne peut pas (plus de carburant, pas de courant).
 */
namespace PFDoubleJump
{
	bool IsWearing(const AFGCharacterPlayer* Player);
	/** Le deuxième saut est disponible (joueur local ou serveur). */
	bool IsReady(const AFGCharacterPlayer* Player);
}

/** Propulseurs posés au dos des deux lames : chevrons lumineux tant que le saut est prêt, jets et onde sous les pieds quand il part. */
UCLASS()
class PROJETFUSION_API UPFDoubleJumpFx : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFDoubleJumpFx();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	void Burst();

private:
	static constexpr float JetWidth = 0.34f;      // SM_PF_Jet : 10 cm de rayon, 1 m de long ; tuyère de 3,5 cm
	/** Faux : modèle absent, on garde les lames du jeu telles quelles. */
	bool Build();
	static void Copy(const USkeletalMeshComponent* From, UStaticMeshComponent* To);

	UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> Blades;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Bodies;      // même ordre que Blades
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Jets;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Wave;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glow;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> JetMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WaveMaterial;
	int32 BuildTries = 0;
	bool bFailed = false;
	float SinceBurst = 100.f;
	float Light = 4.f;
};
