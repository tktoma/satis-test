#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "Resources/FGPowerShardDescriptor.h"
#include "FGInventoryComponent.h"

/**
 * Outils partagés pour les Power Shards d'overclock (emplacements, classe du shard,
 * ajout et retrait depuis l'inventaire du joueur). Toutes les modifications se font sur le serveur.
 */
namespace PFShardUtils
{
	/** Accès à la fonction protégée qui liste les emplacements d'un type de shard. */
	struct FSlotAccess : public AFGBuildableFactory
	{
		static void OverclockSlots(const AFGBuildableFactory* Factory, TArray<int32>& OutSlots)
		{
			(Factory->*(&FSlotAccess::GetSlotsForPowerShardType))(EPowerShardType::PST_Overclock, OutSlots);
		}
	};

	inline void OverclockSlots(const AFGBuildableFactory* Factory, TArray<int32>& OutSlots)
	{
		OutSlots.Reset();
		if (IsValid(Factory)) { FSlotAccess::OverclockSlots(Factory, OutSlots); }
	}

	/** Classe du Power Shard du jeu (chargée une fois). */
	inline UClass* ShardClass()
	{
		static TWeakObjectPtr<UClass> Cached;
		if (!Cached.IsValid())
		{
			Cached = LoadClass<UFGPowerShardDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));
		}
		return Cached.Get();
	}

	inline bool IsOverclockShard(TSubclassOf<UFGItemDescriptor> ItemClass)
	{
		return ItemClass && ItemClass->IsChildOf(UFGPowerShardDescriptor::StaticClass())
			&& UFGPowerShardDescriptor::GetPowerShardType(TSubclassOf<UFGPowerShardDescriptor>(*ItemClass)) == EPowerShardType::PST_Overclock;
	}

	/** Prend un shard d'overclock dans l'inventaire du joueur et le pose dans la machine. Vrai si réussi. */
	inline bool AddShard(AFGBuildableFactory* Factory, UFGInventoryComponent* PlayerInventory)
	{
		UFGInventoryComponent* Potential = IsValid(Factory) ? Factory->GetPotentialInventory() : nullptr;
		if (!Potential || !PlayerInventory || !Factory->GetCanChangePotential()) { return false; }

		// Un shard dans l'inventaire du joueur
		int32 SourceIndex = INDEX_NONE;
		TSubclassOf<UFGItemDescriptor> Shard;
		for (int32 Index = 0; Index < PlayerInventory->GetSizeLinear(); ++Index)
		{
			FInventoryStack Stack;
			if (PlayerInventory->GetStackFromIndex(Index, Stack) && Stack.HasItems() && IsOverclockShard(Stack.Item.GetItemClass()))
			{
				SourceIndex = Index;
				Shard = Stack.Item.GetItemClass();
				break;
			}
		}
		if (SourceIndex == INDEX_NONE) { return false; }

		// L'emplacement d'overclock le moins rempli (à égalité, le premier) : les shards se répartissent
		// 1 par emplacement avant d'en mettre un 2e, comme le jeu s'y attend pour son affichage
		// (sinon un emplacement vide apparaît plein et l'inverse).
		TArray<int32> Slots;
		OverclockSlots(Factory, Slots);
		int32 BestSlot = INDEX_NONE;
		int32 BestCount = MAX_int32;
		for (const int32 Slot : Slots)
		{
			if (!Potential->IsValidIndex(Slot)) { continue; }
			FInventoryStack Existing;
			const bool bHasItems = Potential->GetStackFromIndex(Slot, Existing) && Existing.HasItems();
			if (bHasItems && (Existing.Item.GetItemClass() != Shard || Existing.NumItems >= Potential->GetSlotSize(Slot, Shard))) { continue; }
			const int32 Count = bHasItems ? Existing.NumItems : 0;
			if (Count < BestCount) { BestCount = Count; BestSlot = Slot; }
		}
		if (BestSlot != INDEX_NONE && Potential->AddStackToIndex(BestSlot, FInventoryStack(1, Shard)) == 1)
		{
			PlayerInventory->RemoveFromIndex(SourceIndex, 1);
			return true;
		}
		return false;
	}

	/** Retire un shard d'overclock de la machine et le rend au joueur. Vrai si réussi. */
	inline bool RemoveShard(AFGBuildableFactory* Factory, UFGInventoryComponent* PlayerInventory)
	{
		UFGInventoryComponent* Potential = IsValid(Factory) ? Factory->GetPotentialInventory() : nullptr;
		if (!Potential || !PlayerInventory) { return false; }

		// L'emplacement le plus rempli (à égalité, le dernier) : la répartition reste équilibrée.
		TArray<int32> Slots;
		OverclockSlots(Factory, Slots);
		int32 BestSlot = INDEX_NONE;
		int32 BestCount = 0;
		FInventoryStack BestStack;
		for (int32 i = Slots.Num() - 1; i >= 0; --i)
		{
			const int32 Slot = Slots[i];
			FInventoryStack Existing;
			if (!Potential->IsValidIndex(Slot) || !Potential->GetStackFromIndex(Slot, Existing) || !Existing.HasItems()) { continue; }
			if (Existing.NumItems > BestCount) { BestCount = Existing.NumItems; BestSlot = Slot; BestStack = Existing; }
		}
		if (BestSlot == INDEX_NONE) { return false; }

		const FInventoryStack One(1, BestStack.Item.GetItemClass());
		if (!PlayerInventory->HasEnoughSpaceForStack(One)) { return false; }
		Potential->RemoveFromIndex(BestSlot, 1);
		PlayerInventory->AddStack(One);
		return true;
	}
}
