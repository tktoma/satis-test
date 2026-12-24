#pragma once

#include "CoreMinimal.h"

/**
 * Langues du mod (2026-12-24, demande de tktoma). Le code est écrit en français : LOCTEXT garde le français, et la version anglaise
 * (PFEnglish.inl) est donnée au système de textes d'Unreal au démarrage, pour toutes les langues du jeu sauf le français.
 * Les phrases fabriquées à la volée (alertes, fenêtres) passent par PF_TR et PF_PRINTF. Vérification : Outils/pf_textes.py.
 */
namespace PFText
{
	/** Vrai si le jeu est réglé en français. */
	PROJETFUSION_API bool IsFrench();
	/** Donne les textes anglais à Unreal (une fois, au démarrage du module). */
	void RegisterEnglish();
}

#define PF_TR(French, English) (PFText::IsFrench() ? French : English)
#define PF_PRINTF(French, English, ...) (PFText::IsFrench() ? FString::Printf(French, __VA_ARGS__) : FString::Printf(English, __VA_ARGS__))
