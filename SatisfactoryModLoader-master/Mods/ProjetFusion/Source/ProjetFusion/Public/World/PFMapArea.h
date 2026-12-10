#pragma once

#include "CoreMinimal.h"
#include "FGVolumeMapArea.h"
#include "FGMapArea.h" // type complet pour TSubclassOf<UFGMapArea> (erreur C2027, 2026-12-10)

/**
 * Région de la carte d'un volume de région. GetMapArea() est protégée dans la classe du jeu (erreur C2248, 2026-12-10) :
 * on prend son adresse depuis une classe dérivée, jamais instanciée.
 */
struct FPFMapAreaAccess : public AFGVolumeMapArea
{
	static TSubclassOf<UFGMapArea> Get(const AFGVolumeMapArea* Volume)
	{
		return Volume ? (Volume->*(&FPFMapAreaAccess::GetMapArea))() : nullptr;
	}
};
