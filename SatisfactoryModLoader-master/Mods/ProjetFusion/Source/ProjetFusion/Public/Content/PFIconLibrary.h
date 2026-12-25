#pragma once

#include "CoreMinimal.h"

/**
 * Icônes du mod dans la base d'icônes du jeu (2026-12-25, tktoma : « icône choisissable sur la carte ») :
 *  - tous nos objets, bâtiments et équipements, pour les panneaux et les listes d'icônes ;
 *  - lithium, terres rares, gaz toxique et hélium dans les tampons de la carte, la seule liste proposée par les repères.
 * Le jeu cherche ses bibliothèques parmi les assets ; la nôtre est créée en C++, à un chemin fixe, et ajoutée après sa recherche.
 */
namespace PFIconLibrary
{
	/** Remplit la bibliothèque (une fois par lancement, quand les objets ont leurs icônes). */
	void Build();
	void InstallHooks();
}
