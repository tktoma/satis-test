#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Equipment/FGAmmoTypeProjectile.h"
#include "Equipment/FGStickyExplosive.h"
#include "GameFramework/Actor.h"
#include "PFNobelisks.generated.h"

class ACharacter;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

// ================================================================ Objets
/**
 * Munition du détonateur de nobélisques du jeu (2026-12-24). Les réglages de lancer, la prise en main et les animations sont copiés de la
 * nobélisque du jeu la plus proche ; seuls la bombe lancée, l'effet et l'aspect sont à nous.
 */
UCLASS(Abstract, NotBlueprintable)
class PROJETFUSION_API UPFNobeliskDescBase : public UFGAmmoTypeProjectile
{
	GENERATED_BODY()
public:
	/** <Nom> : icône T_<Nom>, modèle SM_<Nom> (tapis, sol), pièces SM_<Nom>_* (main, bombe lancée), sons <Nom>. */
	FString AssetName;
	void PFFinish(TSubclassOf<UFGAmmoTypeProjectile> Model, float MenuPriority);
	virtual void PostInitProperties() override;

protected:
	void PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc, TSubclassOf<AFGProjectile> Bomb);
};

/** Nobélisque à trou noir (demande du 11/12) : aspire puis téléporte les créatures et les joueurs touchés. */
UCLASS()
class PROJETFUSION_API UPFDesc_NobeliskTrouNoir : public UPFNobeliskDescBase
{
	GENERATED_BODY()
public:
	UPFDesc_NobeliskTrouNoir();
};

/** Bombe à neutrons : tue les créatures dans une très grande zone, ne casse rien, laisse des radiations trois minutes. */
UCLASS()
class PROJETFUSION_API UPFDesc_NobeliskNeutrons : public UPFNobeliskDescBase
{
	GENERATED_BODY()
public:
	UPFDesc_NobeliskNeutrons();
};

// ================================================================ Bombes lancées
/** Bombe collante du jeu, avec notre modèle animé. À l'explosion, l'hôte pose l'effet (APFNobeliskBlast), qui fait tout le reste. */
UCLASS(Abstract, NotBlueprintable)
class PROJETFUSION_API APFNobelisk : public AFGStickyExplosive
{
	GENERATED_BODY()
public:
	APFNobelisk();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnExplode_Implementation() override;

	const TCHAR* AssetName = TEXT("");
	UPROPERTY()
	TSubclassOf<class APFNobeliskBlast> BlastClass;

private:
	UPROPERTY(Transient) TObjectPtr<class UPFNobeliskModel> Model;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Hum;
	FVector LastPlace = FVector::ZeroVector;
	bool bStuck = false;
	bool bBlastDone = false;
};

UCLASS()
class PROJETFUSION_API APFNobelisk_TrouNoir : public APFNobelisk
{
	GENERATED_BODY()
public:
	APFNobelisk_TrouNoir();
};

UCLASS()
class PROJETFUSION_API APFNobelisk_Neutrons : public APFNobelisk
{
	GENERATED_BODY()
public:
	APFNobelisk_Neutrons();
};

// ================================================================ Effets
/** Explosion : posée par l'hôte, vue par tous. L'âge vient de l'horloge du serveur, tout le monde voit la même chose. */
UCLASS(Abstract, NotBlueprintable)
class PROJETFUSION_API APFNobeliskBlast : public AActor
{
	GENERATED_BODY()
public:
	APFNobeliskBlast();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void ServerTick(float Age, float DeltaSeconds) {}
	virtual void BuildVisual() {}
	virtual void ShowTick(float Age, float DeltaSeconds) {}

	UStaticMeshComponent* AddPart(const TCHAR* MeshName, const TCHAR* MaterialName, TObjectPtr<UMaterialInstanceDynamic>& OutMaterial);
	/** Créatures et joueurs vivants à moins de Radius, du plus proche au plus éloigné. */
	TArray<ACharacter*> FindTargets(float Radius) const;
	void Shake(float Radius, float Scale) const;

	UPROPERTY(Replicated)
	float StartTime = 0.f;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Origin;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Voice;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Shapes;
};

UCLASS()
class PROJETFUSION_API APFBlackHoleBlast : public APFNobeliskBlast
{
	GENERATED_BODY()
public:
	APFBlackHoleBlast();
protected:
	virtual void ServerTick(float Age, float DeltaSeconds) override;
	virtual void BuildVisual() override;
	virtual void ShowTick(float Age, float DeltaSeconds) override;
private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hole;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Disc;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Wave;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HoleMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DiscMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WaveMaterial;
	float PullTimer = 0.f;
	bool bSwallowed = false;
	bool bClosed = false;
};

UCLASS()
class PROJETFUSION_API APFNeutronBlast : public APFNobeliskBlast
{
	GENERATED_BODY()
public:
	APFNeutronBlast();
protected:
	virtual void ServerTick(float Age, float DeltaSeconds) override;
	virtual void BuildVisual() override;
	virtual void ShowTick(float Age, float DeltaSeconds) override;
private:
	void SpawnFallout();
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Wave;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Haze;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WaveMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HazeMaterial;
	TSet<TWeakObjectPtr<ACharacter>> Hit;
	bool bFallout = false;
};

// ================================================================ Modèle animé, dans la main et sur la bombe lancée
/** Pièces de la bombe (SM_<Nom>_Base, _Coeur, _Anneau, _Petale), tenues et animées par ce composant. Repère de la nobélisque du jeu : Z = axe. */
UCLASS()
class PROJETFUSION_API UPFNobeliskModel : public USceneComponent
{
	GENERATED_BODY()
public:
	UPFNobeliskModel();
	void Build(const FString& AssetName);
	void SetShown(bool bShow);
	/** Vue à la première personne : matériau du jeu qui suit la même déformation que les bras. */
	void SetFirstPerson(bool bFirst);
	/** 0 = en sécurité, 1 = armée (pétales ouverts, anneaux rapides). */
	float Armed = 0.f;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Fixed;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rings;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Petals;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Glow;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HandGlow;
	FString Asset;
	bool bFirstPerson = false;
	float Open = 0.f;
	float Angle = 0.f;
	float Time = 0.f;
	bool bShown = true;
};

/** Sur le détonateur du jeu : montre notre modèle à la place de la bombe du jeu quand une de nos munitions est en main. */
UCLASS()
class PROJETFUSION_API UPFNobeliskHandFx : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFNobeliskHandFx();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Clear();
	UPROPERTY(Transient) TObjectPtr<UPFNobeliskModel> Model;
	TWeakObjectPtr<USkeletalMeshComponent> Magazine;
	FString Shown;
};

namespace PFNobelisks
{
	/** Données : munitions, et leur ajout au détonateur du jeu. */
	void Apply();
	void InstallHooks();
}
