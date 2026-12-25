#pragma once

#include "CoreMinimal.h"

class UWorld;
class UFGMessage;

/**
 * Entrées du codex du jeu (2026-12-11) : un message par jalon du mod, joué à l'achat du jalon puis rangé dans le codex.
 * Les messages du jeu sont des assets de /Game/FactoryGame/Narrative ; les nôtres sont créés en C++ (nom fixe, pour la
 * sauvegarde) et ajoutés à la liste du sous-système d'histoire de chaque partie.
 */
namespace PFCodex
{
	/** Crée les messages (une fois par lancement du jeu, depuis FPFContent::Apply). */
	void CreateMessages();
	/** Ajoute les messages au sous-système d'histoire de la partie. Faux tant que le jeu n'a pas chargé les siens. */
	bool Register(UWorld* World);
	/** Serveur : remarque d'ADA à tous les joueurs quand un accumulateur est réglé sur l'antimatière sans piège (25/12). Les textes tournent. */
	void PlayTrapJoke(UWorld* World, int32 Index);
	/** Messages du mod (commandes de test /pf_codex, /pf_verifier). */
	PROJETFUSION_API const TArray<UFGMessage*>& AllMessages();
}
