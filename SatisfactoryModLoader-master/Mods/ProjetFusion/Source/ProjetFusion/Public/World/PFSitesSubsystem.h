#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "Resources/FGResourceNode.h"
#include "PFSitesSubsystem.generated.h"

/** Type de site posé par le mod. */
enum class EPFSiteKind : uint8
{
	Lithium,
	TerresRares,
	Helium
};

/** Hauteur « inconnue » : le site est posé sur le premier sol trouvé à sa verticale, dès que le terrain est chargé. */
constexpr float PFSiteAutoZ = 1.0e7f;

struct FPFSite
{
	EPFSiteKind Kind = EPFSiteKind::Lithium;
	FVector Location = FVector::ZeroVector;
	EResourcePurity Purity = RP_Normal;
};

/**
 * Un endroit où marcher près d'un gisement (cm) : sol naturel presque plat, hors de l'eau, à moins de 30 m de hauteur du gisement et en vue
 * de lui. Donc jamais sous le terrain, sur une falaise ni sur un toit. « Preferred » est essayé en premier.
 * Faux si le terrain n'est pas chargé, ou si rien ne convient.
 */
namespace PFGround
{
	bool FindOpenSpot(UWorld* World, const FVector& Anchor, const FVector& Preferred, FVector& OutPoint);
}

/**
 * Pose les gisements de lithium, le gisement unique de terres rares et les sources d'hélium.
 * Deux sources de positions :
 *  1. la liste intégrée au mod (PFSites.cpp), distribuée à tous les joueurs ;
 *  2. les sites ajoutés en jeu avec /pf_ajouter, mémorisés dans la config locale.
 * Les gisements déjà présents (sauvegardés par le jeu) ne sont pas recréés.
 */
UCLASS()
class PROJETFUSION_API APFSitesSubsystem : public AModSubsystem
{
	GENERATED_BODY()
public:
	APFSitesSubsystem();
	virtual void BeginPlay() override;

	static APFSitesSubsystem* Get(const UObject* WorldContext);

	/** Pose un site maintenant, et le mémorise si bRemember. Renvoie faux si un site existe déjà à cet endroit. */
	bool AddSite(const FPFSite& Site, bool bRemember);

	/** Liste intégrée (PFSites.cpp). */
	static const TArray<FPFSite>& GetBuiltInSites();
	/** Anciennes positions de sites intégrés, à retirer des parties existantes (PFSites.cpp). */
	static const TArray<FPFSite>& GetRetiredSites();

	static FString KindToString(EPFSiteKind Kind);
	static bool KindFromString(const FString& Text, EPFSiteKind& OutKind);

	/**
	 * Gisement du mod revenu d'une sauvegarde sans ressource (la sauvegarde ne garde pas mResourceClass) :
	 * lui rend sa ressource d'après les sites mémorisés (lithium par défaut). Appelé avant le démarrage d'une
	 * foreuse, qui plantait sinon (« Assertion failed: GetResourceClass() », 2026-12-09).
	 */
	static void RepairNodeResource(class AFGResourceNode* Node);

	/**
	 * Retire les sites ajoutés avec /pf_ajouter : le plus proche de Where (à moins de Radius), ou tous si bAll.
	 * Enlève le gisement (ou la source d'hélium), sa roche et sa ligne dans la config. Refuse un site du mod
	 * (liste intégrée) et un gisement qui porte encore une foreuse. Messages pour le joueur dans OutLines.
	 */
	int32 RemoveSites(const FVector& Where, float Radius, bool bAll, TArray<FString>& OutLines);

	/** Tous les sites (intégrés puis ajoutés à la main), pour /pf_tp. */
	TArray<FPFSite> GetAllSites() const;

	/** Téléporte 10 m au-dessus d'un site. Terrain pas encore chargé : attente en vol, très haut, puis descente (pas de chute mortelle). */
	void TeleportToSite(APawn* Pawn, const FPFSite& Site);

private:
	FTimerHandle SpawnTimer;
	/** Dangers du marais (2026-12-11) : gaz du marais, dégâts sans masque à gaz. */
	FTimerHandle SwampTimer;
	bool bCodexRegistered = false;
	void ApplySwampGas();
	/** Joueurs dans le marais : 1 protégé, 2 blessé, 3 ni masque ni blessure (mode Dieu). Sert au voyant de gaz du jeu, à l'alerte et au log. */
	TMap<TWeakObjectPtr<class AFGCharacterPlayer>, int32> SwampPlayers;
	/** Fuites de gaz (2026-12-24) : posées au fil des passages, quand le terrain est chargé ; jamais sauvegardées, toujours aux mêmes endroits. */
	void UpdateGasLeaks();
	TSet<FIntVector> LeakPlacesDone;
	/** Trou noir nu (2026-12-11 soir) : le joueur qui en porte un ou s'en approche est téléporté au hasard sur la carte. */
	FTimerHandle BlackHoleTimer;
	void ApplyBlackHoles();
	TMap<TWeakObjectPtr<AActor>, double> BlackHoleCooldowns;
public:
	/** Aspiration par un trou noir : téléporte le joueur (sur la carte ou hors de la carte) et l'annonce dans le chat.
	 *  ForceOutside : -1 = au hasard (BlackHoleOutsideChance), 0 = sur la carte, 1 = hors de la carte (commande /pf_aspirer). */
	void BlackHoleTeleport(class AFGCharacterPlayer* Player, bool bCarried, int32 ForceOutside = -1);
	/** Nobélisque à trou noir : recrache une créature entre NobeliskThrowMin et NobeliskThrowMax de From, au-dessus du sol. Faux si aucun sol. */
	bool ThrowCreature(class ACharacter* Creature, const FVector& From);
private:
	/**
	 * Voyage d'un joueur aspiré (2026-12-23, tktoma : « que la tp du trou noir se fasse au-dessus, jamais en dessous de la map »).
	 * Il attend en vol très haut que le terrain soit chargé, arrive 10 m au-dessus du sol le plus haut, puis est surveillé 30 s : s'il passe
	 * quand même sous le terrain, il est remonté dessus.
	 */
	struct FBlackHoleTrip
	{
		TWeakObjectPtr<class AFGCharacterPlayer> Player;
		FVector Origin = FVector::ZeroVector;      // retour si aucun sol n'est trouvé
		FVector Target = FVector::ZeroVector;      // seuls X et Y comptent
		double LastGroundZ = 0.0;
		int32 Stable = 0;                          // relevés identiques à la suite
		int32 Waited = 0;                          // demi-secondes d'attente à cet endroit
		int32 Attempts = 0;
		bool bLanded = false;
		int32 Guard = 0;                           // demi-secondes de surveillance restantes
	};
	TArray<FBlackHoleTrip> BlackHoleTrips;
	FTimerHandle BlackHoleTripTimer;
	bool PickBlackHoleSpot(FVector& OutSpot) const;
	void StartBlackHoleLeg(FBlackHoleTrip& Trip);
	void UpdateBlackHoleTrips();
	/** Balises de zones pour le scanner d'objets (gaz toxique, marais) ; refait toutes les 15 s avec SpawnAll. */
	void UpdateZoneBeacons();
	bool bHeliumBeaconsPlaced = false;
	// Téléportation en attente du terrain (/pf_tp).
	FTimerHandle TpTimer;
	TWeakObjectPtr<APawn> TpPawn;
	FPFSite TpSite;
	int32 TpTries = 0;
	void CheckPendingTeleport();
	/** Point au sol d'un site : son gisement s'il est posé, sinon le sol sous sa position. Faux si le terrain n'est pas chargé. */
	bool FindSitePoint(const FPFSite& Site, FVector& OutPoint) const;
	void SpawnAll();
	bool SpawnSite(const FPFSite& Site);
	TArray<FPFSite> LoadRememberedSites() const;
	void RememberSite(const FPFSite& Site) const;
};
