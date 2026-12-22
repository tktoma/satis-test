#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFMachineSignals.generated.h"

class AFGBuildableFactory;
class UAkAudioEvent;
class UFGProductionIndicatorInstanceComponent;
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

	UPROPERTY(Transient)
	TObjectPtr<UFGProductionIndicatorInstanceComponent> Light;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> SoundPoint;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAkAudioEvent>> Loops;
	TArray<int32> PlayingIds;
	int32 LastStatus = -1;
	bool bPlaying = false;
	TWeakObjectPtr<AFGBuildableFactory> Owner;
};
