#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGFactoryHologram.h"
#include "FGConstructDisqualifier.h"
#include "PFMagneticTrapHologram.generated.h"

/**
 * Hologramme du piège magnétique (2026-12-16, tktoma : « un module de la machine associée ») : on vise un accumulateur et
 * le piège se colle à sa place fixe (PFBalance::TrapAttachOffset / TrapAttachYaw), nez vers l'accumulateur, liaison
 * alignée. Ailleurs, la construction est refusée.
 * À régler dans Build_PiegeMagnetique : Class Defaults > Hologram Class = PFMagneticTrapHologram.
 */
UCLASS()
class PROJETFUSION_API APFMagneticTrapHologram : public AFGFactoryHologram
{
	GENERATED_BODY()
public:
	virtual bool IsValidHitResult(const FHitResult& HitResult) const override;
	virtual bool TrySnapToActor(const FHitResult& HitResult) override;
	virtual void CheckValidPlacement() override;

protected:
	/** Accumulateur visé (nul si on ne vise pas un accumulateur). */
	TWeakObjectPtr<AActor> SnappedAccumulator;
};

/** Refus : il faut viser un accumulateur. */
UCLASS()
class PROJETFUSION_API UPFCDRequiresAccumulator : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDRequiresAccumulator() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDAccumulator", "Visez un accumulateur : le piège magnétique est un module de l'accumulateur"); }
};

/** Refus : cet accumulateur a déjà son piège. */
UCLASS()
class PROJETFUSION_API UPFCDAccumulatorHasTrap : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDAccumulatorHasTrap() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDAccumulatorHasTrap", "Cet accumulateur a déjà un piège magnétique"); }
};
