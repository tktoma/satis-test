#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "Buildables/FGBuildableFactory.h"
#include "Space/PFSpaceBuildables.h"
#include "PFSpaceSubsystem.generated.h"

/** État d'une foreuse ou d'un extracteur laser (calculé par APFSpaceSubsystem). */
struct FPFLaserInfo
{
	/** Sorties : 1 + celles des modules rattachés. */
	int32 Outputs = 1;
	/** Débit à 100 % (objets/min ou m³/min). */
	float TargetRate = 0.f;
	/** Charge = débit / débit de référence du gisement (chaleur et électricité). */
	float Load = 0.f;
	/** Électricité à 100 % (MW), modules compris. */
	float PowerMW = 0.f;
	/** Foreuse posée sur de l'uranium : arrêtée. */
	bool bUranium = false;
};

/**
 * Bâtiments des paliers 10 et 11 (2026-12-12), sur le serveur, toutes les 0,5 s :
 *  - foreuse et extracteur laser : débit selon le nombre de sorties, électricité et chaleur selon le gisement ;
 *  - antimatière : pièges magnétiques sans courant, antimatière hors du circuit magnétique → explosion ;
 *  - catapulte orbitale : vol et chute des capsules (caisse et balise au hasard sur la carte).
 */
UCLASS()
class PROJETFUSION_API APFSpaceSubsystem : public AModSubsystem
{
	GENERATED_BODY()
public:
	APFSpaceSubsystem();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static APFSpaceSubsystem* Get(const UObject* WorldContext);

	/** Charge thermique d'une foreuse ou d'un extracteur laser ; -1 pour les autres machines. Thread de jeu. */
	static float GetLaserHeatLoad(const AFGBuildableFactory* Factory);
	/** État d'un laser (faux si ce n'en est pas un, ou pas encore calculé). Thread de jeu. */
	static bool GetLaserInfo(const AFGBuildableFactory* Factory, FPFLaserInfo& OutInfo);

	/** Ce qui peut recevoir de l'antimatière sans exploser : convoyeur magnétique, piège, machine. */
	static bool CanReceiveAntimatter(const AActor* Actor);

	/** Explosion d'antimatière : flash blanc, tous les joueurs meurent. Faux si une explosion vient d'avoir lieu. */
	bool TriggerAntimatterExplosion(const FString& Cause, bool bSoundAlreadyPlaying = false);
	/** Une capsule orbitale de cette catapulte retombe, à l'endroit marqué sur la carte depuis le tir. */
	void LandCapsule(class APFOrbitalCatapult* Launcher);
	/** Caisse du jeu d'une capsule retombée : contenu de OldCrate si elle est donnée, sinon butin tiré au hasard. Nul si la caisse du jeu est introuvable. */
	static class AFGCrate* SpawnCapsuleCrate(UWorld* World, const FVector& Where, const class AFGCrate* OldCrate);

private:
	void Update();
	void UpdateLasers();
	void UpdateTraps(float Dt);
	/** Accumulateurs (25/12) : tapis de sortie fermés à l'antimatière, production seulement avec un piège, remarque d'ADA sinon. */
	void UpdateAccumulators();
	/** Commence une recherche d'antimatière hors du circuit magnétique ; le parcours des bâtiments est étalé sur plusieurs images. */
	void ScanAntimatter();
	/** La suite de la recherche : quelques centaines de bâtiments, puis le reste à l'image suivante. */
	void ScanSlice();
	void ScanBuildable(AFGBuildable* Buildable);
	void UpdateCatapults();
	/** Point de chute au hasard, à CapsuleMinDistance du tir ou plus : la balise y est posée tout de suite (carte et boussole). */
	class APFLandedCapsule* MarkLanding(class APFOrbitalCatapult* Launcher, float FallIn);
	/** Message dans le chat, expéditeur « Projet Fusion ». */
	void Announce(const FString& Text, const FLinearColor& Color) const;

	FTimerHandle Timer;
	float ScanAccumulator = 0.f;
	/** Prochain bâtiment à regarder, du dernier au premier ; INDEX_NONE = pas de recherche en cours. */
	int32 ScanIndex = INDEX_NONE;
	int32 ScanPerFrame = 0;
	FString ScanCause;
	double StartTime = 0.0;
	double LastExplosionTime = -1.0e9;
	double LastJokeTime = -1.0e9;
	int32 NextJoke = 0;
	/** Accumulateurs sans piège déjà signalés. */
	TSet<TWeakObjectPtr<const AFGBuildableManufacturer>> WarnedAccumulators;
	TMap<TWeakObjectPtr<APFMagneticTrap>, float> UnpoweredSeconds;

	static TMap<TWeakObjectPtr<const AFGBuildableFactory>, FPFLaserInfo> LaserInfos;
};
