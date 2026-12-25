#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "Space/PFArcheRig.h"
#include "PFArcheSubsystem.generated.h"

class AFGProjectAssembly;

/** Aperçu demandé dans le chat (/pf_arche), sans toucher aux phases. */
enum class EPFArcheApercu : uint8 { Aucun, Montage, Depart, Faille };

/**
 * Phase 6 en jeu (2026-12-22) : fait vivre la structure de l'Arche autour de Project Assembly. Sous-système local
 * (partie solo, hôte et chaque client) :
 *  - pendant la phase 6, chaque pièce livrée à l'ascenseur fait avancer le montage (coques = colonne et anneaux,
 *    propulseurs = pylônes, moteurs = antennes laser, cœur = énergie) ; après la livraison, structure complète ;
 *  - au lancement, tout est calé sur le temps de la séquence du jeu (Sequence_PA_Launch), qui n'est pas modifiée.
 */
UCLASS()
class PROJETFUSION_API APFArcheSubsystem : public AModSubsystem
{
	GENERATED_BODY()
public:
	APFArcheSubsystem();
	static APFArcheSubsystem* Trouver(const UObject* Contexte);
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Lance ou arrête un aperçu ; faux si Project Assembly ou les modèles manquent. */
	bool LancerApercu(EPFArcheApercu Mode);
	/** Style d'ouverture de la faille (PFArcheOuverture.h), pour les aperçus et pour le vrai lancement, jusqu'à la fin de la partie. */
	void SetOuverture(int32 Style) { Ouverture = FMath::Clamp(Style, 0, FPFArcheOuverture::NbStyles); }
	int32 GetOuverture() const { return Ouverture; }
	/** Aperçu de l'ouverture seule ; vrai pour enchaîner tous les styles. */
	bool LancerOuverture(bool bTous) { bToutesOuvertures = bTous; return LancerApercu(EPFArcheApercu::Faille); }
	void SetLumiere(float Valeur) { Lumiere = FMath::Clamp(Valeur, 0.f, 50.f); }
	float GetLumiere() const { return Lumiere; }
	/** État en clair (chat et log). */
	TArray<FString> Decrire() const;
	/** Position de la faille dans le monde, si la structure existe. */
	bool GetFaille(FVector& OutPosition) const;

private:
	void ChercheAssembly();
	/** Temps de la séquence de lancement du jeu, ou -1. */
	float TempsLancement();
	/** Un ascenseur spatial est posé (et pas en train d'être démonté). */
	bool AscenseurEnPlace() const;
	/** Project Assembly va se placer au-dessus d'un ascenseur reposé ailleurs. */
	bool EnDeplacement() const;
	bool AssureRig();
	void RetireRig();

	TWeakObjectPtr<AFGProjectAssembly> Assembly;
	UPROPERTY() TObjectPtr<APFArcheRig> Rig;
	EPFArcheApercu Apercu = EPFArcheApercu::Aucun;
	float ApercuTemps = 0.f;
	float Montage[4] = { 0.f, 0.f, 0.f, 0.f };
	float Cible[4] = { 0.f, 0.f, 0.f, 0.f };
	/** Ce qui est montré : suit Montage, mais ne saute jamais (fin d'aperçu ou de lancement : l'Arche se démonte au lieu de disparaître). */
	float Affiche[4] = { 0.f, 0.f, 0.f, 0.f };
	float Deploye = 1.f;            // colonne entre l'ascenseur et l'Arche
	bool bAscenseur = true;
	float Lumiere = 1.f;
	int32 Ouverture = 1;
	bool bToutesOuvertures = false;
	float Minuterie = 0.f;
	float DernierLancement = -1.f;
	bool bPremierReleve = true;     // au chargement : pas d'animation de montage, état direct
	bool bPartieFinie = false;
	bool bVaisseauParti = false;
	bool bModelesAbsents = false;
};
