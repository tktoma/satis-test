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

#include "EngineUtils.h"
#include "FGMinimapCaptureActor.h"
#include "FGMapAreaTexture.h"

/**
 * Région de la carte à un endroit, comme sur la carte du jeu. Depuis la 1.0, les régions viennent d'une texture
 * (UFGMapAreaTexture, tenue par l'acteur de capture de la minicarte) ; les anciens volumes de région servent de repli.
 * (2026-12-10 : la détection du marais par les volumes seuls ne trouvait rien.)
 */
inline TSubclassOf<UFGMapArea> PFGetMapAreaAt(UWorld* World, const FVector& Where)
{
	if (!World) { return nullptr; }
	static TWeakObjectPtr<AFGMinimapCaptureActor> CachedCapture;
	if (!CachedCapture.IsValid() || CachedCapture->GetWorld() != World)
	{
		CachedCapture = nullptr;
		for (TActorIterator<AFGMinimapCaptureActor> It(World); It; ++It) { CachedCapture = *It; break; }
	}
	if (AFGMinimapCaptureActor* Capture = CachedCapture.Get())
	{
		if (UFGMapAreaTexture* Texture = Capture->GetMapAreaTexture())
		{
			if (const TSubclassOf<UFGMapArea> Area = Texture->GetMapAreaForWorldLocation(Where)) { return Area; }
		}
	}
	for (TActorIterator<AFGVolumeMapArea> It(World); It; ++It)
	{
		if (It->EncompassesPoint(Where)) { return FPFMapAreaAccess::Get(*It); }
	}
	return nullptr;
}
