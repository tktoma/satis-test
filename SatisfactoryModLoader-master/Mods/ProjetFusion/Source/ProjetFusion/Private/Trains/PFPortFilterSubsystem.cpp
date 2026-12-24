#include "Trains/PFPortFilterSubsystem.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FGFactoryConnectionComponent.h"
#include "FGInventoryComponent.h"
#include "HAL/CriticalSection.h"
#include <atomic>
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "Resources/FGItemDescriptor.h"
#include "TimerManager.h"

namespace PFPorts
{
	/** Choix d'un quai, lus par les tapis. Le verrou évite que deux sorties prennent le même objet au même instant. */
	struct FEntry
	{
		FCriticalSection Lock;
		const UFGFactoryConnectionComponent* Ports[APFPortFilterSubsystem::NumPorts] = {};
		UClass* Items[APFPortFilterSubsystem::NumPorts] = {};
	};
	using FEntryPtr = TSharedPtr<FEntry, ESPMode::ThreadSafe>;
	using FEntryMap = TMap<const AFGBuildableTrainPlatformCargo*, FEntryPtr>;

	FRWLock& MapLock() { static FRWLock Lock; return Lock; }
	FEntryMap& Entries() { static FEntryMap Map; return Map; }
	std::atomic<int32> NumEntries{ 0 };

	FEntryPtr Find(const AFGBuildableTrainPlatformCargo* Platform)
	{
		if (NumEntries.load(std::memory_order_relaxed) == 0) { return nullptr; }
		FReadScopeLock Read(MapLock());
		const FEntryPtr* Found = Entries().Find(Platform);
		return Found ? *Found : nullptr;
	}

	/** Objet choisi pour cette sortie, ou nullptr (à appeler sous le verrou de l'entrée). */
	UClass* ChosenItem(const FEntry& Entry, const UFGFactoryConnectionComponent* Connection)
	{
		for (int32 i = 0; i < APFPortFilterSubsystem::NumPorts; ++i)
		{
			if (Entry.Ports[i] == Connection && Connection) { return Entry.Items[i]; }
		}
		return nullptr;
	}

	/** Dernière case qui contient cet objet (le jeu vide aussi l'inventaire par la fin), ou -1. */
	int32 FindSlot(const UFGInventoryComponent* Inventory, const UClass* Item, FInventoryStack& OutStack)
	{
		for (int32 Index = Inventory->GetSizeLinear() - 1; Index >= 0; --Index)
		{
			FInventoryStack Stack;
			if (Inventory->GetStackFromIndex(Index, Stack) && Stack.NumItems > 0 && Stack.Item.GetItemClass().Get() == Item)
			{
				OutStack = Stack;
				return Index;
			}
		}
		return INDEX_NONE;
	}
}

struct FPFCargoPlatformHook : public AFGBuildableTrainPlatformCargo
{
	static void Install()
	{
		AFGBuildableTrainPlatformCargo* Sample = GetMutableDefault<AFGBuildableTrainPlatformCargo>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFCargoPlatformHook::Factory_PeekOutput_Implementation, Sample,
			[](auto& Scope, const AFGBuildableTrainPlatformCargo* Self, const UFGFactoryConnectionComponent* Connection, TArray<FInventoryItem>& Items, TSubclassOf<UFGItemDescriptor> Type)
			{
				const PFPorts::FEntryPtr Entry = PFPorts::Find(Self);
				if (!Entry) { return; }
				FScopeLock Guard(&Entry->Lock);
				UClass* Chosen = PFPorts::ChosenItem(*Entry, Connection);
				if (!Chosen) { return; }                       // rien de choisi : le jeu, dans l'ordre de l'inventaire
				// Le jeu répond d'abord : il refuse pendant un chargement ou un déchargement, ou si le quai est vide.
				TArray<FInventoryItem> GameItems;
				const bool bOpen = Scope(Self, Connection, GameItems, Type);
				FInventoryStack Stack;
				const UFGInventoryComponent* Inventory = Self->GetInventory();
				const bool bFound = bOpen && Inventory && PFPorts::FindSlot(Inventory, Chosen, Stack) != INDEX_NONE;
				if (bFound) { Items.Add(Stack.Item); }
				Scope.Override(bFound);
			});
		SUBSCRIBE_METHOD_VIRTUAL(FPFCargoPlatformHook::Factory_GrabOutput_Implementation, Sample,
			[](auto& Scope, AFGBuildableTrainPlatformCargo* Self, UFGFactoryConnectionComponent* Connection, FInventoryItem& Item, float& OffsetBeyond, TSubclassOf<UFGItemDescriptor> Type)
			{
				const PFPorts::FEntryPtr Entry = PFPorts::Find(Self);
				if (!Entry) { return; }
				FScopeLock Guard(&Entry->Lock);
				if (!PFPorts::ChosenItem(*Entry, Connection))
				{
					Scope(Self, Connection, Item, OffsetBeyond, Type);          // sous le même verrou que les sorties réglées
					return;
				}
				UClass* Chosen = PFPorts::ChosenItem(*Entry, Connection);
				bool bTaken = false;
				UFGInventoryComponent* Inventory = Self->GetInventory();
				const ETrainPlatformDockingStatus Status = Self->GetDockingStatus();
				// Mêmes états bloqués que le jeu (quai occupé par la grue).
				const bool bLocked = static_cast<uint8>(Status) >= 1 && static_cast<uint8>(Status) <= 4;
				FInventoryStack Stack;
				const int32 Slot = !bLocked && Inventory ? PFPorts::FindSlot(Inventory, Chosen, Stack) : INDEX_NONE;
				if (Slot != INDEX_NONE)
				{
					Inventory->RemoveFromIndex(Slot, 1);
					Item = Stack.Item;
					OffsetBeyond = 0.f;
					bTaken = true;
				}
				Scope.Override(bTaken);
			});
	}
};

void APFPortFilterSubsystem::InstallHooks()
{
	FPFCargoPlatformHook::Install();
}

APFPortFilterSubsystem::APFPortFilterSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
	PrimaryActorTick.bCanEverTick = false;
}

APFPortFilterSubsystem* APFPortFilterSubsystem::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	TActorIterator<APFPortFilterSubsystem> It(World);
	return It ? *It : nullptr;
}

void APFPortFilterSubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFPortFilterSubsystem, Filters);
}

bool APFPortFilterSubsystem::IsSupported(const AActor* Platform)
{
	return Platform && Platform->GetClass()->GetName().Contains(TEXT("QuaiFretMk2"));
}

void APFPortFilterSubsystem::GetOutputs(const AFGBuildableTrainPlatformCargo* Platform, UFGFactoryConnectionComponent* (&OutPorts)[NumPorts])
{
	for (UFGFactoryConnectionComponent*& Port : OutPorts) { Port = nullptr; }
	if (!Platform) { return; }
	TInlineComponentArray<UFGFactoryConnectionComponent*> Connections(Platform);
	for (UFGFactoryConnectionComponent* Connection : Connections)
	{
		if (!Connection || Connection->GetDirection() != EFactoryConnectionDirection::FCD_OUTPUT) { continue; }
		for (int32 i = 0; i < NumPorts; ++i)
		{
			if (Connection->GetName().StartsWith(FString::Printf(TEXT("Output%d"), i))) { OutPorts[i] = Connection; }
		}
	}
}

TSubclassOf<UFGItemDescriptor> APFPortFilterSubsystem::GetFilter(const AFGBuildableTrainPlatformCargo* Platform, int32 Port) const
{
	const FPFPortFilter* Found = Filters.FindByPredicate([Platform](const FPFPortFilter& Filter) { return Filter.Platform.Get() == Platform; });
	return Found && Found->Items.IsValidIndex(Port) ? Found->Items[Port] : TSubclassOf<UFGItemDescriptor>();
}

void APFPortFilterSubsystem::SetFilter(AFGBuildableTrainPlatformCargo* Platform, int32 Port, TSubclassOf<UFGItemDescriptor> Item)
{
	if (!HasAuthority() || !IsValid(Platform) || !IsSupported(Platform) || Port < 0 || Port >= NumPorts) { return; }
	int32 Index = Filters.IndexOfByPredicate([Platform](const FPFPortFilter& Filter) { return Filter.Platform.Get() == Platform; });
	if (Index == INDEX_NONE)
	{
		if (!Item) { return; }
		Index = Filters.AddDefaulted();
		Filters[Index].Platform = Platform;
	}
	Filters[Index].Items.SetNum(NumPorts);
	Filters[Index].Items[Port] = Item;
	const bool bEmpty = !Filters[Index].Items.ContainsByPredicate([](const TSubclassOf<UFGItemDescriptor>& Chosen) { return Chosen != nullptr; });
	if (bEmpty) { Filters.RemoveAt(Index); }
	ForceNetUpdate();
	Publish();
}

void APFPortFilterSubsystem::RemoveGone()
{
	const int32 Removed = Filters.RemoveAll([](const FPFPortFilter& Filter) { return !IsValid(Filter.Platform); });
	if (Removed > 0) { Publish(); }
}

void APFPortFilterSubsystem::Publish() const
{
	PFPorts::FEntryMap Fresh;
	for (const FPFPortFilter& Filter : Filters)
	{
		if (!IsValid(Filter.Platform)) { continue; }
		// Même entrée (donc même verrou) si le quai en avait déjà une.
		PFPorts::FEntryPtr Entry = PFPorts::Find(Filter.Platform);
		if (!Entry) { Entry = MakeShared<PFPorts::FEntry, ESPMode::ThreadSafe>(); }
		UFGFactoryConnectionComponent* Ports[NumPorts];
		GetOutputs(Filter.Platform, Ports);
		{
			FScopeLock Guard(&Entry->Lock);
			for (int32 i = 0; i < NumPorts; ++i)
			{
				Entry->Ports[i] = Ports[i];
				Entry->Items[i] = Filter.Items.IsValidIndex(i) ? Filter.Items[i].Get() : nullptr;
			}
		}
		Fresh.Add(Filter.Platform, Entry);
	}
	FWriteScopeLock Write(PFPorts::MapLock());
	PFPorts::Entries() = MoveTemp(Fresh);
	PFPorts::NumEntries.store(PFPorts::Entries().Num());
}

void APFPortFilterSubsystem::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { return; }
	RemoveGone();
	Publish();
	GetWorldTimerManager().SetTimer(CleanTimer, this, &APFPortFilterSubsystem::RemoveGone, 1.f, true);
	if (Filters.Num() > 0) { UE_LOG(LogProjetFusion, Display, TEXT("[Quais Mk2] %d quai(s) avec des sorties réglées"), Filters.Num()); }
}

void APFPortFilterSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority())
	{
		FWriteScopeLock Write(PFPorts::MapLock());
		PFPorts::Entries().Reset();
		PFPorts::NumEntries.store(0);
	}
	Super::EndPlay(Reason);
}
