#pragma once

#include "CoreMinimal.h"

class AFGGamePhaseManager;
class UFGGamePhase;

/**
 * Prototype du 2026-12-11 (demande de tktoma) : une 6e phase de l'ascenseur spatial, « L'Arche »,
 * placée entre la phase 5 et la victoire. Elle débloque les paliers 10 et 11 (mLastTierOfPhase = 11)
 * et devient la vraie dernière livraison. Le jeu trie ses phases par palier puis par priorité.
 *
 * À TESTER sur une sauvegarde de test : le jeu construit la fin (lancement de Project Assembly)
 * autour de ses 5 phases. Tout est tracé dans le log (« [Arche] ») et par /pf_phases.
 */
namespace PFArche
{
	/** La phase, créée une seule fois avec un nom et un propriétaire fixes (la sauvegarde la retrouve par son chemin). */
	PROJETFUSION_API UFGGamePhase* GetOrCreatePhase();
	/** Insère la phase avant la victoire dans une liste triée ; renvoie vrai si la liste a changé. */
	PROJETFUSION_API bool InsertInto(TArray<UFGGamePhase*>& Phases);
	/** Insère la phase dans la liste privée du gestionnaire de phases (par réflexion). */
	PROJETFUSION_API void InjectInto(AFGGamePhaseManager* Manager, const TCHAR* When);
	/** Phases du gestionnaire, une ligne chacune (log et /pf_phases). */
	PROJETFUSION_API TArray<FString> Describe(AFGGamePhaseManager* Manager);
	/**
	 * Montage de l'Arche, 0 à 1 par type de pièce (coque, propulseurs, moteurs, cœur) : pièces déjà livrées pendant la
	 * phase 6, tout à 1 une fois la phase livrée, tout à 0 avant.
	 */
	PROJETFUSION_API void GetAvancement(AFGGamePhaseManager* Manager, float (&Out)[4]);
	/**
	 * BP_ProjectAssembly choisit son maillage dans des tables phase -> maillage qui ne connaissent pas la phase ajoutée par
	 * le mod : on y recopie la ligne de la phase Assembly du jeu. Objet = l'exemplaire par défaut de la classe, ou un acteur.
	 * Vrai si une table a été complétée.
	 */
	PROJETFUSION_API bool CompleterProjectAssembly(AFGGamePhaseManager* Manager, UObject* Objet);
	/** Hooks : gestionnaire de phases (après création, chargement, démarrage) et liste triée des phases. */
	void InstallHooks();
}
