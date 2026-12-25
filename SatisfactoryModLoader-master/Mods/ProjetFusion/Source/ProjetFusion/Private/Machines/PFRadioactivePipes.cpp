#include "Machines/PFRadioactivePipes.h"
#include "Core/PFBalance.h"
#include "Core/PFPrivateHook.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildablePipeBase.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "Equipment/FGBuildGunDismantle.h"
#include "FGBlueprintProxy.h"
#include "FGBuildableSubsystem.h"
#include "FGDismantleInterface.h"
#include "FGFluidIntegrantInterface.h"
#include "FGPipeConnectionComponent.h"
#include "FGPipeSubsystem.h"
#include "FGRadioactivitySubsystem.h"
#include "Resources/FGItemDescriptor.h"

namespace
{
	/** Contenu d'un tuyau, d'un réservoir, d'une pompe… */
	struct FContent
	{
		float M3 = 0.f;
		float MaxM3 = 0.f;
		float Decay = 0.f;         // par unité (1 m³ = 1000 unités), comme dans les inventaires
	};

	IFGFluidIntegrantInterface* AsIntegrant(const AActor* Actor) { return Cast<IFGFluidIntegrantInterface>(const_cast<AActor*>(Actor)); }

	bool ReadContent(IFGFluidIntegrantInterface* Integrant, FContent& Out)
	{
		const FFluidBox* Box = Integrant ? Integrant->GetFluidBox() : nullptr;
		if (!Box || Box->Content <= 0.f) { return false; }
		for (const UFGPipeConnectionComponent* Pipe : Integrant->GetPipeConnections())
		{
			const TSubclassOf<UFGItemDescriptor> Fluid = Pipe ? Pipe->GetFluidDescriptor() : TSubclassOf<UFGItemDescriptor>();
			if (!Fluid) { continue; }
			Out.M3 = Box->Content;
			Out.MaxM3 = Box->MaxContent;
			Out.Decay = UFGItemDescriptor::GetRadioactiveDecay(Fluid);
			return Out.Decay > 0.f;
		}
		return false;
	}

	/** Bâtiments parcourus par petits morceaux : une usine de 20 000 bâtiments est vue en deux secondes environ. */
	struct FScanner
	{
		static constexpr int32 PerStep = 1000;
		static constexpr float StepSeconds = 0.1f;
		// Un point d'émission tous les 2 m : l'intensité tombe avec le carré de la distance. À 10 m d'écart (avant le 25/12 au soir),
		// elle était 8 fois plus faible entre deux points que devant l'un d'eux.
		static constexpr float PointSpacing = 200.f;
		static constexpr int32 MaxPoints = 40;

		TWeakObjectPtr<UWorld> World;
		TMap<TWeakObjectPtr<AActor>, float> Live;           // émetteurs posés, et leur force
		TMap<const UClass*, bool> Fluid;                    // cette classe contient-elle du fluide ?
		int32 Cursor = 0;
		float Timer = 0.f;

		void Visit(AFGRadioactivitySubsystem* Radiation, AFGBuildable* Building)
		{
			const UClass* Class = Building->GetClass();
			const bool* Known = Fluid.Find(Class);
			if (!Known) { Known = &Fluid.Add(Class, AsIntegrant(Building) != nullptr); }
			if (!*Known) { return; }
			FContent Content;
			const bool bActive = ReadContent(AsIntegrant(Building), Content) && Content.M3 > 0.05f;
			float* Before = Live.Find(Building);
			if (!bActive)
			{
				if (Before)
				{
					Radiation->RemoveEmitters(Building);
					Live.Remove(Building);
				}
				return;
			}
			// Dans un même réseau, le remplissage change d'un tuyau à l'autre : la zone ne doit pas se creuser pour autant.
			const float Volume = Building->IsA<AFGBuildablePipeBase>() ? FMath::Max(Content.M3, PFBalance::PipeRadiationMinFill * Content.MaxM3) : Content.M3;
			const float Strength = Volume * 1000.f * Content.Decay * PFBalance::PipeRadiationShare;
			if (Before && FMath::Abs(Strength - *Before) < 0.1f * *Before) { return; }
			Live.Add(Building, Strength);

			USceneComponent* Root = Building->GetRootComponent();
			if (!Root) { return; }
			const FTransform Place = Root->GetComponentTransform();
			const AFGBuildablePipeBase* Pipe = Cast<AFGBuildablePipeBase>(Building);
			const USplineComponent* Spline = Pipe ? Pipe->GetSplineComponent() : nullptr;
			const float Length = Spline ? Spline->GetSplineLength() : 0.f;
			const int32 Points = Spline ? FMath::Clamp(FMath::CeilToInt32(Length / PointSpacing), 1, MaxPoints) : 1;
			for (int32 i = 0; i < Points; ++i)
			{
				const FVector Where = Spline ? Spline->GetLocationAtDistanceAlongSpline((i + 0.5f) / Points * Length, ESplineCoordinateSpace::World) : Building->GetComponentsBoundingBox(true).GetCenter();
				Radiation->SetEmitter(Building, Root, Place.InverseTransformPosition(Where), Strength / Points, i);
			}
		}

		void Tick(AFGRadioactivitySubsystem* Radiation, float DeltaTime)
		{
			UWorld* Here = Radiation->GetWorld();
			if (!Here || !Radiation->HasAuthority()) { return; }
			if (World.Get() != Here)
			{
				World = Here;
				Live.Reset();
				Cursor = 0;
			}
			Timer += DeltaTime;
			if (Timer < StepSeconds) { return; }
			Timer = 0.f;
			const AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(Here);
			if (!Buildables) { return; }
			const TArray<AFGBuildable*>& All = Buildables->GetAllBuildablesRef();
			if (Cursor >= All.Num())
			{
				Cursor = 0;
				for (auto It = Live.CreateIterator(); It; ++It) { if (!It.Key().IsValid()) { It.RemoveCurrent(); } }     // démontés : le jeu a déjà retiré leurs radiations
			}
			const int32 End = FMath::Min(Cursor + PerStep, All.Num());
			for (; Cursor < End; ++Cursor) { if (IsValid(All[Cursor])) { Visit(Radiation, All[Cursor]); } }
		}
	};
	FScanner Scanner;

	bool IsTooMuch(const FContent& Content) { return Content.M3 > FMath::Max(PFBalance::RadioactiveResidueM3, Content.MaxM3 * PFBalance::RadioactiveResidueShare); }

	/** Contenu radioactif de tout le réseau, de raccord en raccord (le jeu ne donne pas la liste). S'arrête dès que la limite est passée. */
	float NetworkContent(const AActor* Actor, float Limit)
	{
		TArray<IFGFluidIntegrantInterface*> Open;
		TSet<IFGFluidIntegrantInterface*> Seen;
		float Total = 0.f;
		if (IFGFluidIntegrantInterface* First = AsIntegrant(Actor))
		{
			Open.Add(First);
			Seen.Add(First);
		}
		while (Open.Num() > 0 && Seen.Num() < 5000 && Total <= Limit)
		{
			IFGFluidIntegrantInterface* Here = Open.Pop();
			FContent Content;
			if (ReadContent(Here, Content)) { Total += Content.M3; }
			for (UFGPipeConnectionComponent* Pipe : Here->GetPipeConnections())
			{
				UFGPipeConnectionComponent* Other = Pipe ? Cast<UFGPipeConnectionComponent>(Pipe->GetConnection()) : nullptr;
				IFGFluidIntegrantInterface* Next = Other ? Other->GetFluidIntegrant() : nullptr;
				if (Next && !Seen.Contains(Next))
				{
					Seen.Add(Next);
					Open.Add(Next);
				}
			}
		}
		return Total;
	}

	/** Purge demandée par un joueur : refusée si le contenu est radioactif. */
	template <typename ScopeType>
	void GuardFlush(ScopeType& Scope, const AActor* Actor, bool bNetwork)
	{
		if (PFRadioactivePipes::IsFlushLocked(Actor, bNetwork))
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Radioactivité] purge refusée : %s"), *Actor->GetName());
			Scope.Cancel();
		}
	}

	bool AnyLocked(const UFGBuildGunStateDismantle* Gun)
	{
		if (PFRadioactivePipes::IsLocked(Gun->GetSelectedActor())) { return true; }
		for (const AActor* Actor : Gun->GetPendingDismantleActors()) { if (PFRadioactivePipes::IsLocked(Actor)) { return true; } }
		return false;
	}

	struct FDismantleTag
	{
		using Type = void (UFGBuildGunStateDismantle::*)(AActor*, TArray<AActor*>&, TArray<FInventoryStack>&, bool);
		using FScope = TCallScope<void(*)(UFGBuildGunStateDismantle*, AActor*, TArray<AActor*>&, TArray<FInventoryStack>&, bool)>;
		static const TCHAR* Name() { return TEXT("UFGBuildGunStateDismantle::Internal_DismantleActor"); }
		/** Chez l'hôte, au moment de démonter : la vérification qui compte. */
		static void Before(FScope& Scope, UFGBuildGunStateDismantle* Self, AActor* Actor, TArray<AActor*>& Failed, TArray<FInventoryStack>& Refund, bool bNoCost)
		{
			if (!PFRadioactivePipes::IsLocked(Actor)) { return; }
			Failed.Add(Actor);
			Scope.Cancel();
		}
	};
}

void PFInstallPrivateHook(FDismantleTag);
template struct TPFPrivateHook<FDismantleTag, &UFGBuildGunStateDismantle::Internal_DismantleActor>;

bool PFRadioactivePipes::IsLocked(const AActor* Actor)
{
	if (!IsValid(Actor)) { return false; }
	FContent Content;
	if (ReadContent(AsIntegrant(Actor), Content)) { return IsTooMuch(Content); }
	if (Actor->IsA<AFGBlueprintProxy>())
	{
		TArray<AActor*> Children;
		IFGDismantleInterface::Execute_GetChildDismantleActors(Actor, Children);
		for (const AActor* Child : Children)
		{
			if (IsValid(Child) && ReadContent(AsIntegrant(Child), Content) && IsTooMuch(Content)) { return true; }
		}
	}
	return false;
}

bool PFRadioactivePipes::IsFlushLocked(const AActor* Actor, bool bNetwork)
{
	if (!IsValid(Actor)) { return false; }
	FContent Content;
	if (ReadContent(AsIntegrant(Actor), Content) && IsTooMuch(Content)) { return true; }
	return bNetwork && NetworkContent(Actor, PFBalance::RadioactiveResidueM3) > PFBalance::RadioactiveResidueM3;
}

void PFRadioactivePipes::InstallHooks()
{
	AFGRadioactivitySubsystem* Radiation = GetMutableDefault<AFGRadioactivitySubsystem>();
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGRadioactivitySubsystem::Tick, Radiation,
		[](AFGRadioactivitySubsystem* Self, float DeltaTime) { Scanner.Tick(Self, DeltaTime); });

	SUBSCRIBE_METHOD(AFGPipeSubsystem::FlushIntegrant,
		[](auto& Scope, AFGPipeSubsystem* Self, AActor* Actor) { GuardFlush(Scope, Actor, false); });
	SUBSCRIBE_METHOD(AFGPipeSubsystem::FlushPipeNetworkFromIntegrant,
		[](auto& Scope, AFGPipeSubsystem* Self, AActor* Actor) { GuardFlush(Scope, Actor, true); });

	// Démontage : la raison affichée, puis le refus. CanDismantle du bâtiment n'est pas touché, car le jeu s'en sert aussi pour remplacer un
	// tuyau par un modèle supérieur et pour y poser une vanne.
	SUBSCRIBE_METHOD_AFTER(UFGBuildGunStateDismantle::GetDismantleDisqualifiers,
		[](const UFGBuildGunStateDismantle* Self, TArray<TSubclassOf<UFGConstructDisqualifier>>& Reasons)
		{
			if (AnyLocked(Self)) { Reasons.AddUnique(UPFCDRadioactivePipe::StaticClass()); }
		});
	SUBSCRIBE_METHOD(UFGBuildGunStateDismantle::CanDismantle,
		[](auto& Scope, const UFGBuildGunStateDismantle* Self) { if (AnyLocked(Self)) { Scope.Override(false); } });
	UFGBuildGunStateDismantle* Gun = GetMutableDefault<UFGBuildGunStateDismantle>();
	SUBSCRIBE_METHOD_VIRTUAL(UFGBuildGunStateDismantle::CanBeginBuildGunDelay, Gun,
		[](auto& Scope, const UFGBuildGunStateDismantle* Self) { if (AnyLocked(Self)) { Scope.Override(false); } });
	PFInstallPrivateHook(FDismantleTag());
}
