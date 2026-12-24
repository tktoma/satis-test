#include "Machines/PFDrillModuleHologram.h"
#include "Machines/PFDrillModule.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Core/PFBalance.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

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
	// 17/12 : face du corps mesurée sur les maillages du jeu (la boîte des composants en jeu, plus large, laissait un jour
	// d'un mètre entre le module et la foreuse). Foreuse : symétrique en X ; pompe (extracteur laser) : même chose.
	bool bPump = false;
	for (const UClass* Class = Miner->GetClass(); Class; Class = Class->GetSuperClass())
	{
		const FString Name = Class->GetName();
		if (Name.Contains(TEXT("OilPump")) || Name.Contains(TEXT("ExtracteurLaser"))) { bPump = true; break; }
	}
	const float Face = bPump ? PFBalance::DrillModulePumpFaceY : PFBalance::DrillModuleMinerFaceY;
	const float Y = PFBalance::DrillModuleAttachSide < 0.f ? Face - PFBalance::DrillModuleBackHalf : -Face + PFBalance::DrillModuleBackHalf;
	// Z = 0 : même sol que la foreuse (pivot au sol). Même orientation que la foreuse.
	const FVector LocalPosition(0.f, Y, 0.f);
	const FTransform Attach(FRotator::ZeroRotator, LocalPosition + PFBalance::DrillModuleAttachOffset);
	return Attach * Miner->GetActorTransform();
}

void APFDrillModuleHologram::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFDrillModuleHologram, UpgradedModule);
}

bool APFDrillModuleHologram::TryUpgrade(const FHitResult& hitResult)
{
	UpgradedModule = nullptr;
	const UClass* Built = GetBuildClass();
	APFDrillModule* Target = Cast<APFDrillModule>(hitResult.GetActor());
	if (!Target && CanAttach(hitResult.GetActor()))
	{
		// On vise la foreuse : son module.
		for (TActorIterator<APFDrillModule> It(GetWorld()); It; ++It)
		{
			if (It->GetLinkedMiner() == hitResult.GetActor()) { Target = *It; break; }
		}
	}
	if (!Target || !Built || Target->GetClass() == Built || Target->GetIsDismantled()) { return false; }
	// La foreuse qui le porte doit accepter ce niveau (Mk2 et Mk3 : foreuse laser).
	AFGBuildableResourceExtractor* Miner = Target->GetLinkedMiner();
	if (!Miner || !CanAttach(Miner)) { return false; }
	UpgradedModule = Target;
	SnappedMiner = Miner;
	SetActorLocationAndRotation(Target->GetActorLocation(), Target->GetActorRotation());
	return true;
}

AActor* APFDrillModuleHologram::GetUpgradedActor() const
{
	return UpgradedModule.Get();
}

bool APFDrillModuleHologram::IsValidHitResult(const FHitResult& HitResult) const
{
	return CanAttach(HitResult.GetActor()) || (HitResult.GetActor() && HitResult.GetActor()->IsA<APFDrillModule>()) || Super::IsValidHitResult(HitResult);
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

void APFDrillModuleHologram::GetIgnoredClearanceActors(TSet<AActor*>& IgnoredActors) const
{
	Super::GetIgnoredClearanceActors(IgnoredActors);
	if (AFGBuildableResourceExtractor* Miner = SnappedMiner.Get())
	{
		IgnoredActors.Add(Miner);
	}
	if (UpgradedModule) { IgnoredActors.Add(UpgradedModule.Get()); }
}

void APFDrillModuleHologram::CheckValidPlacement()
{
	if (UpgradedModule) { return; }      // même place que le module remplacé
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
