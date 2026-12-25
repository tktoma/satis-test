#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;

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
	/**
	 * Une petite pièce n'est plus dessinée quand elle ne fait plus qu'environ un point à l'écran : 800 fois sa taille, jamais à moins de
	 * 400 m. Les pièces de plus de 2,5 m restent toujours dessinées. À appeler une fois le maillage et l'échelle posés.
	 */
	static void LimitDrawDistance(UStaticMeshComponent* Piece);
};
