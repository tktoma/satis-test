#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Trains/PFTrainWheels.h"
#include "PFLocoMk2.generated.h"

class AFGHologram;
class AFGLocomotive;
class UAudioComponent;
class UFGLocomotiveMovementComponent;
class UFXSystemComponent;
class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** Ce que fait une pièce (table générée PFLocoMk2Table.inl). Os : suit simplement son os du jeu ; Roue : suit son bogie et tourne (PFTrainWheels.h). */
enum class EPFLocoRole : uint8 { Os, Roue, Volet, Moteur, Turbine, TurbineToit, Aileron, Barre };

struct FPFLocoPieceDef
{
	const TCHAR* Mesh;
	const TCHAR* Bone;          // os du jeu suivi ou lu
	EPFLocoRole Role;
	FVector Location;           // repère du maillage SK_Locomotive
	FVector AxisX;
	FVector AxisZ;
	float Value;                // course de sortie (cm), sens de rotation, rang de la lumière
};

/**
 * Locomotive Mk2, version 2 (2026-12-23, tktoma : « un vrai redesign… en reprenant le fonctionnement de base »). Le maillage du jeu est caché
 * mais toujours animé : nos pièces suivent ses os (démarrage, marche, freinage, arrêt, mise sous tension) et on ajoute ce que demande 240 km/h :
 *  - caisse qui se cabre à la traction, plonge au freinage, s'incline dans les courbes et s'abaisse à grande vitesse ;
 *  - aérofreins deux fois plus ouverts à pleine vitesse, ailerons sortis au-dessus de 120 km/h, blocs moteurs rentrés en croisière ;
 *  - lumières de charge du toit (balayage au repos, course à la vitesse du train, charge au départ, retour au freinage) et arcs électriques ;
 *  - sons (SW_LocomotiveMk2_*), qui remplacent le bruit de moteur du jeu ; les rails, les freins des roues et le klaxon du jeu restent.
 * Purement visuel et sonore : jamais créé sur un serveur dédié.
 */
UCLASS()
class PROJETFUSION_API UPFLocomotiveFxComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFLocomotiveFxComponent();

	static void AttachTo(AFGLocomotive* Locomotive);
	/** Aperçu avant la pose : cache le maillage de la locomotive du jeu, le nôtre (composant Carenage du Blueprint) reste. */
	static void InstallHologramHook();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPiece
	{
		const FPFLocoPieceDef* Def = nullptr;
		FTransform Rest;                // place au repos dans le repère du maillage
		FTransform BoneRest;            // os lu, par rapport à la caisse, pose de référence
		float Angle = 0.f;              // turbines
		bool bShown = true;
	};

	void Build(AFGLocomotive* Locomotive);
	UStaticMeshComponent* AddPiece(const TCHAR* MeshName, const FString& ComponentName, USceneComponent* Parent, FName Socket, const FTransform& Relative);
	void ApplyPaint(UStaticMeshComponent* Piece) const;
	void UpdateColors();
	void UpdateState(const AFGLocomotive* Locomotive, const UFGLocomotiveMovementComponent* Move, float DeltaTime);
	void UpdateChassis(float DeltaTime);
	void UpdatePieces(float DeltaTime);
	void UpdateLights(float DeltaTime);
	void UpdateArcs();
	void UpdateSounds(float DeltaTime);
	void MuteGameEngine(const AFGLocomotive* Locomotive);
	void PlayOnce(int32 Index, float Gain = 1.f, float PitchFactor = 1.f);
	void StopAllLoops(float FadeSeconds);

	TWeakObjectPtr<AFGLocomotive> Owner;
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	FTransform BoneInMesh = FTransform::Identity;

	UPROPERTY()
	TObjectPtr<USceneComponent> Chassis;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> AllMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PieceMeshes;      // même ordre que Pieces
	UPROPERTY()
	TArray<TObjectPtr<UFXSystemComponent>> DriveArcs;
	UPROPERTY()
	TArray<TObjectPtr<UFXSystemComponent>> BrakeArcs;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> Loops;
	TArray<FPiece> Pieces;
	FPFTrainWheels Wheels;
	TArray<float> LoopLevel;
	TArray<float> Colors;           // ce que nous avons copié en dernier

	// État, lissé.
	float Distance = 0.f;           // cm, jusqu'à la caméra
	float SignedSpeed = 0.f;        // cm/s
	float SpeedKmH = 0.f;
	float SpeedRatio = 0.f;         // 0 à 1 (240 km/h)
	float Acceleration = 0.f;       // cm/s², dans le sens de l'avant de la locomotive
	float Throttle = 0.f;
	float Braking = 0.f;
	float Power = 0.f;
	float LateralG = 0.f;
	float LastYaw = 0.f;
	float StartClock = 100.f;       // secondes depuis le départ
	float StopClock = 100.f;
	float StandStill = 0.f;
	float Age = 0.f;
	bool bPowered = false;
	/** Relevé « roule sans courant » (25/12) : une ligne de log toutes les 5 s, avec le nombre de coupures et de retours du courant. */
	float ReportTimer = 0.f;
	int32 PowerFlips = 0;
	bool bWasMoving = false;
	bool bBraking = false;

	// Mouvements ajoutés.
	float Pitch = 0.f, PitchSpeed = 0.f, Roll = 0.f, Heave = 0.f;
	float Fins = 0.f;
	bool bFinsOut = false;
	float FlapOpen = 0.f;
	bool bFlapsOut = false;
	float Spin = 0.f;
	float LightPhase = 0.f;
	bool bDriveArcs = false;
	bool bBrakeArcs = false;

	float SlowTimer = 1.f;
	float DetailTimer = 6.f;
	float LastRange = 1.e9f;
	float PassTimer = 0.f;
	bool bSounds = false;
	bool bGameMuted = false;
};
