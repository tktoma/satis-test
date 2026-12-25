#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Trains/PFTrainWheels.h"
#include "PFWagonMk2.generated.h"

class AFGFreightWagon;
class UAudioComponent;
class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** Ce que fait une pièce du wagon (table générée PFWagonMk2Table.inl). Os : suit simplement son os du jeu ; Roue : suit son bogie et tourne (PFTrainWheels.h). */
enum class EPFWagonRole : uint8 { Os, Roue, Conteneur, Citerne, Niveau, Verrou, Volet, Volant, Barre, Prises };

struct FPFWagonPieceDef
{
	const TCHAR* Mesh;          // chemin sous /ProjetFusion/Buildings/ : les bogies, roues et attelages sont ceux de la locomotive Mk2
	const TCHAR* Bone;          // « body » (châssis), « conteneur » (suit le conteneur du jeu) ou os suivi
	EPFWagonRole Role;
	FVector Location;           // repère du maillage SK_Freight_Wagon
	FVector AxisX;
	FVector AxisZ;
	float Value;                // longueur (niveau), rang (lumière), sens de rotation, côté
};

/**
 * Wagon de fret Mk2 (2026-12-24, tktoma : « wagons Mk2 dans le style de la locomotive »). Même principe que la locomotive Mk2 : le maillage du
 * jeu est caché mais continue de bouger, nos pièces suivent ses os et son conteneur (chargement à quai, déraillement). En plus :
 *  - conteneur ou citerne selon le chargement, comme le jeu ; lumières du toit et tubes de la citerne = remplissage réel ;
 *  - six griffes qui tiennent le conteneur, et le lâchent quand le train est à quai ;
 *  - aérofreins des têtes au freinage, volants de stabilisation qui tournent avec la vitesse.
 * Purement visuel et sonore : jamais créé sur un serveur dédié.
 */
UCLASS()
class PROJETFUSION_API UPFWagonFxComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPFWagonFxComponent();

	static void AttachTo(AFGFreightWagon* Wagon);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPiece
	{
		const FPFWagonPieceDef* Def = nullptr;
		FTransform Rest;
		bool bShown = true;
	};

	void Build(AFGFreightWagon* Wagon);
	UStaticMeshComponent* AddPiece(const TCHAR* MeshPath, const FString& ComponentName, USceneComponent* Parent, FName Socket, const FTransform& Relative);
	void ApplyPaint(UStaticMeshComponent* Piece) const;
	void UpdateColors();
	void UpdateFill(const AFGFreightWagon* Wagon);
	void UpdatePieces(float DeltaTime);
	void UpdateSounds(float DeltaTime);
	/** À quai (24/12, tktoma : « n'oublie pas l'interaction avec les gares ») : la grue du quai porte notre conteneur, pas celui du jeu. */
	void UpdateCrane(const AFGFreightWagon* Wagon, bool bDocked);
	void MoveCraneLoad();
	void ReleaseCrane();
	void PlayOnce(int32 Index, float Gain = 1.f, float PitchFactor = 1.f);

	TWeakObjectPtr<AFGFreightWagon> Owner;
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	/** Conteneur du jeu : caché, mais c'est lui qui se montre, se cache et tombe. */
	TWeakObjectPtr<UStaticMeshComponent> Cargo;

	UPROPERTY()
	TObjectPtr<USceneComponent> Chassis;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> AllMeshes;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PieceMeshes;      // même ordre que Pieces
	/** Conteneur au bout de la grue du quai où le wagon est arrêté : [0] objets, [1] fluide. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CraneLoads[2];
	/** Crochets de levage tenus par la grue (25/12) : à part, car ils ne se resserrent pas avec le conteneur. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CraneHooks[2];
	TWeakObjectPtr<UStaticMeshComponent> CraneCargo;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;
	UPROPERTY()
	TObjectPtr<UAudioComponent> RollVoice;
	TArray<FPiece> Pieces;
	FPFTrainWheels Wheels;
	TArray<float> Colors;

	FVector LastPlace = FVector::ZeroVector;
	float Distance = 0.f;
	float SpeedKmH = 0.f;
	float Braking = 0.f;
	float Flaps = 0.f;              // degrés
	float Grip = 1.f;               // 1 = griffes fermées
	float Spin = 0.f;               // tours par seconde
	float SpinAngle = 0.f;
	float Fill = 0.f;               // 0 à 1
	float ShownFill = 0.f;
	float TankFill[4] = {};         // chaque cuve, 0 à 1
	float ShownTank[4] = {};
	float RollLevel = 0.f;
	float Age = 0.f;
	float SlowTimer = 1.f;
	float LastRange = 1.e9f;
	float PassTimer = 0.f;
	int32 CraneCount = 0;
	bool bCargo = false;
	bool bLiquid = false;
	bool bGripWanted = true;
	bool bFlapsOut = false;
	bool bSounds = false;
};
