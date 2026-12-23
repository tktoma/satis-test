#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFMachineFx.generated.h"

class AFGBuildableFactory;
class UStaticMeshComponent;
class USceneComponent;
class UFXSystemComponent;
class UCurveFloat;
class UMaterialInstanceDynamic;

/** Hélice animée d'une machine (table générée PFMachineFxTable.inl). */
struct FPFFxRotorDef
{
	const TCHAR* Mesh;      // SM_<Nom>_Helice<k>, dans /ProjetFusion/Buildings/<Nom>/mesh/
	FVector Location;       // moyeu, repère du bâtiment
	FVector Axis;           // axe de rotation (Z local du maillage)
	float TurnsPerSecond;   // à 100 %
};

/** Piston animé (tige qui monte et descend), table générée PFMachineFxTable.inl. */
struct FPFFxPistonDef
{
	const TCHAR* Mesh;      // SM_<Nom>_Piston (partagé), dans /ProjetFusion/Buildings/<Nom>/mesh/
	FVector Location;       // pied de la tige au repos
	FVector Axis;           // sens de la course
	float Stroke;           // course en cm
	float StrokesPerSecond; // à 100 %
	float Phase;            // décalage en tours (0 à 1)
};

/** Effet du jeu (fumée, vapeur, flamme) posé sur une machine (table générée PFMachineFxTable.inl). */
struct FPFFxEffectDef
{
	const TCHAR* Kind;      // vapeur_tour, vapeur, fumee, flamme, fumee_torchere
	FVector Location;
	FVector Axis;           // direction de sortie (Z de l'effet)
	float Scale;
};

/**
 * Anneau de cardan (ou boule) qui tourne autour de son centre, éventuellement porté par un autre (table générée).
 * Au repos (angle 0) le maillage est exactement à sa place du modèle ; le C++ le ramène toujours à un tour entier avant de l'arrêter.
 */
struct FPFFxGyroDef
{
	const TCHAR* Mesh;      // SM_<Nom>_<Partie>, origine = centre de rotation
	int32 Parent;           // indice du cardan porteur dans la même table (-1 : bâtiment)
	FVector Location;       // centre, repère du bâtiment
	FVector Axis;           // axe, repère du porteur au repos (= celui du bâtiment)
	float TurnsPerSecond;   // vitesse maximale (au plus fort du cycle)
};

/**
 * Tige télescopique (fourreau + coulisse), table générée. Repos = modèle (posée vers la boule) ; quand la machine démarre,
 * la coulisse rentre de Retract cm puis le fourreau se redresse jusqu'à RaisedDeg degrés au-dessus de l'horizontale, dans son
 * plan vertical ; l'inverse à l'arrêt, une fois le cardan revenu au repos.
 */
struct FPFFxArmDef
{
	const TCHAR* SleeveMesh;  // fourreau, origine = charnière, le long de son X
	const TCHAR* SliderMesh;  // coulisse (avec le globe au bout), même origine au repos
	FVector Location;         // charnière, repère du bâtiment
	FVector RestDir;          // direction au repos
	float Retract;            // cm
	float RaisedDeg;          // angle levé
};

/** Voyant d'un anneau du tube de la catapulte (17/12) : maillage partagé allumé/éteint, disque le long de son X. */
struct FPFFxLightDef
{
	FVector Location;
	float Yaw;
};

/** Lame de l'iris de la bouche (17/12) : pivot, lacet fermée, lacet ajouté pour l'ouvrir. */
struct FPFFxBladeDef
{
	FVector Location;
	float Yaw;
	float OpenYaw;
};

/**
 * Lanceur de la catapulte orbitale (17/12, demande de tktoma) : la capsule monte dans le tube (les voyants s'allument à sa
 * hauteur), l'iris de la bouche s'ouvre, elle est éjectée jusqu'à disparaître ; pour les missions (recette qui rend la sonde),
 * elle revient sous parachute à la fin du cycle et redescend dans le tube. Tout se déduit de l'avancement du cycle.
 */
struct FPFFxLauncherDef
{
	const TCHAR* BallMesh;
	const TCHAR* ChuteMesh;     // origine au centre de la capsule
	const TCHAR* LightMesh;
	const TCHAR* BladeMesh;
	FVector Breech;             // capsule au repos au fond du tube
	float MouthZ;               // haut du tube
	float FlightZ;              // hauteur où elle disparaît
	float ChuteZ;               // hauteur où on la revoit sous parachute
	const FPFFxLightDef* Lights; int32 NumLights; int32 LightsPerLevel;
	const FPFFxBladeDef* Blades; int32 NumBlades;
};

/**
 * Lumière d'un chenillard (17/12, centrale à fusion) : maillage à part (glace le long de son X), position, lacet,
 * angle autour de la machine (sens de la vague), couleur, lueur de fond tant que la machine produit (0 à 1).
 */
struct FPFFxChaseLightDef
{
	const TCHAR* Mesh;
	FVector Location;
	float Yaw;
	float Angle;
	FLinearColor Color;
	float Base;
};

/** Chenillard : une vague de lumière fait le tour de la machine tant qu'elle produit (tours/s, longueur de la traîne en degrés). */
struct FPFFxChaseDef
{
	const FPFFxChaseLightDef* Lights; int32 NumLights;
	float TurnsPerSecond;
	float TailDeg;
};

/** Où en est le lanceur de la catapulte (lu par les sons, PFMachineSounds). */
enum class EPFLaunchPhase : uint8 { None, Rise, Flight, Away, Descent, Slide };
struct FPFLaunchState
{
	EPFLaunchPhase Phase = EPFLaunchPhase::None;
	float Share = 0.f;          // avancement de la montée (0 à 1)
	float RiseTime = 1.f;       // durée de la montée (s)
	float CapsuleZ = 0.f;       // cm, repère du bâtiment
	float TimeToReturn = 0.f;   // secondes avant le retour (missions)
};

struct FPFFxMachineDef
{
	const TCHAR* Name;      // <Nom> : classe Build_<Nom>_C
	const FPFFxRotorDef* Rotors; int32 NumRotors;
	const FPFFxEffectDef* Effects; int32 NumEffects;
	const FPFFxPistonDef* Pistons; int32 NumPistons;
	const FPFFxGyroDef* Gyros; int32 NumGyros;
	const FPFFxArmDef* Arms; int32 NumArms;
	const FPFFxLauncherDef* Launcher;
	const FPFFxChaseDef* Chase;
};

/**
 * Animations des machines du mod (2026-12-15, demande de tktoma : « s'il y a des ventilateurs ou des cheminées,
 * il doit y avoir des effets/animations quand la machine est en marche »).
 * Ajouté au BeginPlay de chaque machine de la table (hors serveur dédié) : crée les hélices (maillages à part,
 * importés dans le dossier mesh du bâtiment) et les effets du jeu, fait tourner les hélices selon le curseur
 * (0 à 250 %) et allume les effets tant que la machine produit. Visuel seulement, rien n'est sauvegardé.
 * 2026-12-16 (accumulateur) : arcs « arc_alim » allumés dès que la machine est branchée et alimentée ; cardans dont la
 * vitesse suit l'avancement du cycle (courbe de puissance de la machine, comme l'accélérateur de particules du jeu) et qui
 * reviennent à leur position de repos à l'arrêt ; tiges qui se relèvent au démarrage et se reposent à l'arrêt.
 */
UCLASS()
class PROJETFUSION_API UPFMachineFxComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFMachineFxComponent();
	/** Installe le hook du BeginPlay des machines (jeu seulement). */
	static void InstallHooks();
	/** Ajoute le composant à une machine si elle est dans la table. */
	static void AttachTo(AFGBuildableFactory* Machine);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ---- État des pièces, lu par les sons (PFMachineSounds, 2026-12-23) : chaque son suit la pièce qui le fait.
	/** « En marche » au sens des animations (cheminée : relâche du gaz ; piège : alimenté ; modules : leur machine tourne). */
	static bool IsRunning(const AFGBuildableFactory* Machine);

	/** Ligne <Nom> de la table générée (locomotive Mk2 : elle n'est pas une machine, PFTrains l'anime). */
	static const FPFFxMachineDef* FindDefByName(const FString& Name);
	/** Effet du jeu accroché à Root, créé éteint ; nullptr (et un avertissement) s'il est introuvable. */
	static UFXSystemComponent* SpawnEffect(USceneComponent* Root, const FPFFxEffectDef& E);
	/** Suivre l'avancement du cycle même sans pièce qui en dépend. */
	void TrackProgress() { bTrackProgress = true; SetComponentTickEnabled(true); }
	float GetCycleProgress() const { return LocalProgress; }
	bool IsPowered() const { return bPoweredOn; }
	bool HasPistons() const { return Pistons.Num() > 0; }
	float GetPumpPhase() const { return PumpPhase; }
	float GetArmPosition() const { return ArmPos; }
	float GetGyroAngle(int32 Index) const { return GyroAngle.IsValidIndex(Index) ? GyroAngle[Index] : 0.f; }
	float GetGyroSpeed(int32 Index) const { return GyroSpeed.IsValidIndex(Index) ? GyroSpeed[Index] : 0.f; }
	/** Part de la vitesse maximale (0 à 1). */
	float GetGyroShare(int32 Index) const;
	const FPFLaunchState& GetLaunchState() const { return LaunchState; }
	float GetChaseHead() const { return ChaseHead; }
	float GetChaseTurnsPerSecond() const { return ChaseDef ? ChaseDef->TurnsPerSecond : 0.f; }
	bool GetCapsuleLocation(FVector& OutLocation) const;
	bool GetPistonLocation(int32 Index, FVector& OutLocation) const;

private:
	void Build(AFGBuildableFactory* Machine, const FPFFxMachineDef& Def);
	void SetEffectsActive(bool bActive);
	void SetPoweredEffectsActive(bool bActive);
	/** Avancement du cycle (0 à 1), estimé entre deux mises à jour (chez les autres joueurs, il n'est répliqué qu'avec l'interface ouverte). */
	float UpdateProgress(const AFGBuildableFactory* Machine, bool bRunning, float DeltaTime);
	void TickGyrosAndArms(const AFGBuildableFactory* Machine, bool bRunning, float DeltaTime);
	void ApplyArms();
	void TickLauncher(const AFGBuildableFactory* Machine, bool bRunning, float DeltaTime);
	void SetChargeEffectsActive(bool bActive);
	void TickChase(bool bRunning, float DeltaTime);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Rotors;
	TArray<float> RotorDegPerSec;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UFXSystemComponent>> Effects;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Pistons;
	TArray<FPFFxPistonDef> PistonDefs;
	float PumpPhase = 0.f;      // tours de pompe accumulés (pistons)

	// Arcs allumés tant que la machine est branchée (pas forcément en marche).
	UPROPERTY(Transient)
	TArray<TObjectPtr<UFXSystemComponent>> PoweredEffects;
	bool bPoweredOn = false;
	float UnpoweredTime = 0.f;

	// Cardans (même indice que la table ; nullptr si le maillage manque).
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Gyros;
	TArray<FPFFxGyroDef> GyroDefs;
	TArray<float> GyroAngle;    // degrés, 0 à 360
	TArray<float> GyroSpeed;    // degrés/s
	TArray<float> GyroRemain;   // freinage : degrés restants jusqu'au tour entier (< 0 : pas en freinage)
	bool bGyrosAtRest = true;
	UPROPERTY(Transient)
	TObjectPtr<UCurveFloat> PowerCurve;
	float CurveMin = 0.f, CurveMax = 1.f;
	float LocalProgress = 0.f;
	float LastRealProgress = -1.f;

	// Tiges.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ArmSleeves;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ArmSliders;
	TArray<FPFFxArmDef> ArmDefs;
	float ArmPos = 0.f;         // 0 : posées (modèle), 1 : levées
	float AppliedArmPos = -1.f;

	// Lanceur (catapulte).
	const FPFFxLauncherDef* LauncherDef = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Ball;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Chute;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LaunchLights;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> IrisBlades;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UFXSystemComponent>> ChargeEffects;
	TArray<bool> LightOn;
	bool bChargeOn = false;
	float AppliedIris = -1.f;
	float LauncherClock = 0.f;  // secondes (clignotements, balancement, rotation de la capsule)
	float StoppedTime = 0.f;

	// Chenillard (centrale à fusion).
	const FPFFxChaseDef* ChaseDef = nullptr;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ChaseLights;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ChaseMaterials;   // nullptr : matériau du mod absent → allumé / éteint
	TArray<float> ChaseLevel;   // intensité affichée (0 à 1)
	float ChaseHead = 0.f;      // degrés, tête de la vague
	float ChaseIdle = 10.f;

	FPFLaunchState LaunchState;
	bool bTrackProgress = false;
	float EffectDelay = 0.f;    // secondes entre la mise en route et les rayons / la flamme : le temps du son de charge (23/12)
	float EffectClock = 0.f;

	TWeakObjectPtr<AFGBuildableFactory> Owner;
	float Spin = 0.f;           // 0 à 2,5 : part de la vitesse nominale des hélices
	float IdleTime = 10.f;      // secondes sans production (les effets s'éteignent après 1 s ; 10 : machine posée à l'arrêt)
	bool bEffectsOn = false;
};
