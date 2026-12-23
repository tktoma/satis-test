#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "PFMagneticBeltSubsystem.generated.h"

class AFGBuildableConveyorBelt;
class UAudioComponent;
class UNiagaraComponent;
class UNiagaraSystem;

/**
 * Convoyeur magnétique (2026-12-21, tktoma : « créer un champ magnétique d'électricité puis mettre des dégâts si le joueur
 * va dessus, plus repousser le joueur »). Sous-système local (serveur et chaque client) :
 *  - serveur : un joueur qui monte sur un convoyeur magnétique prend des dégâts (PFBalance::MagBeltDamage) et est
 *    projeté hors du tapis, sur le côté et vers le haut (au plus un coup toutes les MagBeltHitInterval secondes) ;
 *  - chaque joueur : arcs électriques (électricité de l'accélérateur du jeu) qui crépitent entre les rails des
 *    convoyeurs magnétiques proches (MagBeltArcRange), déplacés au hasard plusieurs fois par seconde.
 * Le champ lumineux fixe est dans le maillage du tapis (emplacement de matériau « ChampMagnetique »).
 */
UCLASS()
class PROJETFUSION_API APFMagneticBeltSubsystem : public AModSubsystem
{
	GENERATED_BODY()
public:
	APFMagneticBeltSubsystem();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Vrai pour un tapis Build_ConvoyeurMagnetique. */
	static bool IsMagneticBelt(const AActor* Actor);

private:
	/** Liste des convoyeurs magnétiques posés (relue toutes les 3 s). */
	void RefreshBelts();
	/** Pieds du joueur sur un convoyeur magnétique ? Point du tracé le plus proche et côté vers lequel repousser. */
	bool FindContact(const FVector& Feet, FVector& OutPoint, FVector& OutSide) const;
	void UpdateContacts();
	void UpdateArcs();
	void HideArcs();
	/** Sons du convoyeur (23/12), joueur local : lit magnétique le plus proche, arcs au hasard, décharge quand il monte dessus. */
	void UpdateSounds(float DeltaSeconds);
	void StopSounds();

	TArray<TWeakObjectPtr<AFGBuildableConveyorBelt>> Belts;
	TMap<TWeakObjectPtr<AActor>, double> LastHit;
	UPROPERTY()
	TArray<TObjectPtr<UNiagaraComponent>> Arcs;
	UPROPERTY()
	TObjectPtr<UNiagaraSystem> ArcSystem;
	UPROPERTY()
	TObjectPtr<UAudioComponent> BedVoice;
	TArray<FVector> ArcPoints;       // arcs visibles du moment
	float BedLevel = 0.f;
	float ArcSoundTimer = 1.f;
	double LastShock = -10.0;
	float RefreshTimer = 0.f;
	float ArcTimer = 0.f;
};
