#include "Buildables/PFMagneticTrapHologram.h"
#include "Buildables/PFSpaceBuildables.h"
#include "PFBalance.h"
#include "EngineUtils.h"

bool APFMagneticTrapHologram::IsValidHitResult(const FHitResult& HitResult) const
{
	return APFMagneticTrap::IsAccumulator(HitResult.GetActor()) || Super::IsValidHitResult(HitResult);
}

bool APFMagneticTrapHologram::TrySnapToActor(const FHitResult& HitResult)
{
	AActor* Target = HitResult.GetActor();
	if (APFMagneticTrap::IsAccumulator(Target))
	{
		SnappedAccumulator = Target;
		const FTransform Attach = APFMagneticTrap::GetAttachTransform(Target);
		SetActorLocationAndRotation(Attach.GetLocation(), Attach.GetRotation());
		return true;
	}
	SnappedAccumulator = nullptr;
	return Super::TrySnapToActor(HitResult);
}

void APFMagneticTrapHologram::CheckValidPlacement()
{
	Super::CheckValidPlacement();

	if (!SnappedAccumulator.IsValid())
	{
		AddConstructDisqualifier(UPFCDRequiresAccumulator::StaticClass());
		return;
	}
	// Un seul piège par accumulateur : un piège déjà à cette place bloque.
	const FVector Here = GetActorLocation();
	for (TActorIterator<APFMagneticTrap> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Here) < FMath::Square(PFBalance::TrapLinkTolerance * 2.f))
		{
			AddConstructDisqualifier(UPFCDAccumulatorHasTrap::StaticClass());
			return;
		}
	}
}
