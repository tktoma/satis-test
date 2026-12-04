#include "Heat/PFHeatHooks.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Patching/NativeHookManager.h"
#include "Hologram/FGPipelineHologram.h"
#include "FGConstructDisqualifier.h"
#include "Components/SplineComponent.h"
#include "Thermal/PFThermal.h"
#include "Content/PFItems.h"
#include "FGFactoryConnectionComponent.h"
#include "FGInventoryComponent.h"

namespace
{
	/** Objet solide créé par le mod (descripteur C++). */
	bool IsModSolid(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item && (Item->IsChildOf(UPFItemBase::StaticClass()) || Item->IsChildOf(UPFResourceBase::StaticClass()))
			&& Item->GetDefaultObject<UFGItemDescriptor>()->Form() == EResourceForm::RF_SOLID;
	}

	/** Vrai si la machine est en arrêt de sécurité (vitesse 0). Lu depuis les threads de production. */
	bool IsShutdown(const AFGBuildableFactory* Factory)
	{
		return APFHeatSubsystem::GetSpeedMultiplier(Factory) <= 0.001f;
	}
}

/*
 * Factory_TickProducing est protégée dans les classes du jeu.
 * On prend son adresse depuis une classe dérivée (accès autorisé), sans jamais l'instancier.
 * Le hook réduit le temps écoulé (dt) passé à la production : une machine à 50 % de vitesse
 * avance deux fois moins vite, une machine en arrêt de sécurité n'avance plus.
 */

struct FPFManufacturerHook : public AFGBuildableManufacturer
{
	/**
	 * Le ramassage sur tapis du jeu ignore les objets du mod (descripteurs C++) : la glace restait
	 * au bout du tapis devant le refroidisseur, alors qu'un conteneur la prenait. Après le ramassage
	 * du jeu, on prend nous-mêmes les ingrédients solides du mod qui manquent (1 objet par entrée et par passage).
	 */
	static void CollectModSolids(AFGBuildableManufacturer* Self)
	{
		const TSubclassOf<UFGRecipe> Recipe = Self ? Self->GetCurrentRecipe() : nullptr;
		UFGInventoryComponent* Input = Self ? Self->GetInputInventory() : nullptr;
		if (!Recipe || !Input) { return; }
		const TArray<FItemAmount>& Ingredients = Recipe->GetDefaultObject<UFGRecipe>()->GetIngredients();
		const TArray<TObjectPtr<UFGFactoryConnectionComponent>>& Connections = Self->*(&FPFManufacturerHook::mFactoryInputConnections);

		for (int32 Index = 0; Index < Ingredients.Num() && Index < Input->GetSizeLinear(); ++Index)
		{
			const TSubclassOf<UFGItemDescriptor> Item = Ingredients[Index].ItemClass;
			if (!IsModSolid(Item)) { continue; }

			FInventoryStack Stack;
			int32 Have = 0;
			if (Input->GetStackFromIndex(Index, Stack) && Stack.HasItems())
			{
				if (Stack.Item.GetItemClass() != Item) { continue; }
				Have = Stack.NumItems;
			}
			// Réserve : 2 cycles de recette, sans dépasser la taille de la case.
			const int32 SlotSize = FMath::Max(Input->GetSlotSize(Index, Item), 1);
			const int32 Wanted = FMath::Min(Ingredients[Index].Amount * 2, SlotSize);

			for (UFGFactoryConnectionComponent* Connection : Connections)
			{
				if (Have >= Wanted) { break; }
				if (!Connection || !Connection->IsConnected()) { continue; }
				FInventoryItem Grabbed;
				float OffsetBeyond = 0.f;
				if (Connection->Factory_GrabOutput(Grabbed, OffsetBeyond, Item) && Grabbed.GetItemClass() == Item)
				{
					Have += Input->AddStackToIndex(Index, FInventoryStack(1, Grabbed.GetItemClass()), true);
				}
			}
		}
	}

	static void Install()
	{
		AFGBuildableManufacturer* Sample = GetMutableDefault<AFGBuildableManufacturer>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFManufacturerHook::Factory_CollectInput_Implementation, Sample,
			[](AFGBuildableManufacturer* Self) { CollectModSolids(Self); });
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableManufacturer* Self, float Dt)
			{
				const float Multiplier = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Multiplier < 0.999f)
				{
					Scope(Self, Dt * Multiplier);
				}
			});

		// Arrêt de sécurité : la machine ne produit plus du tout (animations, sons et
		// consommation électrique s'arrêtent comme pour une machine sans ingrédients).
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableManufacturer* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

struct FPFExtractorHook : public AFGBuildableResourceExtractor
{
	static void Install()
	{
		AFGBuildableResourceExtractor* Sample = GetMutableDefault<AFGBuildableResourceExtractor>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableResourceExtractor* Self, float Dt)
			{
				const float Multiplier = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Multiplier < 0.999f)
				{
					Scope(Self, Dt * Multiplier);
				}
			});

		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableResourceExtractor* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

/** Le puits de fracturation a sa propre version de CanProduce. */
struct FPFFrackingHook : public AFGBuildableFrackingExtractor
{
	static void Install()
	{
		AFGBuildableFrackingExtractor* Sample = GetMutableDefault<AFGBuildableFrackingExtractor>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFFrackingHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableFrackingExtractor* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

/**
 * Câble thermique : un support n'accepte que 2 bouts de câble (point de passage).
 * Le jeu ne passe pas par nos ports pour s'accrocher à un support : on vérifie donc
 * directement dans l'hologramme du câble, à chaque contrôle de placement.
 */
struct FPFPipeHologramHook : public AFGPipelineHologram
{
	static USplineComponent* Spline(AFGPipelineHologram* Hologram)
	{
		return Hologram->*(&FPFPipeHologramHook::mSplineComponent);
	}

	static void Install()
	{
		AFGPipelineHologram* Sample = GetMutableDefault<AFGPipelineHologram>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFPipeHologramHook::CheckValidPlacement, Sample,
			[](AFGPipelineHologram* Self)
			{
				UClass* Built = Self ? Self->GetBuildClass().Get() : nullptr;
				if (!Built || !Built->IsChildOf(APFThermalCable::StaticClass())) { return; }
				USplineComponent* SplineComp = Spline(Self);
				if (!SplineComp || SplineComp->GetNumberOfSplinePoints() < 2) { return; }

				const int32 Last = SplineComp->GetNumberOfSplinePoints() - 1;
				for (const int32 Point : { 0, Last })
				{
					const FVector End = SplineComp->GetLocationAtSplinePoint(Point, ESplineCoordinateSpace::World);
					if (APFThermalCable::CountEndsAt(Self, End) >= 2)
					{
						Self->AddConstructDisqualifier(UFGCDWireTooManyConnections::StaticClass());
						return;
					}
				}
			});
	}
};

void PFHeatHooks::Install()
{
	FPFManufacturerHook::Install();
	FPFExtractorHook::Install();
	FPFFrackingHook::Install();
	FPFPipeHologramHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : hooks de chaleur installés"));
}
