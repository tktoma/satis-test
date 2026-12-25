#include "Trains/PFFluidTanks.h"
#include "Core/PFBalance.h"
#include "Core/PFPrivateHook.h"
#include "Trains/PFTrains.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "FGFreightWagon.h"
#include "FGInventoryComponent.h"
#include "FGPipeConnectionComponent.h"
#include "Resources/FGItemDescriptor.h"
#include "UObject/UnrealType.h"
#include <atomic>

namespace
{
	struct FRateTag { using Type = void (AFGBuildableTrainPlatformCargo::*)(int32); };
	struct FPulledTag { using Type = int32 AFGBuildableTrainPlatformCargo::*; };
	struct FPushedTag { using Type = int32 AFGBuildableTrainPlatformCargo::*; };
}
// Définies par TPFPrivateMember, instancié plus bas.
FRateTag::Type PFPrivateMember(FRateTag);
FPulledTag::Type PFPrivateMember(FPulledTag);
FPushedTag::Type PFPrivateMember(FPushedTag);

namespace
{
	using FView = FPFFluidTanks::FView;
	constexpr int32 NumTanks = FPFFluidTanks::Num;

	/** Accès aux réglages protégés du quai. Jamais instanciée. */
	struct FPFCargoAccess : public AFGBuildableTrainPlatformCargo
	{
		using FPipes = TArray<TObjectPtr<UFGPipeConnectionComponent>>;
		static const FPipes& Inputs(const AFGBuildableTrainPlatformCargo* Platform) { return Platform->*(&FPFCargoAccess::mPipeInputConnections); }
		static const FPipes& Outputs(const AFGBuildableTrainPlatformCargo* Platform) { return Platform->*(&FPFCargoAccess::mPipeOutputConnections); }
		static EFreightCargoType CargoType(const AFGBuildableTrainPlatformCargo* Platform) { return Platform->*(&FPFCargoAccess::mFreightCargoType); }
		static const TArray<TSubclassOf<UFGItemDescriptor>>& Filter(const AFGBuildableTrainPlatformCargo* Platform, bool bLoad)
		{
			return bLoad ? Platform->*(&FPFCargoAccess::mLoadItemFilter) : Platform->*(&FPFCargoAccess::mUnloadItemFilter);
		}
		static void SetLoad(AFGBuildableTrainPlatformCargo* Platform, bool bAny, bool bFull)
		{
			FPFCargoAccess* Self = static_cast<FPFCargoAccess*>(Platform);
			Self->mCanLoadAny = bAny;
			Self->mIsFullLoad = bFull;
		}
		static void SetUnload(AFGBuildableTrainPlatformCargo* Platform, bool bAny, bool bFull)
		{
			FPFCargoAccess* Self = static_cast<FPFCargoAccess*>(Platform);
			Self->mCanUnloadAny = bAny;
			Self->mIsFullUnload = bFull;
		}
		static void SetStatus(AFGBuildableTrainPlatformCargo* Platform, bool bFull, bool bEmpty, bool bTotal)
		{
			FPFCargoAccess* Self = static_cast<FPFCargoAccess*>(Platform);
			Self->mIsFreightFull = bFull;
			Self->mIsFreightEmpty = bEmpty;
			Self->mCanDoTotalTransfer = bTotal;
		}
	};

	FView ReadInventory(const UFGInventoryComponent* Inventory, int32 Count, int32 Capacity)
	{
		FView View;
		View.Count = Count;
		View.Capacity = Capacity;
		const int32 Slots = Inventory ? FMath::Min(Inventory->GetSizeLinear(), Count) : 0;
		for (int32 i = 0; i < Slots; ++i)
		{
			FInventoryStack Stack;
			if (!Inventory->GetStackFromIndex(i, Stack) || !Stack.HasItems()) { continue; }
			View.Tanks[i].Fluid = Stack.Item.GetItemClass().Get();
			View.Tanks[i].Amount = Stack.NumItems;
		}
		return View;
	}

	FView ReadWagon(const AFGFreightWagon* Wagon) { return ReadInventory(Wagon->GetFreightInventory(), FPFTrains::IsWagonMk2(Wagon) ? NumTanks : 1, Wagon->GetScaledFluidStackSize()); }
	FView ReadPlatform(const AFGBuildableTrainPlatformCargo* Platform) { return ReadInventory(Platform->GetInventory(), FPFFluidTanks::IsPlatformMk2(Platform) ? NumTanks : 1, Platform->GetScaledFluidStackSize()); }

	/** Quai et wagon à traiter ici : du fluide, et au moins l'un des deux en Mk2. */
	AFGFreightWagon* HandledWagon(const AFGBuildableTrainPlatformCargo* Platform)
	{
		if (!Platform || FPFCargoAccess::CargoType(Platform) != EFreightCargoType::FCT_Liquid) { return nullptr; }
		AFGFreightWagon* Wagon = Cast<AFGFreightWagon>(Platform->GetDockedActor());
		return Wagon && (FPFFluidTanks::IsPlatformMk2(Platform) || FPFTrains::IsWagonMk2(Wagon)) ? Wagon : nullptr;
	}

	struct FMove
	{
		int32 From = 0;
		int32 To = 0;
		int32 Amount = 0;
		UClass* Fluid = nullptr;
	};

	/** Ce qui passe d'un côté à l'autre. From et To sont mis à jour. bReserved : cuve d'arrivée gardée pour le fluide de son propre tuyau. */
	int32 Plan(FView& From, FView& To, const TArray<TSubclassOf<UFGItemDescriptor>>& Filter, const bool (&bReserved)[NumTanks], bool bSpread, TArray<FMove>& Moves)
	{
		const FView Start = From;
		int32 Total = 0;
		auto Allowed = [&Filter](const UClass* Fluid)
		{
			return Fluid && Filter.ContainsByPredicate([Fluid](const TSubclassOf<UFGItemDescriptor>& Item) { return Item && Fluid->IsChildOf(Item.Get()); });
		};
		auto Move = [&](int32 i, int32 j, int32 Most)
		{
			FPFFluidTanks::FTank& Source = From.Tanks[i];
			FPFFluidTanks::FTank& Target = To.Tanks[j];
			const int32 Amount = FMath::Min3(Source.Amount, To.Capacity - Target.Amount, Most);
			if (Amount <= 0) { return; }
			Moves.Add({ i, j, Amount, Source.Fluid });
			Target.Fluid = Source.Fluid;
			Target.Amount += Amount;
			Source.Amount -= Amount;
			Total += Amount;
		};
		auto Fits = [&](int32 i, int32 j) { return To.Tanks[j].Amount == 0 || To.Tanks[j].Fluid == From.Tanks[i].Fluid; };
		constexpr int32 All = TNumericLimits<int32>::Max();

		// Wagon du jeu dans un quai Mk2 : un seul fluide, réparti pour servir toutes les sorties.
		if (bSpread && Allowed(From.Tanks[0].Fluid))
		{
			for (int32 Pass = 0; Pass < NumTanks && From.Tanks[0].Amount > 0; ++Pass)
			{
				int32 Open = 0;
				for (int32 j = 0; j < NumTanks; ++j) { Open += Fits(0, j) && To.Tanks[j].Amount < To.Capacity ? 1 : 0; }
				if (Open == 0) { break; }
				const int32 Share = FMath::DivideAndRoundUp(From.Tanks[0].Amount, Open);
				for (int32 j = 0; j < NumTanks; ++j) { if (Fits(0, j)) { Move(0, j, Share); } }
			}
			return Total;
		}

		for (int32 i = 0; i < From.Count; ++i)                  // 1. chacun dans sa cuve
		{
			if (i < To.Count && Allowed(From.Tanks[i].Fluid) && Fits(i, i)) { Move(i, i, All); }
		}
		for (int32 i = 0; i < From.Count; ++i)                  // 2. puis dans les autres cuves du même fluide
		{
			if (!Allowed(From.Tanks[i].Fluid)) { continue; }
			for (int32 j = 0; j < To.Count; ++j) { if (To.Tanks[j].Amount > 0 && Fits(i, j)) { Move(i, j, All); } }
		}
		for (int32 i = 0; i < From.Count; ++i)                  // 3. puis dans les cuves vides que personne n'attend
		{
			if (!Allowed(From.Tanks[i].Fluid)) { continue; }
			for (int32 j = 0; j < To.Count; ++j)
			{
				const bool bWanted = From.Count > 1 && To.Count > 1 && Start.Tanks[j].Amount > 0 && Start.Tanks[j].Fluid != From.Tanks[i].Fluid;
				if (To.Tanks[j].Amount == 0 && !bReserved[j] && !bWanted) { Move(i, j, All); }
			}
		}
		return Total;
	}

	/** Chargement (quai → wagon) ou déchargement prévu ; From et To sortent dans l'état d'après. */
	int32 PlanFor(const AFGBuildableTrainPlatformCargo* Platform, const AFGFreightWagon* Wagon, bool bLoad, FView& From, FView& To, TArray<FMove>& Moves)
	{
		const FView Quay = ReadPlatform(Platform);
		From = bLoad ? Quay : ReadWagon(Wagon);
		To = bLoad ? ReadWagon(Wagon) : Quay;
		bool bReserved[NumTanks] = {};
		if (Quay.Count == NumTanks)
		{
			for (int32 i = 0; i < NumTanks; ++i)
			{
				// Chargement : tuyau branché mais cuve vide, son fluide va arriver. Déchargement : cette sortie attend son propre fluide.
				bReserved[i] = bLoad ? Quay.Tanks[i].Amount == 0 && FPFFluidTanks::IsPiped(Platform, i, true) : FPFFluidTanks::IsPiped(Platform, i, false);
			}
		}
		const bool bSpread = !bLoad && From.Count == 1 && To.Count == NumTanks;
		return Plan(From, To, FPFCargoAccess::Filter(Platform, bLoad), bReserved, bSpread, Moves);
	}

	/** Plus rien ne peut entrer dans ce wagon à ce quai : chaque cuve est pleine, ou prise par un autre fluide que celui du quai. */
	bool IsFull(const FView& Wagon, const FView& Quay)
	{
		for (int32 i = 0; i < Wagon.Count; ++i)
		{
			const FPFFluidTanks::FTank& Tank = Wagon.Tanks[i];
			if (Tank.Amount >= Wagon.Capacity) { continue; }
			const FPFFluidTanks::FTank& Source = Quay.Tanks[Quay.Count == NumTanks && Wagon.Count == NumTanks ? i : 0];
			if (Tank.Amount == 0 || Source.Amount == 0 || Source.Fluid == Tank.Fluid) { return false; }
		}
		return true;
	}

	/** Tuyau qui s'occupe de chaque cuve : le sien s'il est branché, sinon l'un des autres, chacun son tour. -1 : aucun tuyau branché. */
	void Owners(const FPFCargoAccess::FPipes& Pipes, int32 (&OutOwner)[NumTanks])
	{
		bool bConnected[NumTanks] = {};
		for (UFGPipeConnectionComponent* Pipe : Pipes)
		{
			const int32 Index = Pipe ? Pipe->GetInventoryAccessIndex() : INDEX_NONE;
			if (Index >= 0 && Index < NumTanks && Pipe->IsConnected()) { bConnected[Index] = true; }
		}
		int32 List[NumTanks];
		int32 Count = 0;
		for (int32 i = 0; i < NumTanks; ++i) { if (bConnected[i]) { List[Count++] = i; } }
		int32 Turn = 0;
		for (int32 i = 0; i < NumTanks; ++i) { OutOwner[i] = bConnected[i] ? i : (Count > 0 ? List[Turn++ % Count] : INDEX_NONE); }
	}

	/** Quai occupé par la grue : le jeu ferme les tuyaux dans ces états. */
	bool IsBusy(const AFGBuildableTrainPlatformCargo* Platform)
	{
		const uint8 Status = static_cast<uint8>(Platform->GetDockingStatus());
		return Status >= 1 && Status <= 4;
	}

	// ------------------------------------------------------------ Fonctions et variables privées du jeu
	using FCargoScope = TCallScope<void(*)(AFGBuildableTrainPlatformCargo*)>;

	struct FEvaluateTag
	{
		using Type = void (AFGBuildableTrainPlatformCargo::*)();
		static const TCHAR* Name() { return TEXT("AFGBuildableTrainPlatformCargo::EvaluateFreightInventoryStatus"); }
		/** Le wagon est-il plein, vide, et tout peut-il passer ? (règles « charger entièrement » des horaires) */
		static void Before(FCargoScope& Scope, AFGBuildableTrainPlatformCargo* Self)
		{
			const AFGFreightWagon* Wagon = HandledWagon(Self);
			if (!Wagon) { return; }
			const bool bLoad = Self->GetIsInLoadMode();
			const FView Now = ReadWagon(Wagon);
			const FView Quay = ReadPlatform(Self);
			FView From, To;
			TArray<FMove> Moves;
			PlanFor(Self, Wagon, bLoad, From, To, Moves);
			FPFCargoAccess::SetStatus(Self, IsFull(Now, Quay), Now.IsEmpty(), bLoad ? IsFull(To, Quay) : From.IsEmpty());
			Scope.Cancel();
		}
	};

	struct FLoadTag
	{
		using Type = void (AFGBuildableTrainPlatformCargo::*)();
		static const TCHAR* Name() { return TEXT("AFGBuildableTrainPlatformCargo::UpdateLoadSettings"); }
		static void Before(FCargoScope& Scope, AFGBuildableTrainPlatformCargo* Self)
		{
			AFGFreightWagon* Wagon = HandledWagon(Self);
			if (!Wagon || !Self->GetIsInLoadMode()) { return; }
			FView From, To;
			TArray<FMove> Moves;
			const bool bEmpty = ReadWagon(Wagon).IsEmpty();
			const bool bAny = PlanFor(Self, Wagon, true, From, To, Moves) > 0;
			FPFCargoAccess::SetLoad(Self, bAny, bAny && bEmpty);
			if (bAny && Wagon->GetFreightCargoType() == EFreightCargoType::FCT_NONE) { Wagon->SetTransitoryCargoType(EFreightCargoType::FCT_Liquid); }
			Scope.Cancel();
		}
	};

	struct FUnloadTag
	{
		using Type = void (AFGBuildableTrainPlatformCargo::*)();
		static const TCHAR* Name() { return TEXT("AFGBuildableTrainPlatformCargo::UpdateUnloadSettings"); }
		static void Before(FCargoScope& Scope, AFGBuildableTrainPlatformCargo* Self)
		{
			const AFGFreightWagon* Wagon = HandledWagon(Self);
			if (!Wagon || Self->GetIsInLoadMode()) { return; }
			FView From, To;
			TArray<FMove> Moves;
			const bool bAny = PlanFor(Self, Wagon, false, From, To, Moves) > 0;
			FPFCargoAccess::SetUnload(Self, bAny, bAny && From.IsEmpty());
			Scope.Cancel();
		}
	};

	struct FTransferTag
	{
		using Type = void (AFGBuildableTrainPlatformCargo::*)(UFGInventoryComponent*, UFGInventoryComponent*);
		using FScope = TCallScope<void(*)(AFGBuildableTrainPlatformCargo*, UFGInventoryComponent*, UFGInventoryComponent*)>;
		static const TCHAR* Name() { return TEXT("AFGBuildableTrainPlatformCargo::TransferInventory"); }
		static void Before(FScope& Scope, AFGBuildableTrainPlatformCargo* Self, UFGInventoryComponent* From, UFGInventoryComponent* To)
		{
			AFGFreightWagon* Wagon = From && To ? HandledWagon(Self) : nullptr;
			if (!Wagon) { return; }
			const bool bLoad = To == Wagon->GetFreightInventory();
			if (bLoad) { Wagon->UpdateFreightCargoType(EFreightCargoType::FCT_Liquid); }       // le wagon devient une citerne avant de recevoir
			FView Source, Target;
			TArray<FMove> Moves;
			PlanFor(Self, Wagon, bLoad, Source, Target, Moves);
			int32 Total = 0;
			for (const FMove& Step : Moves)
			{
				const int32 Added = To->AddStackToIndex(Step.To, FInventoryStack(Step.Amount, TSubclassOf<UFGItemDescriptor>(Step.Fluid)), true);
				if (Added <= 0) { continue; }
				From->RemoveFromIndex(Step.From, Added);
				Total += Added;
			}
			Wagon->UpdateFreightPayloadMass();
			(Self->*PFPrivateMember(FRateTag()))(Total);
			static const FBoolProperty* Pending = FindFProperty<FBoolProperty>(AFGBuildableTrainPlatformCargo::StaticClass(), TEXT("mShouldExecuteLoadOrUnload"));
			if (Pending) { Pending->SetPropertyValue_InContainer(Self, false); }
			Scope.Cancel();
		}
	};

	struct FFilledTag
	{
		using Type = float (AFGFreightWagon::*)() const;
		using FScope = TCallScope<float(*)(const AFGFreightWagon*)>;
		static const TCHAR* Name() { return TEXT("AFGFreightWagon::GetInventoryFilledPercentage"); }
		/** Remplissage, donc poids : les quatre cuves comptent. */
		static void Before(FScope& Scope, const AFGFreightWagon* Self)
		{
			if (!FPFTrains::IsWagonMk2(Self) || Self->GetFreightCargoType() != EFreightCargoType::FCT_Liquid) { return; }
			const FView View = ReadWagon(Self);
			Scope.Override(View.Capacity > 0 ? static_cast<float>(View.Total()) / (static_cast<float>(View.Capacity) * NumTanks) : 0.f);
		}
	};

}

// Définies par TPFPrivateHook, instancié juste après.
void PFInstallPrivateHook(FEvaluateTag);
void PFInstallPrivateHook(FLoadTag);
void PFInstallPrivateHook(FUnloadTag);
void PFInstallPrivateHook(FTransferTag);
void PFInstallPrivateHook(FFilledTag);

template struct TPFPrivateHook<FEvaluateTag, &AFGBuildableTrainPlatformCargo::EvaluateFreightInventoryStatus>;
template struct TPFPrivateHook<FLoadTag, &AFGBuildableTrainPlatformCargo::UpdateLoadSettings>;
template struct TPFPrivateHook<FUnloadTag, &AFGBuildableTrainPlatformCargo::UpdateUnloadSettings>;
template struct TPFPrivateHook<FTransferTag, &AFGBuildableTrainPlatformCargo::TransferInventory>;
template struct TPFPrivateHook<FFilledTag, &AFGFreightWagon::GetInventoryFilledPercentage>;
template struct TPFPrivateMember<FRateTag, &AFGBuildableTrainPlatformCargo::UpdateItemTransferRate>;
template struct TPFPrivateMember<FPulledTag, &AFGBuildableTrainPlatformCargo::mFluidPulledLastProducingTick>;
template struct TPFPrivateMember<FPushedTag, &AFGBuildableTrainPlatformCargo::mFluidPushedLastProducingTick>;

// ---------------------------------------------------------------- Wagon
struct FPFTankWagonHook
{
	/** Le jeu met une seule case dès qu'un wagon porte un fluide : le wagon Mk2 en garde quatre. */
	static void UpdateType(TCallScope<void(*)(AFGFreightWagon*, EFreightCargoType)>& Scope, AFGFreightWagon* Self, EFreightCargoType ForceType)
	{
		if (!FPFTrains::IsWagonMk2(Self)) { return; }
		static const FProperty* TypeProp = FindFProperty<FProperty>(AFGFreightWagon::StaticClass(), TEXT("mFreightCargoType"));
		UFGInventoryComponent* Inventory = Self->GetFreightInventory();
		if (!TypeProp || !Inventory) { return; }
		Scope.Cancel();
		EFreightCargoType& Type = *TypeProp->ContainerPtrToValuePtr<EFreightCargoType>(Self);
		Self->SetTransitoryCargoType(EFreightCargoType::FCT_NONE);

		EResourceForm Form = EResourceForm::RF_INVALID;
		for (int32 i = 0; i < Inventory->GetSizeLinear() && Form == EResourceForm::RF_INVALID; ++i)
		{
			FInventoryStack Stack;
			if (Inventory->GetStackFromIndex(i, Stack) && Stack.HasItems()) { Form = UFGItemDescriptor::GetForm(Stack.Item.GetItemClass()); }
		}
		if (ForceType == EFreightCargoType::FCT_NONE)
		{
			if (Form == EResourceForm::RF_INVALID) { Type = EFreightCargoType::FCT_NONE; return; }
			Type = Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS ? EFreightCargoType::FCT_Liquid : EFreightCargoType::FCT_Standard;
		}
		else if (Form == EResourceForm::RF_INVALID) { Type = ForceType; }        // un wagon qui contient déjà quelque chose garde son type

		if (!Self->HasAuthority()) { return; }
		if (Type == EFreightCargoType::FCT_Liquid) { FPFFluidTanks::Prepare(Inventory, Self->GetScaledFluidStackSize()); }
		else if (Inventory->GetSizeLinear() != PFBalance::WagonMk2Slots)
		{
			for (int32 i = 0; i < FMath::Min(NumTanks, Inventory->GetSizeLinear()); ++i) { Inventory->RemoveArbitrarySlotSize(i); }
			Inventory->Resize(PFBalance::WagonMk2Slots);
		}
	}

	static void Install()
	{
		SUBSCRIBE_METHOD(AFGFreightWagon::UpdateFreightCargoType, &FPFTankWagonHook::UpdateType);
	}
};

// ---------------------------------------------------------------- Quai
struct FPFTankPlatformHook : public AFGBuildableTrainPlatformCargo
{
	/** Chaque tuyau reçoit le numéro de sa cuve (PipeFactoryInput0 à 3, PipeFactoryOutput0 à 3). */
	static void Number(const FPFCargoAccess::FPipes& Pipes)
	{
		for (UFGPipeConnectionComponent* Pipe : Pipes)
		{
			if (!Pipe) { continue; }
			const FString Name = Pipe->GetName();
			int32 At = 0;
			while (At < Name.Len() && !FChar::IsDigit(Name[At])) { ++At; }
			const int32 Index = At < Name.Len() ? Name[At] - TEXT('0') : 0;
			Pipe->SetInventoryAccessIndex(Index < NumTanks ? Index : 0);
		}
	}

	static void Pull(AFGBuildableTrainPlatformCargo* Self, float DeltaTime)
	{
		UFGInventoryComponent* Inventory = Self->GetInventory();
		if (!Inventory || Inventory->GetSizeLinear() < NumTanks) { return; }
		const FPFCargoAccess::FPipes& Pipes = FPFCargoAccess::Inputs(Self);
		int32 PipeOf[NumTanks];
		Owners(Pipes, PipeOf);
		for (UFGPipeConnectionComponent* Pipe : Pipes)
		{
			const int32 Index = Pipe ? Pipe->GetInventoryAccessIndex() : INDEX_NONE;
			if (Index < 0 || Index >= NumTanks || PipeOf[Index] != Index || !Pipe->IsConnected()) { continue; }
			const FView View = ReadPlatform(Self);
			int32 Target = Index;
			const FPFFluidTanks::FTank& Own = View.Tanks[Index];
			if (Own.Amount > 0)
			{
				// Même fluide : la moins remplie de ses cuves, pour qu'elles montent ensemble.
				for (int32 i = 0; i < NumTanks; ++i)
				{
					const bool bUsable = PipeOf[i] == Index && (View.Tanks[i].Amount == 0 || View.Tanks[i].Fluid == Own.Fluid);
					if (bUsable && View.Tanks[i].Amount < View.Tanks[Target].Amount) { Target = i; }
				}
			}
			const int32 Room = View.Capacity - View.Tanks[Target].Amount;
			if (Room <= 0) { continue; }
			FInventoryStack Stack;
			if (Pipe->Factory_PullPipeInput(DeltaTime, Stack, TSubclassOf<UFGItemDescriptor>(Own.Amount > 0 ? Own.Fluid : nullptr), Room) && Stack.HasItems())
			{
				Self->*PFPrivateMember(FPulledTag()) += Stack.NumItems;
				Inventory->AddStackToIndex(Target, Stack, false);
			}
		}
	}

	static void Push(AFGBuildableTrainPlatformCargo* Self, float DeltaTime)
	{
		UFGInventoryComponent* Inventory = Self->GetInventory();
		if (!Inventory || Inventory->GetSizeLinear() < NumTanks) { return; }
		const FPFCargoAccess::FPipes& Pipes = FPFCargoAccess::Outputs(Self);
		int32 PipeOf[NumTanks];
		Owners(Pipes, PipeOf);
		for (UFGPipeConnectionComponent* Pipe : Pipes)
		{
			const int32 Index = Pipe ? Pipe->GetInventoryAccessIndex() : INDEX_NONE;
			if (Index < 0 || Index >= NumTanks || PipeOf[Index] != Index || !Pipe->IsConnected()) { continue; }
			const FView View = ReadPlatform(Self);
			// Un tuyau garde son fluide : celui de sa cuve, sinon celui qu'il contient déjà, sinon la première de ses cuves qui en a.
			const UClass* Fluid = View.Tanks[Index].Amount > 0 ? View.Tanks[Index].Fluid : Pipe->GetFluidDescriptor().Get();
			int32 Source = INDEX_NONE;
			for (int32 i = 0; i < NumTanks; ++i)
			{
				if (PipeOf[i] != Index || View.Tanks[i].Amount <= 0) { continue; }
				if (!Fluid) { Fluid = View.Tanks[i].Fluid; }
				if (View.Tanks[i].Fluid == Fluid && (Source == INDEX_NONE || View.Tanks[i].Amount > View.Tanks[Source].Amount)) { Source = i; }
			}
			FInventoryStack Stack;
			if (Source == INDEX_NONE || !Inventory->GetStackFromIndex(Source, Stack)) { continue; }
			const int32 Pushed = Pipe->Factory_PushPipeOutput(DeltaTime, Stack);
			if (Pushed > 0)
			{
				Self->*PFPrivateMember(FPushedTag()) += Pushed;
				Inventory->RemoveFromIndex(Source, Pushed);
			}
		}
	}

	static void Install()
	{
		AFGBuildableTrainPlatformCargo* Sample = GetMutableDefault<AFGBuildableTrainPlatformCargo>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFTankPlatformHook::BeginPlay, Sample,
			[](AFGBuildableTrainPlatformCargo* Self)
			{
				if (!FPFFluidTanks::IsPlatformMk2(Self)) { return; }
				Number(FPFCargoAccess::Inputs(Self));
				Number(FPFCargoAccess::Outputs(Self));
				if (Self->HasAuthority()) { FPFFluidTanks::Prepare(Self->GetInventory(), Self->GetScaledFluidStackSize()); }
			});
		SUBSCRIBE_METHOD_VIRTUAL(FPFTankPlatformHook::Factory_PullPipeInput_Implementation, Sample,
			[](auto& Scope, AFGBuildableTrainPlatformCargo* Self, float DeltaTime)
			{
				if (!FPFFluidTanks::IsPlatformMk2(Self)) { return; }
				if (!IsBusy(Self)) { Pull(Self, DeltaTime); }
				Scope.Cancel();
			});
		SUBSCRIBE_METHOD_VIRTUAL(FPFTankPlatformHook::Factory_PushPipeOutput_Implementation, Sample,
			[](auto& Scope, AFGBuildableTrainPlatformCargo* Self, float DeltaTime)
			{
				if (!FPFFluidTanks::IsPlatformMk2(Self)) { return; }
				if (!IsBusy(Self)) { Push(Self, DeltaTime); }
				Scope.Cancel();
			});
	}
};

// ---------------------------------------------------------------- Interface
int32 FPFFluidTanks::FView::Total() const
{
	int32 Sum = 0;
	for (int32 i = 0; i < Count; ++i) { Sum += Tanks[i].Amount; }
	return Sum;
}

void FPFFluidTanks::InstallHooks()
{
	PFInstallPrivateHook(FEvaluateTag());
	PFInstallPrivateHook(FLoadTag());
	PFInstallPrivateHook(FUnloadTag());
	PFInstallPrivateHook(FTransferTag());
	PFInstallPrivateHook(FFilledTag());
	FPFTankWagonHook::Install();
	FPFTankPlatformHook::Install();
}

bool FPFFluidTanks::IsPlatformMk2(const AActor* Actor)
{
	// Demandé à chaque image par chaque quai, depuis les threads de l'usine : la classe suffit, son nom n'est lu qu'une fois.
	static std::atomic<const UClass*> Known{ nullptr };
	const UClass* Class = Actor ? Actor->GetClass() : nullptr;
	if (!Class) { return false; }
	if (Known.load(std::memory_order_relaxed) == Class) { return true; }
	if (!Class->IsChildOf(AFGBuildableTrainPlatformCargo::StaticClass()) || !Class->GetName().StartsWith(TEXT("Build_QuaiFluideMk2"))) { return false; }
	Known.store(Class, std::memory_order_relaxed);
	return true;
}

bool FPFFluidTanks::HasTanks(const AActor* Holder)
{
	if (IsPlatformMk2(Holder)) { return true; }
	const AFGFreightWagon* Wagon = Cast<AFGFreightWagon>(Holder);
	return Wagon && FPFTrains::IsWagonMk2(Wagon) && Wagon->GetFreightCargoType() == EFreightCargoType::FCT_Liquid;
}

FPFFluidTanks::FView FPFFluidTanks::Read(const AActor* Holder)
{
	if (const AFGFreightWagon* Wagon = Cast<AFGFreightWagon>(Holder)) { return ReadWagon(Wagon); }
	if (const AFGBuildableTrainPlatformCargo* Platform = Cast<AFGBuildableTrainPlatformCargo>(Holder)) { return ReadPlatform(Platform); }
	return FView();
}

bool FPFFluidTanks::IsPiped(const AFGBuildableTrainPlatformCargo* Platform, int32 Tank, bool bInput)
{
	if (!IsPlatformMk2(Platform)) { return false; }
	for (UFGPipeConnectionComponent* Pipe : bInput ? FPFCargoAccess::Inputs(Platform) : FPFCargoAccess::Outputs(Platform))
	{
		if (Pipe && Pipe->GetInventoryAccessIndex() == Tank && Pipe->IsConnected()) { return true; }
	}
	return false;
}

void FPFFluidTanks::Flush(AActor* Holder, int32 Tank)
{
	if (!IsValid(Holder) || !Holder->HasAuthority() || !HasTanks(Holder) || Tank < 0 || Tank >= Num) { return; }
	const AFGFreightWagon* Wagon = Cast<AFGFreightWagon>(Holder);
	const AFGBuildableTrainPlatformCargo* Platform = Cast<AFGBuildableTrainPlatformCargo>(Holder);
	UFGInventoryComponent* Inventory = Wagon ? Wagon->GetFreightInventory() : (Platform ? Platform->GetInventory() : nullptr);
	const FTank Content = Read(Holder).Tanks[Tank];
	if (!Inventory || Content.Amount <= 0 || UFGItemDescriptor::GetRadioactiveDecay(TSubclassOf<UFGItemDescriptor>(Content.Fluid)) > 0.f) { return; }
	Inventory->RemoveFromIndex(Tank, Content.Amount);
}

void FPFFluidTanks::Prepare(UFGInventoryComponent* Inventory, int32 Capacity)
{
	if (!Inventory || Capacity <= 0 || Inventory->GetSizeLinear() <= 0) { return; }
	if (Inventory->GetSizeLinear() != Num) { Inventory->Resize(Num); }
	for (int32 i = 0; i < Num; ++i) { Inventory->AddArbitrarySlotSize(i, Capacity); }

	FInventoryStack First;
	if (!Inventory->GetStackFromIndex(0, First) || !First.HasItems() || First.NumItems <= Capacity) { return; }
	int32 Over = First.NumItems - Capacity;
	const TSubclassOf<UFGItemDescriptor> Fluid = First.Item.GetItemClass();
	Inventory->RemoveFromIndex(0, Over);
	for (int32 i = 1; i < Num && Over > 0; ++i)
	{
		if (Inventory->IsIndexEmpty(i)) { Over -= Inventory->AddStackToIndex(i, FInventoryStack(FMath::Min(Over, Capacity), Fluid), true); }
	}
}
