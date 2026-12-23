#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFMachineSounds.generated.h"

class AFGBuildableFactory;
class UAudioComponent;
class USoundWave;
class UPFMachineFxComponent;

/** Genre d'un son de machine (table générée PFMachineSoundsTable.inl). */
enum class EPFSoundKind : uint8 { Fond, Depart, Arret, Mouvement, Detail, Evenement };
/** Ce qui lance un son ponctuel : au hasard entre A et B secondes, toutes les A s (première fois à B s), A s avant la fin du cycle de
 *  production, au bout de course d'un piston (A coups/s, B s d'avance, phases PhaseA et PhaseB) ; Aucun : lancé par le déroulé de la machine. */
enum class EPFSoundTrigger : uint8 { Aucun, Hasard, Periode, FinDeCycle, Piston };
/** Ce qui règle le volume et la hauteur d'un fond : la marche de la machine, la vitesse d'un chariot, ou le déroulé de la machine. */
enum class EPFSoundFollow : uint8 { Marche, Chariot, AlaMain };
/** D'où vient le son : place fixe, capsule de la catapulte, pièce mobile (piston de la table des animations). */
enum class EPFSoundPlace : uint8 { Fixe, Capsule, Piston0, Piston2 };

struct FPFMachineSoundDef
{
	EPFSoundKind Kind;
	int32 Variants;
	bool bLooped;
	EPFSoundTrigger Trigger;
	float A;
	float B;
	float PhaseA;
	float PhaseB;
	EPFSoundFollow Follow;
	float CartRate;             // allers-retours par seconde du chariot
	EPFSoundPlace Place;
	FVector Location;           // repère du bâtiment
	float Range;                // cm : on ne l'entend plus au-delà
};

struct FPFMachineSoundSetDef
{
	const TCHAR* Name;          // <Nom> : classe Build_<Nom>_C, sons /ProjetFusion/Sounds/<Nom>/SW_<Nom>_<NN>[_<variante>]
	const FPFMachineSoundDef* Sounds;
	int32 NumSounds;
};

/** Sons du mod (importés par Outils/pf_sons.py) : chargement, volume (réglages du jeu × /pf_son), lecture à un endroit. Jeu local seulement. */
struct PROJETFUSION_API FPFSoundBank
{
	/** Vrai si tous les sons de cette machine sont importés. */
	static bool HasSounds(const TCHAR* Name);
	static const FPFMachineSoundSetDef* FindSet(const TCHAR* Name);
	/** Index : numéro du son (1 = premier de la table). Variant < 0 : au hasard. */
	static USoundWave* GetWave(const TCHAR* Name, int32 Index, int32 Variant = -1);
	/** Volume général × effets × usine des options du jeu × réglage du mod. */
	static float GetVolume();
	static float GetUserPercent();
	static void SetUserPercent(float Percent);
	/** Joue un son à un endroit ; un fond joue en boucle jusqu'à ce qu'on l'arrête. nullptr si le son manque. */
	static UAudioComponent* PlayAt(UWorld* World, const TCHAR* Name, int32 Index, const FVector& Location, float Gain = 1.f, float Pitch = 1.f, float StartTime = 0.f, int32 Variant = -1);
	/** Même chose sans place dans le monde (l'Arche, à 23 km d'altitude) : entendu pareil partout. */
	static UAudioComponent* Play2D(UWorld* World, const TCHAR* Name, int32 Index, float Gain = 1.f, float Pitch = 1.f, float StartTime = 0.f, int32 Variant = -1);
	/** Arrêt en fondu ; le composant se détruit tout seul. */
	static void Release(UAudioComponent* Voice, float FadeSeconds);
};

/**
 * Sons des machines du mod (2026-12-23, validés un par un par tktoma sur la page d'écoute) : faits à partir des sons du jeu, chacun vient
 * d'une pièce visible et suit son mouvement (PFMachineFx). Sons Unreal (pas Wwise) : volume lié aux options audio du jeu.
 * Seules les machines les plus proches du joueur jouent (MaxMachines). Une machine déjà en marche quand on arrive (ou au chargement) n'a
 * pas de son de démarrage : ses fonds montent en douceur. Rien n'est sauvegardé ni répliqué, rien sur un serveur dédié.
 */
UCLASS()
class PROJETFUSION_API UPFMachineSoundComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFMachineSoundComponent();
	/** Ajoute le composant à une machine si ses sons sont importés (appelé par le hook de PFMachineFx, après les animations). */
	static void AttachTo(AFGBuildableFactory* Machine);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EMachineLogic : uint8 { Generique, Accumulateur, Centrale, Catapulte, Piege };

	static void RefreshActive(UWorld* World);
	bool IsMachineOn(const AFGBuildableFactory* Machine) const;
	FVector PlaceOf(int32 Index) const;
	void SetLoop(int32 Index, float Gain, float Pitch = 1.f);
	void UpdateLoops(float DeltaTime);
	void StopLoops(float FadeSeconds);
	UAudioComponent* PlayOne(int32 Index, float Gain = 1.f, float Pitch = 1.f, int32 Variant = -1);
	int32 FindKind(EPFSoundKind Kind) const;
	void ResetTriggers();
	void TickTriggers(const AFGBuildableFactory* Machine, float DeltaTime);
	void TickGeneric(const AFGBuildableFactory* Machine, float DeltaTime);
	void TickAccumulator(const AFGBuildableFactory* Machine, float DeltaTime);
	void TickReactor(const AFGBuildableFactory* Machine, float DeltaTime);
	void TickCatapult(const AFGBuildableFactory* Machine, float DeltaTime);
	void TickTrap(const AFGBuildableFactory* Machine, float DeltaTime);

	const FPFMachineSoundSetDef* Set = nullptr;
	EMachineLogic Logic = EMachineLogic::Generique;
	TWeakObjectPtr<AFGBuildableFactory> Owner;
	TWeakObjectPtr<UPFMachineFxComponent> Fx;

	// Fonds : un par son de la table (vide pour les autres).
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Loops;
	TArray<float> LoopTarget;
	TArray<float> LoopLevel;
	TArray<float> LoopPitch;
	/** Son de démarrage en cours (coupé si la machine s'arrête avant la fin), explosion annoncée du piège. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> StartVoice;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> DoomVoice;

	TArray<float> TriggerTimer;
	float MaxRange = 0.f;           // cm : portée du son qui porte le plus loin
	float LoopRange = 0.f;          // cm : portée des fonds
	float Age = 0.f;                // secondes depuis la pose ou le chargement
	float Quiet = 0.f;              // secondes d'écoute depuis que la machine est à portée
	bool bActive = false;
	bool bMuteInherited = false;    // la machine du jeu dont elle hérite a ses propres sons
	float MuteTimer = 0.f;
	bool bAllowed = false;          // parmi les machines les plus proches (RefreshActive)
	bool bRun = false;
	float IdleTime = 10.f;
	float RunClock = 100.f;         // secondes depuis la mise en route
	float StopClock = 100.f;
	float StartLength = 0.f;
	float Spin = 0.f;               // même loi que les hélices, pour les machines qui n'en ont pas
	float Phase = 0.f;
	float LastPhase = 0.f;
	float LastProgress = 0.f;

	// Déroulés particuliers.
	float LastArm = 0.f;
	bool RingArmed[2] = { true, true };
	float ArcTimer = 2.f;
	bool bWasLit = false;
	int32 LastLights = 0;
	int32 LastMagnets = 0;
	float LastWave = 0.f;
	int32 LastLaunchPhase = 0;
	int32 LastRing = 0;
	bool bIrisPlayed = false;
	int32 LastStored = 0;
	float CaptureTimer = 0.f;
	float AlarmTime = -1.f;
};
