#include "Machines/PFUpgrade.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Machines/PFDrillModule.h"
#include "Thermal/PFThermal.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGPipeSubsystem.h"
#include "Hologram/FGResourceExtractorHologram.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Une sortie plus loin que ça n'est pas « la même » : le bout du tapis ou du tuyau resterait dans le vide. */
	constexpr float SameOutputDistance = 60.f;

	/** Hologramme de tuyau en train de copier un tuyau posé : ce qu'il faut lui rendre après. */
	struct FPFSplineState
	{
		TWeakObjectPtr<const AFGBuildablePipeBase> Target;
		TArray<FSplinePointData> SplineData;
		FRotator Rotation = FRotator::ZeroRotator;
		TArray<TWeakObjectPtr<AFGHologram>> Children;     // supports désactivés par nous
	};

	TMap<TWeakObjectPtr<AFGPipelineHologram>, FPFSplineState>& SplineStates()
	{
		static TMap<TWeakObjectPtr<AFGPipelineHologram>, FPFSplineState> Map;
		return Map;
	}

	/** Tuyau relié à l'ancien extracteur, à rebrancher sur le nouveau. */
	struct FPFLostPipe
	{
		FName Name;
		FVector Location = FVector::ZeroVector;
		TWeakObjectPtr<UFGPipeConnectionComponentBase> Other;
	};
	struct FPFLostCable
	{
		TWeakObjectPtr<APFThermalCable> Cable;
		int32 Index = 0;
	};
	/** Extracteur remplacé, en attente de la fin de la construction du nouveau. */
	struct FPFReplacement
	{
		TWeakObjectPtr<AFGBuildable> New;
		TArray<FPFLostPipe> Pipes;
		TArray<FPFLostCable> Cables;
		TArray<TWeakObjectPtr<APFDrillModule>> Modules;
		double Time = 0.0;
	};
	TArray<FPFReplacement>& Replacements()
	{
		static TArray<FPFReplacement> List;
		return List;
	}

	/** 1 : foreuses (Mk1, Mk2, Mk3, laser) ; 2 : extracteurs de pétrole (jeu, laser) ; 0 : autre. */
	int32 ExtractorFamily(const UClass* Class)
	{
		for (const UClass* It = Class; It; It = It->GetSuperClass())
		{
			const FString Name = It->GetName();
			if (Name.Contains(TEXT("MinerMk")) || Name.Contains(TEXT("ForeuseLaser"))) { return 1; }
			if (Name.Contains(TEXT("OilPump")) || Name.Contains(TEXT("ExtracteurLaser"))) { return 2; }
		}
		return 0;
	}

	bool IsOurExtractor(const UClass* Class)
	{
		const FString Name = Class ? Class->GetName() : FString();
		return Name.Contains(TEXT("ForeuseLaser")) || Name.Contains(TEXT("ExtracteurLaser"));
	}

	APFDrillModule* FindModuleOf(const AActor* Extractor)
	{
		if (!Extractor || !Extractor->GetWorld()) { return nullptr; }
		for (TActorIterator<APFDrillModule> It(Extractor->GetWorld()); It; ++It)
		{
			if (It->GetLinkedMiner() == Extractor && !It->GetIsDismantled()) { return *It; }
		}
		return nullptr;
	}

	/** Le réseau de tuyaux refait ses liens autour de ce tuyau. */
	void RefreshPipeNetwork(const UFGPipeConnectionComponentBase* Connection)
	{
		AFGBuildablePipeline* Pipe = Connection ? Cast<AFGBuildablePipeline>(Connection->GetOwner()) : nullptr;
		AFGPipeSubsystem* Subsystem = Pipe ? AFGPipeSubsystem::Get(Pipe->GetWorld()) : nullptr;
		if (!Subsystem) { return; }
		Subsystem->UnregisterFluidIntegrant(Pipe);
		Subsystem->RegisterFluidIntegrant(Pipe);
	}

	/** Raccord libre du nouveau bâtiment, au même endroit que l'ancien (le même nom départage). */
	template <typename TConnection>
	TConnection* FindSameSpot(const AActor* New, const FVector& Location, const FName& Name)
	{
		TInlineComponentArray<TConnection*> All(New);
		TConnection* Best = nullptr;
		float BestScore = SameOutputDistance;
		for (TConnection* Connection : All)
		{
			if (!Connection || Connection->IsConnected()) { continue; }
			const float Distance = static_cast<float>(FVector::Dist(Connection->GetComponentLocation(), Location));
			if (Distance > SameOutputDistance) { continue; }
			const float Score = Distance - (Connection->GetFName() == Name ? 1.f : 0.f);
			if (Score < BestScore) { BestScore = Score; Best = Connection; }
		}
		return Best;
	}

	bool ConnectPipe(AActor* New, const FVector& Location, const FName& Name, UFGPipeConnectionComponentBase* Other)
	{
		UFGPipeConnectionComponent* Mine = FindSameSpot<UFGPipeConnectionComponent>(New, Location, Name);
		if (!Mine || !Other) { return false; }
		if (Other->GetConnection()) { Other->ClearConnection(); }
		Mine->SetConnection(Other);
		RefreshPipeNetwork(Other);
		return true;
	}

	/** Accès aux membres protégés des hologrammes de tuyau du jeu (jamais instanciée). */
	struct FPFPipelineUpgradeHook : public AFGPipelineHologram
	{
		static TArray<FSplinePointData>& Data(AFGPipelineHologram* Hologram) { return Hologram->*(&FPFPipelineUpgradeHook::mSplineData); }
		static void Refresh(AFGPipelineHologram* Hologram) { (Hologram->*(&FPFPipelineUpgradeHook::OnRep_SplineData))(); }

		/** Membres privés : par la réflexion. */
		static void SetPipe(AFGPipelineHologram* Hologram, AFGBuildablePipeline* Pipe)
		{
			if (const FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(AFGPipelineHologram::StaticClass(), TEXT("mUpgradedPipeline")))
			{
				Prop->SetObjectPropertyValue_InContainer(Hologram, Pipe);
			}
		}
		static void ClearSnaps(AFGPipelineHologram* Hologram)
		{
			if (const FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(AFGPipelineHologram::StaticClass(), TEXT("mSnappedConnectionComponents")))
			{
				for (int32 Index = 0; Index < Prop->ArrayDim; ++Index) { Prop->SetObjectPropertyValue_InContainer(Hologram, nullptr, Index); }
			}
		}

		static void Install()
		{
			AFGPipelineHologram* Sample = GetMutableDefault<AFGPipelineHologram>();
			SUBSCRIBE_METHOD_VIRTUAL(FPFPipelineUpgradeHook::TryUpgrade, Sample,
				[](auto& Scope, AFGPipelineHologram* Self, const FHitResult& Hit)
				{
					UClass* Built = Self ? Self->GetBuildClass().Get() : nullptr;
					AFGBuildablePipeline* Target = Cast<AFGBuildablePipeline>(Hit.GetActor());
					const bool bPipe = Built && Built->IsChildOf(AFGBuildablePipeline::StaticClass());
					const bool bOurs = bPipe && Target && Target->GetClass() != Built && Self->GetCurrentBuildStep() == ESplineHologramBuildStep::SHBS_FindStart
						&& (Built->GetName().StartsWith(TEXT("Build_TuyauMk3")) || Target->GetClass()->GetName().StartsWith(TEXT("Build_TuyauMk3")));
					const FPFSplineState* State = SplineStates().Find(Self);
					if (State && bOurs && State->Target.Get() == Target) { SetPipe(Self, Target); Scope.Override(true); return; }
					if (State) { SetPipe(Self, nullptr); FPFUpgrade::LeaveSpline(Self); }
					const bool bGame = Scope(Self, Hit);
					if (!bOurs) { return; }
					static bool bLogged = false;
					if (!bLogged)
					{
						bLogged = true;
						UE_LOG(LogProjetFusion, Display, TEXT("[Remplacement] tuyau %s sur %s : %s"), *Built->GetName(), *Target->GetClass()->GetName(),
							bGame ? TEXT("accepté par le jeu") : TEXT("refusé par le jeu, fait par le mod"));
					}
					if (bGame) { return; }
					FPFUpgrade::EnterSpline(Self, Target);
					SetPipe(Self, Target);
					Scope.Override(true);
				});
		}
	};

	/** Foreuses et extracteurs : le jeu d'abord, puis nos machines quand il refuse. */
	struct FPFExtractorHologramHook : public AFGResourceExtractorHologram
	{
		static bool IsOurCase(const AFGResourceExtractorHologram* Self, const AActor* Actor)
		{
			const UClass* Built = Self ? Self->GetBuildClass().Get() : nullptr;
			if (!Built || !Actor || !Actor->IsA<AFGBuildableResourceExtractorBase>() || Actor->GetClass() == Built) { return false; }
			const int32 Family = ExtractorFamily(Built);
			return Family != 0 && Family == ExtractorFamily(Actor->GetClass()) && (IsOurExtractor(Built) || IsOurExtractor(Actor->GetClass()));
		}

		static void Install()
		{
			AFGResourceExtractorHologram* Sample = GetMutableDefault<AFGResourceExtractorHologram>();
			// Le module collé à la foreuse remplacée ne compte pas dans l'encombrement (25/12, capture de tktoma : « Encroaching
			// another object's clearance! » en passant de Mk3 à laser). Il touche l'ancienne, il touchera la nouvelle au même endroit.
			SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFExtractorHologramHook::GetIgnoredClearanceActors, Sample,
				[](const AFGBuildableHologram* Self, TSet<AActor*>& Ignored)
				{
					const AFGResourceExtractorHologram* Extractor = Cast<AFGResourceExtractorHologram>(Self);
					const AActor* Replaced = Extractor ? Extractor->GetUpgradedActor() : nullptr;
					if (APFDrillModule* Module = Replaced ? FindModuleOf(Replaced) : nullptr) { Ignored.Add(Module); }
				});
			SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHologramHook::IsValidHitResult, Sample,
				[](auto& Scope, const AFGResourceExtractorHologram* Self, const FHitResult& Hit)
				{
					if (IsOurCase(Self, Hit.GetActor())) { Scope.Override(true); }
				});

			SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHologramHook::TryUpgrade, Sample,
				[](auto& Scope, AFGResourceExtractorHologram* Self, const FHitResult& Hit)
				{
					Self->*(&FPFExtractorHologramHook::mUpgradeTarget) = nullptr;
					const bool bGame = Scope(Self, Hit);
					AFGBuildableResourceExtractorBase* Target = Cast<AFGBuildableResourceExtractorBase>(Hit.GetActor());
					if (!Target || !IsOurCase(Self, Target)) { return; }

					// Le module collé à l'ancienne machine doit aller sur la nouvelle (ex. pas de module Mk3 sur une foreuse Mk3).
					const AActor* NewDefault = Cast<AActor>(Self->GetBuildClass()->GetDefaultObject());
					const APFDrillModule* Module = FindModuleOf(Target);
					if (Module && !Module->CanAttachTo(NewDefault))
					{
						Self->*(&FPFExtractorHologramHook::mUpgradeTarget) = nullptr;
						Scope.Override(false);
						return;
					}
					static TSet<FName> Logged;
					if (!Logged.Contains(Target->GetClass()->GetFName()))
					{
						Logged.Add(Target->GetClass()->GetFName());
						UE_LOG(LogProjetFusion, Display, TEXT("[Remplacement] %s sur %s : %s"), *Self->GetBuildClass()->GetName(), *Target->GetClass()->GetName(),
							bGame ? TEXT("accepté par le jeu") : TEXT("refusé par le jeu, fait par le mod"));
					}
					if (bGame) { return; }
					Self->*(&FPFExtractorHologramHook::mUpgradeTarget) = Target;
					Self->*(&FPFExtractorHologramHook::mSnappedExtractableResource) = Target->GetExtractableResource();
					Self->SetActorLocationAndRotation(Target->GetActorLocation(), Target->GetActorRotation());
					Scope.Override(true);
				});

			// Au moment de construire (serveur) : on note ce qui est relié à l'ancien, avant que le jeu le démonte.
			SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFExtractorHologramHook::ConfigureActor, Sample,
				[](const AFGResourceExtractorHologram* Self, AFGBuildable* Built)
				{
					AFGBuildable* Old = Self ? Cast<AFGBuildable>(Self->GetUpgradedActor()) : nullptr;
					if (!Old || !Built || Old == Built || !Old->GetWorld() || Old->GetNetMode() == NM_Client) { return; }
					FPFReplacement& Entry = Replacements().AddDefaulted_GetRef();
					Entry.New = Built;
					Entry.Time = Old->GetWorld()->GetTimeSeconds();
					TInlineComponentArray<UFGPipeConnectionComponent*> Pipes(Old);
					for (const UFGPipeConnectionComponent* Pipe : Pipes)
					{
						if (Pipe && Pipe->GetConnection()) { Entry.Pipes.Add({ Pipe->GetFName(), Pipe->GetComponentLocation(), Pipe->GetConnection() }); }
					}
					for (TActorIterator<APFThermalCable> It(Old->GetWorld()); It; ++It)
					{
						for (int32 Index = 0; Index < 2; ++Index)
						{
							if (It->IsLinkedTo(Index, Old)) { Entry.Cables.Add({ *It, Index }); }
						}
					}
					if (APFDrillModule* Module = FindModuleOf(Old)) { Entry.Modules.Add(Module); }
				});
		}
	};
}

void FPFUpgrade::InstallHooks()
{
	FPFPipelineUpgradeHook::Install();
	FPFExtractorHologramHook::Install();
}

void FPFUpgrade::Tick(UWorld* World)
{
	TArray<FPFReplacement>& List = Replacements();
	for (int32 i = List.Num() - 1; i >= 0; --i)
	{
		AFGBuildable* New = List[i].New.Get();
		if (!New || !World || New->GetWorld() != World || World->GetTimeSeconds() - List[i].Time > 30.0) { List.RemoveAtSwap(i); continue; }
		if (!New->HasActorBegunPlay() || World->GetTimeSeconds() - List[i].Time < 0.2) { continue; }      // le jeu finit d'abord son remplacement
		const FPFReplacement Entry = List[i];
		List.RemoveAtSwap(i);

		int32 Pipes = 0;
		for (const FPFLostPipe& Lost : Entry.Pipes)
		{
			UFGPipeConnectionComponentBase* Other = Lost.Other.Get();
			if (!Other || (Other->GetConnection() && Other->GetConnection()->GetOwner() == New)) { continue; }      // déjà repris par le jeu
			if (ConnectPipe(New, Lost.Location, Lost.Name, Other)) { ++Pipes; }
		}
		for (const FPFLostCable& Lost : Entry.Cables)
		{
			if (APFThermalCable* Cable = Lost.Cable.Get()) { Cable->RelinkTo(Lost.Index, New); }
		}
		for (const TWeakObjectPtr<APFDrillModule>& Module : Entry.Modules)
		{
			if (Module.IsValid()) { Module->RelinkMiner(Cast<AFGBuildableResourceExtractor>(New)); }
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Remplacement] %s posé à la place : %d tuyau(x) rebranché(s) sur %d, %d câble(s) thermique(s), %d module(s)"),
			*New->GetName(), Pipes, Entry.Pipes.Num(), Entry.Cables.Num(), Entry.Modules.Num());
	}
}

int32 FPFUpgrade::TransferConnections(AFGBuildable* Old, AFGBuildable* New)
{
	if (!Old || !New) { return 0; }
	int32 Lost = 0;
	TInlineComponentArray<UFGFactoryConnectionComponent*> Belts(Old);
	for (UFGFactoryConnectionComponent* Belt : Belts)
	{
		UFGFactoryConnectionComponent* Other = Belt ? Belt->GetConnection() : nullptr;
		if (!Other) { continue; }
		UFGFactoryConnectionComponent* Mine = FindSameSpot<UFGFactoryConnectionComponent>(New, Belt->GetComponentLocation(), Belt->GetFName());
		if (!Mine || Mine->GetDirection() != Belt->GetDirection()) { ++Lost; continue; }
		Belt->ClearConnection();
		Mine->SetConnection(Other);
	}
	TInlineComponentArray<UFGPipeConnectionComponent*> Pipes(Old);
	for (UFGPipeConnectionComponent* Pipe : Pipes)
	{
		UFGPipeConnectionComponentBase* Other = Pipe ? Pipe->GetConnection() : nullptr;
		if (Other && !ConnectPipe(New, Pipe->GetComponentLocation(), Pipe->GetFName(), Other)) { ++Lost; }
	}
	return Lost;
}

void FPFUpgrade::EnterSpline(AFGPipelineHologram* Hologram, const AFGBuildablePipeBase* Target)
{
	if (!Hologram || !Target) { return; }
	TMap<TWeakObjectPtr<AFGPipelineHologram>, FPFSplineState>& States = SplineStates();
	for (auto It = States.CreateIterator(); It; ++It) { if (!It->Key.IsValid()) { It.RemoveCurrent(); } }

	FPFSplineState* State = States.Find(Hologram);
	if (!State)
	{
		State = &States.Add(Hologram);
		State->SplineData = FPFPipelineUpgradeHook::Data(Hologram);
		State->Rotation = Hologram->GetActorRotation();
		for (AFGHologram* Child : Hologram->GetHologramChildren())
		{
			if (Child && !Child->IsDisabled()) { Child->SetDisabled(true); State->Children.Add(Child); }
		}
	}
	State->Target = Target;
	FPFPipelineUpgradeHook::ClearSnaps(Hologram);
	Hologram->SetActorLocationAndRotation(Target->GetActorLocation(), Target->GetActorRotation());
	FPFPipelineUpgradeHook::Data(Hologram) = Target->GetSplinePointData();
	FPFPipelineUpgradeHook::Refresh(Hologram);
}

void FPFUpgrade::LeaveSpline(AFGPipelineHologram* Hologram)
{
	FPFSplineState State;
	if (!Hologram || !SplineStates().RemoveAndCopyValue(Hologram, State)) { return; }
	for (const TWeakObjectPtr<AFGHologram>& Child : State.Children) { if (Child.IsValid()) { Child->SetDisabled(false); } }
	Hologram->SetActorRotation(State.Rotation);
	FPFPipelineUpgradeHook::Data(Hologram) = State.SplineData;
	FPFPipelineUpgradeHook::Refresh(Hologram);
}

// ---------------------------------------------------------------- Hologramme des câbles thermiques
void APFThermalCableHologram::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFThermalCableHologram, UpgradedCable);
}

void APFThermalCableHologram::ClearUpgrade()
{
	if (!UpgradedCable) { return; }
	UpgradedCable = nullptr;
	FPFUpgrade::LeaveSpline(this);
}

bool APFThermalCableHologram::TryUpgrade(const FHitResult& hitResult)
{
	// Câble d'un autre niveau, tant qu'on n'a pas commencé à tirer un câble. (Un tuyau de fluide ne se remplace pas par un câble :
	// on ne passe pas par le TryUpgrade des tuyaux.)
	APFThermalCable* Target = Cast<APFThermalCable>(hitResult.GetActor());
	if (Target && Target->GetClass() != GetBuildClass().Get() && !Target->GetIsDismantled() && mBuildStep == ESplineHologramBuildStep::SHBS_FindStart)
	{
		if (UpgradedCable.Get() != Target)
		{
			UpgradedCable = Target;
			FPFUpgrade::EnterSpline(this, Target);
		}
		return true;
	}
	ClearUpgrade();
	return false;
}

AActor* APFThermalCableHologram::GetUpgradedActor() const
{
	return UpgradedCable.Get();
}

bool APFThermalCableHologram::IsValidHitResult(const FHitResult& hitResult) const
{
	return (hitResult.GetActor() && hitResult.GetActor()->IsA<APFThermalCable>()) || Super::IsValidHitResult(hitResult);
}

void APFThermalCableHologram::OnInvalidHitResult()
{
	ClearUpgrade();
	Super::OnInvalidHitResult();
}

bool APFThermalCableHologram::DoMultiStepPlacement(bool isInputFromARelease)
{
	return UpgradedCable ? true : Super::DoMultiStepPlacement(isInputFromARelease);
}

bool APFThermalCableHologram::CanTakeNextBuildStep() const
{
	return UpgradedCable ? true : Super::CanTakeNextBuildStep();
}

void APFThermalCableHologram::PostHologramPlacement(const FHitResult& hitResult, bool callForChildren)
{
	Super::PostHologramPlacement(hitResult, callForChildren);
	if (!UpgradedCable) { return; }
	for (AFGHologram* Child : GetHologramChildren()) { if (Child && !Child->IsDisabled()) { Child->SetDisabled(true); } }
}

void APFThermalCableHologram::GetIgnoredClearanceActors(TSet<AActor*>& ignoredActors) const
{
	Super::GetIgnoredClearanceActors(ignoredActors);
	if (UpgradedCable) { ignoredActors.Add(UpgradedCable.Get()); }
}

bool APFThermalCableHologram::ShouldIgnoreClearanceCheckForActor(AActor* actor) const
{
	return UpgradedCable ? true : Super::ShouldIgnoreClearanceCheckForActor(actor);
}

void APFThermalCableHologram::CheckValidPlacement()
{
	// Même tracé que le câble remplacé, déjà accepté quand il a été posé.
	if (!UpgradedCable) { Super::CheckValidPlacement(); }
}
