#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFTrains.generated.h"

class AFGBuildableTrainPlatform;
class AFGLocomotive;
class UAkAudioEvent;
class UFXSystemComponent;
class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Train Mk2 (2026-12-23, décidé le 11/12 avec tktoma : « plus rapide, plus d'électricité » et « gare 2 fois plus d'entrées / sorties »).
 *  - Locomotive Mk2 (BP_LocomotiveMk2, enfant de BP_Locomotive) : 240 km/h, 60 à 250 MW, traction et freins plus forts ;
 *  - les wagons du jeu acceptent 240 km/h (un train garde la vitesse de son véhicule le plus lent : avec une locomotive du jeu, rien ne change) ;
 *  - quais Mk2 (enfants des quais du jeu) : 2 entrées et 2 sorties de plus, dans le Blueprint ;
 *  - Gare Mk2 (enfant de Build_TrainStation) : tous les quais de la gare chargent et déchargent 2 fois plus vite.
 */
class PROJETFUSION_API FPFTrains
{
public:
	static const TCHAR* const LocomotiveClassPath;

	static void InstallHooks();

	/** Gare ou quai du mod, d'après le nom de sa classe (« GareMk2 », « QuaiFretMk2 », « QuaiFluideMk2 »). */
	static bool IsTrainBuilding(const FString& AssetName);
	static bool IsStationMk2(const AActor* Actor);
	static bool IsLocomotiveMk2(const AActor* Actor);

	/** Électricité de la locomotive Mk2 (modèle de la classe ou locomotive posée). */
	static void ApplyPower(AFGLocomotive* Locomotive);

	/** Vrai si le quai est dans une gare Mk2 : on suit les quais collés les uns aux autres, des deux côtés, jusqu'à une gare. */
	static bool IsUnderStationMk2(const AFGBuildableTrainPlatform* Platform);
};

/**
 * Carénage de la locomotive Mk2 : corps, turbines (vitesse selon celle du train), éclairs entre les bobines au-dessus de 100 km/h, couleurs
 * de la locomotive inversées comme sur les autres machines « laser » du mod. Purement visuel : jamais créé sur un serveur dédié.
 */
UCLASS()
class PROJETFUSION_API UPFLocomotiveFxComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFLocomotiveFxComponent();

	static void AttachTo(AFGLocomotive* Locomotive);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Build(AFGLocomotive* Locomotive);
	UStaticMeshComponent* AddPiece(const TCHAR* MeshName, const FString& ComponentName, const FTransform& InMeshSpace);
	void UpdateColors();
	void SetSound(bool bOn);

	TWeakObjectPtr<AFGLocomotive> Owner;
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	FTransform BoneInMesh = FTransform::Identity;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Rotors;
	UPROPERTY()
	TArray<TObjectPtr<UFXSystemComponent>> Arcs;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY()
	TObjectPtr<UAkAudioEvent> TurbineEvent;

	TArray<float> RotorDegPerSec;
	TArray<float> SwappedColors;       // les 6 valeurs (2 couleurs) que nous avons écrites en dernier
	float Spin = 0.f;
	float SinceColors = 1.f;
	bool bArcsOn = false;
	int32 SoundId = 0;
};
