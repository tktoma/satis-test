#include "Buildables/PFDrillModuleHologram.h"
#include "Buildables/PFDrillModule.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "PFBalance.h"
#include "EngineUtils.h"

bool APFDrillModuleHologram::IsMinerMk3(const AActor* Actor)
{
	return Actor && Actor->IsA<AFGBuildableResourceExtractor>() && Actor->GetClass()->GetName().Contains(TEXT("MinerMk3"));
}

bool APFDrillModuleHologram::CanAttach(const AActor* Actor) const
{
	const UClass* Built = GetBuildClass();
	const APFDrillModule* Module = Built ? Cast<APFDrillModule>(Built->GetDefaultObject()) : nullptr;
	return Module ? Module->CanAttachTo(Actor) : IsMinerMk3(Actor);
}

FTransform APFDrillModuleHologram::GetAttachTransform(const AFGBuildableResourceExtractor* Miner)
{
	// Boîte de la vraie foreuse, dans son propre repère (les meshes du projet de mod sont vides : on mesure en jeu).
	const FBox Local = Miner->CalculateComponentsBoundingBoxInLocalSpace(false);
	const float Y = PFBalance::DrillModuleAttachSide < 0.f
		? Local.Min.Y - PFBalance::DrillModuleHalfSize
		: Local.Max.Y + PFBalance::DrillModuleHalfSize;
	// Z = 0 : même sol que la foreuse (pivot au sol). Même orientation que la foreuse.
	const FVector LocalPosition(Local.GetCenter().X, Y, 0.f);
	const FTransform Attach(FRotator::ZeroRotator, LocalPosition + PFBalance::DrillModuleAttachOffset);
	return Attach * Miner->GetActorTransform();
}

bool APFDrillModuleHologram::IsValidHitResult(const FHitResult& HitResult) const
{
	return CanAttach(HitResult.GetActor()) || Super::IsValidHitResult(HitResult);
}

bool APFDrillModuleHologram::TrySnapToActor(const FHitResult& HitResult)
{
	if (CanAttach(HitResult.GetActor()))
	{
		AFGBuildableResourceExtractor* Miner = Cast<AFGBuildableResourceExtractor>(HitResult.GetActor());
		SnappedMiner = Miner;
		const FTransform Attach = GetAttachTransform(Miner);
		SetActorLocationAndRotation(Attach.GetLocation(), Attach.GetRotation());
		return true;
	}
	SnappedMiner = nullptr;
	return Super::TrySnapToActor(HitResult);
}

void APFDrillModuleHologram::CheckValidPlacement()
{
	Super::CheckValidPlacement();

	const AFGBuildableResourceExtractor* Miner = SnappedMiner.Get();
	if (!Miner)
	{
		AddConstructDisqualifier(UPFCDRequiresMinerMk3::StaticClass());
		return;
	}
	// Un seul module par foreuse : un module déjà à cet emplacement bloque.
	const FVector Here = GetActorLocation();
	for (TActorIterator<APFDrillModule> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Here) < FMath::Square(100.f))
		{
			AddConstructDisqualifier(UPFCDMinerHasModule::StaticClass());
			return;
		}
	}
}
