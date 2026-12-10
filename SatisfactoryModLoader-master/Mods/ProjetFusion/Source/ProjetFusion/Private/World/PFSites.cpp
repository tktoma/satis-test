#include "World/PFSitesSubsystem.h"

/*
 * ===================== POSITIONS DES SITES (à remplir) =====================
 *
 * En jeu, place-toi à l'endroit voulu et tape :   /pf_position
 * La commande affiche une ligne prête à coller ici, par exemple :
 *
 *     { EPFSiteKind::Lithium, FVector(-12345.f, 67890.f, 1234.f), RP_Pure },
 *
 * Rappels de conception :
 *  - Lithium : plusieurs gisements normaux, plus 2 ou 3 zones riches (filons purs regroupés).
 *  - Terres rares : UN SEUL gisement, dans une zone dangereuse.
 *  - Hélium : 2 ou 3 sources.
 *
 * Pour tester sans recompiler, utilise /pf_ajouter <lithium|terresrares|helium> [impur|normal|pur]
 * (le site est posé tout de suite et mémorisé sur ton PC).
 */
const TArray<FPFSite>& APFSitesSubsystem::GetBuiltInSites()
{
	static const TArray<FPFSite> Sites = {
		// --- Lithium
		// Positions données par tktoma le 2026-12-10 (carte de Satisfactory Calculator, X / Y seulement : hauteur trouvée en jeu).
		{ EPFSiteKind::Lithium, FVector(-183739.f, 284738.f, -600.f), RP_Normal }, // hauteur donnée par tktoma le 2026-12-10
		{ EPFSiteKind::Lithium, FVector(309261.f, 114492.f, -637.f), RP_Normal }, // déplacé par tktoma le 2026-12-10 (ancien : 302030, 118390)
		{ EPFSiteKind::Lithium, FVector(141364.f, -355060.f, -305.f), RP_Normal }, // déplacé par tktoma le 2026-12-10 (ancien : 145938, -342375)

		// --- Terres rares (un seul)
		// Position donnée par tktoma le 2026-12-10 (relevée sur la carte de Satisfactory Calculator). Posé au sol tout seul.
		{ EPFSiteKind::TerresRares, FVector(-34094.f, 120012.f, -24070.f), RP_Pure },

		// --- Sources d'hélium
		// { EPFSiteKind::Helium, FVector(0.f, 0.f, 0.f), RP_Normal },
	};
	return Sites;
}

/*
 * Anciennes positions de sites intégrés, déplacés depuis : le gisement déjà posé dans une partie (sauvegardé avec elle)
 * y est retiré au chargement, sauf s'il porte une foreuse.
 */
const TArray<FPFSite>& APFSitesSubsystem::GetRetiredSites()
{
	static const TArray<FPFSite> Sites = {
		{ EPFSiteKind::Lithium, FVector(302030.f, 118390.f, PFSiteAutoZ), RP_Normal },
		{ EPFSiteKind::Lithium, FVector(145938.f, -342375.f, PFSiteAutoZ), RP_Normal },
	};
	return Sites;
}
