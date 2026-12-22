#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFMachineSignals.generated.h"

class AFGBuildableFactory;
class UAkAudioEvent;
class UFGProductionIndicatorInstanceComponent;
class UMaterialInstanceDynamic;
class USpotLightComponent;
enum class EProductionStatus : uint8;

/** Voyant et sons d'une machine du mod (table générée PFMachineSignalsTable.inl). */
struct FPFMachineSignalsDef
{
	const TCHAR* Name;          // <Nom> : classe Build_<Nom>_C
	bool bHasLight;
	FVector LightLocation;      // plaque du voyant contre la paroi, repère du bâtiment
	float LightYaw;
	FVector SoundLocation;
	const TCHAR* Loops[2];      // sons continus du jeu (chemin après /Game/WwiseAudio/Events/Buildable/Factory/), nullptr : rien
};

/**
 * Voyant d'état et sons des machines du mod (2026-12-22, revue des modèles : 19 machines sur 21 n'en avaient pas).
 * Voyant : celui des machines du jeu (BP_ProductionIndicatorInstanced), vert en marche, jaune en attente, rouge sans courant ou en panne.
 * Sons : boucles Wwise du jeu, lancées seulement quand le joueur est proche et que la machine tourne, coupées en fondu à l'arrêt.
 * Visuel et sonore seulement : rien n'est sauvegardé ni répliqué, pas créé sur un serveur dédié.
 */
UCLASS()
class PROJETFUSION_API UPFMachineSignalsComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFMachineSignalsComponent();
	/** Ajoute le composant à une machine si elle est dans la table (appelé par le hook de PFMachineFx). */
	static void AttachTo(AFGBuildableFactory* Machine);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Build(AFGBuildableFactory* Machine, const FPFMachineSignalsDef& Def);
	EProductionStatus ComputeStatus(const AFGBuildableFactory* Machine) const;
	void StartSounds();
	void StopSounds();
	/** Gyrophare et alarme du piège magnétique (22/12) : tournent dès que le piège, qui avait du courant, n'en a plus. */
	void BuildBeacon(AFGBuildableFactory* Machine);
	void TickBeacon(float DeltaTime);
	void StopAlarm();

	UPROPERTY(Transient)
	TObjectPtr<UFGProductionIndicatorInstanceComponent> Light;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> SoundPoint;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAkAudioEvent>> Loops;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Beacon;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BeaconMaterials;   // verre, faisceaux
	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> BeaconLight;
	UPROPERTY(Transient)
	TObjectPtr<UAkAudioEvent> AlarmEvent;
	TArray<int32> PlayingIds;
	int32 AlarmId = 0;
	float BeaconAngle = 0.f;
	float BeaconSeconds = -1.f;     // secondes depuis la coupure, négatif : pas de coupure
	float SinceCheck = 0.f;
	bool bHadPower = false;
	int32 LastStatus = -1;
	bool bPlaying = false;
	TWeakObjectPtr<AFGBuildableFactory> Owner;
};
