#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DamageTypes/FGPointDamageType.h"
#include "Engine/NetSerialization.h"
#include "Equipment/FGEquipment.h"
#include "FGCategory.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "PFEquipment.generated.h"

class APFLaserTrail;
class APFPlayerBattery;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// ---------------------------------------------------------------- Objets
/** Équipement du mod : l'objet d'inventaire. */
UCLASS(Abstract)
class PROJETFUSION_API UPFEquipmentDescBase : public UFGEquipmentDescriptor
{
	GENERATED_BODY()
public:
	/** Icône T_<AssetName>, objet au sol SM_<AssetName>. */
	FString AssetName;
	void PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc);
	/** Classe équipée, icône, maillage, catégorie. */
	void PFFinish(UClass* EquipmentClass, TSubclassOf<UFGCategory> Category);
};
UCLASS() class PROJETFUSION_API UPFDesc_HoverMk2 : public UPFEquipmentDescBase { GENERATED_BODY() public: UPFDesc_HoverMk2(); };
UCLASS() class PROJETFUSION_API UPFDesc_Bouclier : public UPFEquipmentDescBase { GENERATED_BODY() public: UPFDesc_Bouclier(); };
UCLASS() class PROJETFUSION_API UPFDesc_LamesMk2 : public UPFEquipmentDescBase { GENERATED_BODY() public: UPFDesc_LamesMk2(); };
UCLASS() class PROJETFUSION_API UPFDesc_PistoletLaser : public UPFEquipmentDescBase { GENERATED_BODY() public: UPFDesc_PistoletLaser(); };

/** Dégâts du rayon laser. */
UCLASS()
class PROJETFUSION_API UPFDamageType_Laser : public UFGPointDamageType
{
	GENERATED_BODY()
};

// ---------------------------------------------------------------- Bouclier électrique
/**
 * Bouclier électrique (emplacement corps, à la place de la combinaison) : absorbe ShieldMax points de dégâts, se recharge après
 * ShieldRechargeDelay secondes sans coup, sur la batterie du joueur. Un assaut de créature est arrêté net et la créature repoussée.
 * Arrête les radiations contre de la batterie, jamais le gaz. Le mode Dieu du jeu coupe les dégâts avant : le bouclier ne voit alors rien.
 * Posé sur le corps du joueur (harnais, couronnes qui tournent) ; un dôme de cellules électriques s'allume à l'impact.
 */
UCLASS()
class PROJETFUSION_API APFEnergyShield : public AFGEquipment
{
	GENERATED_BODY()
public:
	APFEnergyShield();
	float GetPoints() const { return Points; }
	/** Le champ arrête des radiations en ce moment. */
	bool IsStoppingRadiation() const { return RadiationMW > 0.f; }
	/** Ce que ça coûte à la batterie, en MW, et la jauge de radiations du jeu (0 à 1). */
	float GetRadiationMW() const { return RadiationMW; }
	float GetRadiationGauge() const;

	virtual void Equip(AFGCharacterPlayer* character) override;
	virtual void UnEquip() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	float OnDamage(AActor* DamagedActor, float DamageAmount, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);
	UFUNCTION()
	void OnRep_Hit();

	void Listen(bool bOn);
	/** Repousse la créature qui vient de frapper. */
	void PushBack(class AFGCreature* Creature) const;
	void ShowHit();
	void BuildVisual(AFGCharacterPlayer* Wearer);
	void RemoveVisual();
	void UpdateVisual(AFGCharacterPlayer* Wearer, float DeltaSeconds);

	UPROPERTY(SaveGame, Replicated) float Points = 0.f;
	UPROPERTY(Replicated) bool bRecharging = false;
	/** Électricité prise en ce moment pour arrêter les radiations ; 0 hors d'une zone ou batterie vide. */
	UPROPERTY(Replicated) float RadiationMW = 0.f;
	/** Un coup de plus : chaque ordinateur montre l'effet. Direction du coup, force (0 à 1), et 1 si le bouclier vient de tomber. */
	UPROPERTY(ReplicatedUsing = OnRep_Hit) uint8 HitCount = 0;
	UPROPERTY(Replicated) FVector_NetQuantizeNormal HitDirection = FVector::ForwardVector;
	UPROPERTY(Replicated) float HitStrength = 0.f;
	UPROPERTY(Replicated) bool bBroken = false;

	UPROPERTY(Transient) TObjectPtr<AFGCharacterPlayer> Listened;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> Arcs;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Dome;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DomeMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowMaterial;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RechargeVoice;
	TWeakObjectPtr<AFGCharacterPlayer> Worn;
	TArray<FQuat> RingRest;
	float RingAngle = 0.f;
	float RingSpeed = 0.f;
	float FlashAge = 10.f;
	float SinceHit = 1000.f;
	float ArcTimer = 0.f;
	float LastPoints = 0.f;
};

// ---------------------------------------------------------------- Pistolet laser
/** Pistolet laser (bras) : rayon continu tant que la détente est tenue, sur la batterie du joueur. */
UCLASS()
class PROJETFUSION_API APFLaserPistol : public AFGEquipment
{
	GENERATED_BODY()
public:
	APFLaserPistol();

	virtual void PostInitProperties() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void UnEquip() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Poses et montages repris du pistolet à clous (mêmes animations de bras). */
	void PFCopyPosesFrom(const AFGEquipment* GameGun);

protected:
	virtual void HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction action, EDefaultEquipmentActionEvent actionEvent) override;

private:
	/** Through : point par lequel faire passer le rayon, au lieu du centre de l'écran. */
	bool TraceBeam(AFGCharacterPlayer* Shooter, FVector& OutEnd, FHitResult& OutHit, const FVector* Through = nullptr) const;
	/** Traînée brûlée derrière le point d'impact. */
	void Burn(AFGCharacterPlayer* Shooter, bool bHit, const FHitResult& Hit, float DeltaSeconds);
	void ServerFire(AFGCharacterPlayer* Shooter, float DeltaSeconds);
	/** Outil de près : plantes, arbres et rochers (serveur). */
	void ServerCut(AFGCharacterPlayer* Shooter, const FHitResult& Hit, const FVector& End, float DeltaSeconds);
	void BuildVisual();
	void UpdateVisual(AFGCharacterPlayer* Shooter, float DeltaSeconds);
	void StopBeam();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Origin;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Gun;
	/** Tire vraiment (détente tenue et batterie non vide), vu par les autres joueurs. */
	UPROPERTY(Replicated) bool bBeamOn = false;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Claws;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamMaterial;
	/** Matériau en vue de dos (0) et à la première personne (1). */
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> GunMaterials;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> MuzzleLight;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> ImpactLight;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> BeamVoice;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> ImpactVoice;
	/** Arbre ou rocher en cours de découpe, et depuis combien de temps le rayon le touche. */
	TWeakObjectPtr<UObject> CutTarget;
	int32 CutInstance = INDEX_NONE;
	TWeakObjectPtr<APFLaserTrail> Trail;
	FVector LastBurn = FVector::ZeroVector;
	bool bBurning = false;
	bool bPosesCopied = false;
	float CutTime = 0.f;
	bool bTrigger = false;
	bool bWasOn = false;
	bool bVisualTried = false;
	int32 ViewMode = -1;
	float DamageTimer = 0.f;
	float SparkTimer = 0.f;
	float RingAngle = 0.f;
	float RingSpeed = 0.f;
	float Open = 0.f;
	float DryTimer = 0.f;
	float Clock = 0.f;
};

// ---------------------------------------------------------------- Hover Mk2
/** Modèle animé du hover Mk2, posé par-dessus le squelette du hover du jeu (dont on garde les manettes) : turbines, couronnes, volets. */
UCLASS()
class PROJETFUSION_API UPFHoverMk2Fx : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFHoverMk2Fx();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool Build();
	UStaticMeshComponent* AddPart(const TCHAR* Piece, USceneComponent* Parent, const FVector& Pivot, float Scale, const FQuat& Rotation);

	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Pack;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Frame;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Crowns;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pods;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Fans;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Flaps;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Jets;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glow;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> JetMaterial;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Voice;
	TArray<FQuat> FlapRest;
	float Power = 0.f;
	float FanAngle = 0.f;
	float CrownAngle = 0.f;
	float Pitch = 0.f;
	float Roll = 0.f;
	float Boost = 0.f;
	bool bBuilt = false;
	bool bFailed = false;
	bool bWasActive = false;
};

/** Mise en place des équipements : données des classes, carburant des drones, hover hors réseau. */
namespace PFEquipment
{
	/** Depuis FPFContent::Apply : descripteurs, recettes, réglages du hover Mk2, batterie photonique dans les drones. */
	void Apply(TSubclassOf<UFGCategory> Category);
	/** Dans le jeu seulement : hover sur batterie. */
	void InstallHooks();
}
