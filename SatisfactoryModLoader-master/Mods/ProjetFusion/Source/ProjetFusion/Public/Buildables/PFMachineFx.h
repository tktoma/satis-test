#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PFMachineFx.generated.h"

class AFGBuildableFactory;
class UStaticMeshComponent;
class UFXSystemComponent;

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

struct FPFFxMachineDef
{
	const TCHAR* Name;      // <Nom> : classe Build_<Nom>_C
	const FPFFxRotorDef* Rotors; int32 NumRotors;
	const FPFFxEffectDef* Effects; int32 NumEffects;
	const FPFFxPistonDef* Pistons; int32 NumPistons;
};

/**
 * Animations des machines du mod (2026-12-15, demande de tktoma : « s'il y a des ventilateurs ou des cheminées,
 * il doit y avoir des effets/animations quand la machine est en marche »).
 * Ajouté au BeginPlay de chaque machine de la table (hors serveur dédié) : crée les hélices (maillages à part,
 * importés dans le dossier mesh du bâtiment) et les effets du jeu, fait tourner les hélices selon le curseur
 * (0 à 250 %) et allume les effets tant que la machine produit. Visuel seulement, rien n'est sauvegardé.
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

private:
	void Build(AFGBuildableFactory* Machine, const FPFFxMachineDef& Def);
	void SetEffectsActive(bool bActive);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Rotors;
	TArray<float> RotorDegPerSec;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UFXSystemComponent>> Effects;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Pistons;
	TArray<FPFFxPistonDef> PistonDefs;
	float PumpPhase = 0.f;      // tours de pompe accumulés (pistons)

	TWeakObjectPtr<AFGBuildableFactory> Owner;
	float Spin = 0.f;           // 0 à 2,5 : part de la vitesse nominale des hélices
	float IdleTime = 0.f;       // secondes sans production (les effets s'éteignent après 1 s)
	bool bEffectsOn = false;
};
