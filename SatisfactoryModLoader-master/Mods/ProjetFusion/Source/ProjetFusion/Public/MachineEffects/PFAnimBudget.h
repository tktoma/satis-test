#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * Cadence des animations d'un bâtiment selon ce que le joueur peut en voir (2026-12-24).
 * De près, tout suit l'image, même dans le dos du joueur : les sons lisent la position des pièces. Plus loin, une machine cachée ou
 * hors champ passe à quelques mises à jour par seconde. Rien n'est mis en pause : la durée écoulée est rattrapée à chaque mise à jour.
 */
struct PROJETFUSION_API FPFAnimBudget
{
	/** Secondes entre deux mises à jour ; 0 = à chaque image. */
	static float GetInterval(const AActor* Actor);
	/** Secondes entre deux appels de GetInterval. */
	static constexpr float CheckPeriod = 0.4f;
};
