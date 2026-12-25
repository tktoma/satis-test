#include "Thermal/PFHeatHooks.h"
#include "Thermal/PFHeatSubsystem.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableManufacturerVariablePower.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Buildables/FGBuildableTrainPlatform.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Machines/PFFusionReactor.h"
#include "Patching/NativeHookManager.h"
#include "Hologram/FGPipelineHologram.h"
#include "Buildables/FGBuildablePipeline.h"
#include "FGConstructDisqualifier.h"
#include "Components/SplineComponent.h"
#include "Thermal/PFThermal.h"
#include "Content/PFItems.h"
#include "World/PFSitesSubsystem.h"
#include "Resources/FGResourceNode.h"
#include "Machines/PFBuildables.h"
#include "FGFactoryConnectionComponent.h"
#include "FGInventoryComponent.h"
#include "Misc/ScopeLock.h"
#include "FGPowerInfoComponent.h"
#include "HAL/PlatformTime.h"
#include "HAL/ThreadSafeCounter.h"
#include "Equipment/FGObjectScanner.h"
#include "FGOutlineComponent.h"
#include "World/PFZoneBeacon.h"
#include "Space/PFSpaceBuildables.h"

namespace
{
	/** Objet solide créé par le mod (descripteur C++). */
	bool IsModSolid(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item && (Item->IsChildOf(UPFItemBase::StaticClass()) || Item->IsChildOf(UPFResourceBase::StaticClass()))
			&& Item->GetDefaultObject<UFGItemDescriptor>()->Form() == EResourceForm::RF_SOLID;
	}

	/** Vrai si la machine est en arrêt de sécurité (rendement 0). Lu depuis les threads de production. */
	bool IsShutdown(const AFGBuildableFactory* Factory)
	{
		return APFHeatSubsystem::GetSpeedMultiplier(Factory) <= 0.001f;
	}

	/**
	 * Machine du mod qui consomme de l'électricité (PFBalance::GetBuildingPowerMW > 0) mais qui n'est pas alimentée.
	 * Le jeu les faisait tourner sans câble (radiateur le 2026-12-14, collecteur de gaz le 2026-12-15 13:46) :
	 * HasPower() de la machine ne suffit pas, il faut aussi que son info électrique soit reliée et alimentée.
	 * Appelé depuis les threads de production : cache par classe sous verrou, lecture seule ensuite.
	 */
	bool IsModMachineUnpowered(const AFGBuildableFactory* Factory)
	{
		if (Factory->IsA<AFGBuildableTrainPlatform>()) { return false; }   // gare et quais Mk2 : le jeu gère leur courant (23/12)
		static FCriticalSection Lock;
		static TMap<const UClass*, bool> NeedsPower;
		const UClass* Class = Factory->GetClass();
		bool bNeeds = false;
		{
			FScopeLock Guard(&Lock);
			if (const bool* Found = NeedsPower.Find(Class)) { bNeeds = *Found; }
			else
			{
				FString Name = Class->GetName();
				bNeeds = Class->GetPathName().StartsWith(TEXT("/ProjetFusion/")) && Name.RemoveFromStart(TEXT("Build_"))
					&& Name.RemoveFromEnd(TEXT("_C")) && PFBalance::GetBuildingPowerMW(Name) > 0.f;
				NeedsPower.Add(Class, bNeeds);
			}
		}
		if (!bNeeds) { return false; }
		if (!Factory->HasPower()) { return true; }
		const UFGPowerInfoComponent* Info = Factory->GetPowerInfo();
		return Info && !(Info->IsConnected() && Info->HasPower());
	}
}

/**
 * Rendement de surchauffe (2026-12-10, tktoma) : la machine tourne à la vitesse réglée et consomme tous ses ingrédients,
 * mais seule une part de ce qu'elle produit sort. On compte la sortie avant / après le tick de production et on retire
 * la part perdue ; les fractions s'accumulent par machine et par objet (ex. rendement 75 % : 3 tiges tous les 2 cycles de 2).
 * Appelé depuis les threads de production : la dette est protégée par un verrou.
 */
namespace PFYield
{
	/** Quantités par objet. Alias : une virgule dans un argument de macro SUBSCRIBE_METHOD_* coupe l'argument (erreur C4002, 2026-12-11). */
	using FCounts = TMap<UClass*, int32>;
	FCriticalSection DebtLock;
	TMap<TWeakObjectPtr<const AFGBuildableFactory>, TMap<UClass*, float>> Debt;

	void Snapshot(const UFGInventoryComponent* Inventory, TMap<UClass*, int32>& Out)
	{
		TArray<FInventoryStack> Stacks;
		Inventory->GetInventoryStacks(Stacks);
		for (const FInventoryStack& Stack : Stacks)
		{
			if (Stack.HasItems()) { Out.FindOrAdd(Stack.Item.GetItemClass()) += Stack.NumItems; }
		}
	}

	void Apply(const AFGBuildableFactory* Factory, UFGInventoryComponent* Inventory, const TMap<UClass*, int32>& Before, float Yield)
	{
		TMap<UClass*, int32> After;
		Snapshot(Inventory, After);
		for (const TPair<UClass*, int32>& Pair : After)
		{
			const int32 Produced = Pair.Value - Before.FindRef(Pair.Key);
			if (Produced <= 0) { continue; }
			int32 Lost = 0;
			{
				FScopeLock Lock(&DebtLock);
				float& Owed = Debt.FindOrAdd(Factory).FindOrAdd(Pair.Key);
				Owed += Produced * (1.f - FMath::Clamp(Yield, 0.f, 1.f));
				Lost = FMath::Min(FMath::FloorToInt(Owed), Produced);
				Owed -= Lost;
			}
			if (Lost > 0) { Inventory->Remove(Pair.Key, Lost); }
		}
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
	/** Trace limitée à une ligne toutes les 5 s par machine (appelée depuis les threads de production). */
	static bool ShouldTrace(const AActor* Machine)
	{
		static FCriticalSection Lock;
		static TMap<const AActor*, double> LastTrace;
		const double Now = FPlatformTime::Seconds();
		FScopeLock ScopeLock(&Lock);
		double& Last = LastTrace.FindOrAdd(Machine, -100.0);
		if (Now - Last < 5.0) { return false; }
		Last = Now;
		return true;
	}

	/**
	 * Le ramassage sur tapis du jeu ignore les objets du mod (descripteurs C++) : la glace restait
	 * au bout du tapis devant le refroidisseur, alors qu'un conteneur la prenait. À chaque Factory_Tick
	 * de la machine, on prend nous-mêmes les ingrédients solides du mod qui manquent.
	 * Le conteneur prend « n'importe quel objet » (sans filtre) : on fait pareil. On regarde l'objet
	 * en bout de tapis (Peek sans filtre) et on ne le prend (Grab sans filtre) que si c'est le bon.
	 * Le filtre par type du tapis ne reconnaît sans doute pas nos objets (numéro d'affichage emprunté).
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
			FString OtherInSlot;
			if (Input->GetStackFromIndex(Index, Stack) && Stack.HasItems())
			{
				if (Stack.Item.GetItemClass() != Item) { OtherInSlot = GetNameSafe(Stack.Item.GetItemClass()); }
				else { Have = Stack.NumItems; }
			}
			// Comme les machines du jeu : la case se remplit jusqu'à sa taille (pile entière).
			// (Avant : 2 cycles seulement, le tapis attendait devant la machine et semblait bloqué.)
			const int32 SlotSize = FMath::Max(Input->GetSlotSize(Index, Item), 1);
			const int32 Wanted = SlotSize;
			const int32 HaveBefore = Have;

			int32 Connected = 0;
			int32 Added = 0;
			FString Front = TEXT("rien");
			FString GrabResult = TEXT("-");
			if (OtherInSlot.IsEmpty())
			{
				for (UFGFactoryConnectionComponent* Connection : Connections)
				{
					if (!Connection || !Connection->IsConnected()) { continue; }
					++Connected;
					TArray<FInventoryItem> Peeked;
					if (!Connection->Factory_PeekOutput(Peeked, nullptr) || Peeked.Num() == 0) { continue; }
					Front = GetNameSafe(Peeked[0].GetItemClass());
					if (Have >= Wanted) { continue; }
					if (Peeked[0].GetItemClass() != Item) { continue; }
					FInventoryItem Grabbed;
					float OffsetBeyond = 0.f;
					if (!Connection->Factory_GrabOutput(Grabbed, OffsetBeyond, nullptr)) { GrabResult = TEXT("échec"); continue; }
					GrabResult = GetNameSafe(Grabbed.GetItemClass());
					const int32 Num = Input->AddStackToIndex(Index, FInventoryStack(1, Grabbed.GetItemClass()), true);
					Have += Num;
					Added += Num;
				}
			}
			// Le jeu garde en cache « peut produire » : on le prévient qu'un ingrédient est arrivé.
			if (Added > 0)
			{
				(Self->*(&FPFManufacturerHook::InvalidateCacheCanProduce_InputItemAdded))(Item, Added, nullptr);
			}

			if (ShouldTrace(Self))
			{
				// Masqué par défaut (Verbose). Pour le revoir : commande console « Log LogProjetFusion Verbose ».
				UE_LOG(LogProjetFusion, Verbose,
					TEXT("[Tapis] %s : ingrédient %s, case %d (%s), avant %d / voulu %d (taille %d), entrées %d dont %d branchées, en bout de tapis : %s, prise : %s, ajouté %d — production %s (%.0f %%), peut produire %s"),
					*Self->GetName(), *GetNameSafe(Item), Index, OtherInSlot.IsEmpty() ? TEXT("libre") : *FString::Printf(TEXT("occupée par %s"), *OtherInSlot),
					HaveBefore, Wanted, SlotSize, Connections.Num(), Connected, *Front, *GrabResult, Added,
					Self->IsProducing() ? TEXT("en cours") : TEXT("arrêtée"), Self->GetProductionProgress() * 100.f,
					Self->CanProduce() ? TEXT("oui") : TEXT("non"));
			}
		}
	}

	static void Install()
	{
		AFGBuildableManufacturer* Sample = GetMutableDefault<AFGBuildableManufacturer>();
		// Ramassage des solides du mod APRÈS Factory_Tick, et non après Factory_CollectInput : le jeu n'appelle
		// Factory_CollectInput que si mHasSolidInput est vrai, ce qui n'est pas le cas du refroidisseur
		// (log du 2026-12-07 16:38 : hook installé mais jamais appelé). Factory_Tick tourne pour toutes les machines.
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFManufacturerHook::Factory_Tick, Sample,
			[](AFGBuildableFactory* Self, float /*Dt*/)
			{
				if (AFGBuildableManufacturer* Manufacturer = Cast<AFGBuildableManufacturer>(Self))
				{
					CollectModSolids(Manufacturer);
				}
			});
		// « Max Cons. » des machines à consommation variable (25/12, tktoma : « conso plus haute que la max conso ») : catapulte, accumulateur,
		// et l'accélérateur, le convertisseur et l'encodeur du jeu. Au démarrage et à chaque fin de cycle, AFGBuildableFactory annonce comme maximum
		// la consommation du moment, donc celle du début de la courbe. On annonce toujours le vrai maximum. Appelé aussi par les threads de l'usine.
		SUBSCRIBE_METHOD(UFGPowerInfoComponent::SetMaximumTargetConsumption,
			[](auto& Scope, UFGPowerInfoComponent* Self, float Announced)
			{
				const AFGBuildableManufacturerVariablePower* Machine = Self ? Cast<AFGBuildableManufacturerVariablePower>(Self->GetOwner()) : nullptr;
				const float RealMax = Machine ? Machine->GetMaxPowerConsumption() : 0.f;
				if (RealMax <= Announced + 0.01f) { return; }
				static FThreadSafeCounter Written;
				if (Written.Increment() <= 12)
				{
					UE_LOG(LogProjetFusion, Display, TEXT("[Courant] %s : maximum annoncé %.0f MW, corrigé à %.0f MW"), *Machine->GetName(), Announced, RealMax);
				}
				Scope(Self, RealMax);
			});
		// Collecteur de gaz : pas de choix de recette, le menu ne propose que la ressource de l'endroit.
		SUBSCRIBE_METHOD_AFTER(AFGBuildableManufacturer::GetAvailableRecipes,
			[](const AFGBuildableManufacturer* Self, TArray<TSubclassOf<UFGRecipe>>& OutRecipes)
			{
				if (const APFGasCollector* Collector = Cast<APFGasCollector>(Self))
				{
					OutRecipes.Reset();
					OutRecipes.Add(Collector->GetSiteRecipe());
				}
			});
		// Surchauffe : vitesse inchangée (ingrédients consommés au rythme réglé), mais une part de la production est perdue.
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableManufacturer* Self, float Dt)
			{
				const float Yield = APFHeatSubsystem::GetSpeedMultiplier(Self);
				UFGInventoryComponent* Output = Self->GetOutputInventory();
				if (Yield >= 0.999f || !Output) { return; }
				PFYield::FCounts Before;
				PFYield::Snapshot(Output, Before);
				Scope(Self, Dt);
				PFYield::Apply(Self, Output, Before, Yield);
			});

		// Productivité affichée (2026-12-14, tktoma) : le jeu mesure le temps passé à produire, donc 100 % même en surchauffe.
		// On la multiplie par le rendement de chaleur pour qu'elle montre ce qui sort vraiment (ex. 126 °C : 53 %).
		// Implémentation d'AFGBuildableFactory : vaut pour toutes les machines (rendement 1 pour celles qui ne chauffent pas).
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::GetProductivity, Sample,
			[](auto& Scope, const AFGBuildableFactory* Self)
			{
				const float Yield = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Yield >= 0.999f) { return; }
				const float Measured = Scope(Self);
				Scope.Override(Measured * Yield);
			});

		// Arrêt de sécurité : la machine ne produit plus du tout (animations, sons et
		// consommation électrique s'arrêtent comme pour une machine sans ingrédients).
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableManufacturer* Self)
			{
				if (IsShutdown(Self) || IsModMachineUnpowered(Self) || APFMagneticTrap::IsWaitingForTrap(Self)) { Scope.Override(false); }
			});

		// Accumulateur réglé sur l'antimatière : ses tapis de sortie sont fermés dès la première image (au chargement d'une
		// partie, un tapis normal branché dessus aurait sinon le temps de prendre une antimatière). Ensuite : APFSpaceSubsystem.
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFManufacturerHook::BeginPlay, Sample,
			[](AFGBuildableManufacturer* Self)
			{
				if (Self->HasAuthority() && APFMagneticTrap::IsAccumulator(Self)) { APFMagneticTrap::UpdateNormalOutputs(Self); }
			});
	}
};

struct FPFExtractorHook : public AFGBuildableResourceExtractor
{
	static void Install()
	{
		AFGBuildableResourceExtractor* Sample = GetMutableDefault<AFGBuildableResourceExtractor>();
		// Avant le démarrage d'une foreuse : un gisement du mod revenu de la sauvegarde sans ressource la fait planter.
		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::BeginPlay, Sample,
			[](auto& Scope, AFGBuildableResourceExtractor* Self)
			{
				if (AFGResourceNode* Node = Cast<AFGResourceNode>(Self->GetExtractableResource().GetObject()))
				{
					APFSitesSubsystem::RepairNodeResource(Node);
				}
			});
		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableResourceExtractor* Self, float Dt)
			{
				const float Yield = APFHeatSubsystem::GetSpeedMultiplier(Self);
				UFGInventoryComponent* Output = Self->GetOutputInventory();
				if (Yield >= 0.999f || !Output) { return; }
				PFYield::FCounts Before;
				PFYield::Snapshot(Output, Before);
				Scope(Self, Dt);
				PFYield::Apply(Self, Output, Before, Yield);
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
 * Centrales du jeu (2026-12-24, demande de tktoma) : en surchauffe, elles brûlent autant de combustible mais donnent moins de courant,
 * comme une machine qui perd une part de sa production. À 150 °C, arrêt de sécurité. La centrale à fusion a ses propres règles.
 */
struct FPFGeneratorHook : public AFGBuildableGeneratorFuel
{
	static void Install()
	{
		AFGBuildableGeneratorFuel* Sample = GetMutableDefault<AFGBuildableGeneratorFuel>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFGeneratorHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableGenerator* Self)
			{
				if (IsShutdown(Self) && !Self->IsA<APFFusionReactor>()) { Scope.Override(false); }
			});
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFGeneratorHook::Factory_Tick, Sample,
			[](AFGBuildableGeneratorFuel* Self, float /*Dt*/)
			{
				if (!Self->HasAuthority() || Self->IsA<APFFusionReactor>()) { return; }
				static FCriticalSection Lock;
				static TSet<TWeakObjectPtr<const AFGBuildableGeneratorFuel>> Reduced;
				const float Yield = APFHeatSubsystem::GetSpeedMultiplier(Self);
				UFGPowerInfoComponent* Info = Self->GetPowerInfo();
				if (!Info) { return; }
				const TWeakObjectPtr<const AFGBuildableGeneratorFuel> Key(Self);
				if (Yield < 0.999f)
				{
					if (!Self->IsProducing()) { return; }
					Info->SetDynamicProductionCapacity(Self->GetPowerProductionCapacity() * Yield);
					FScopeLock Guard(&Lock);
					Reduced.Add(Key);
					return;
				}
				bool bRestore = false;
				{
					FScopeLock Guard(&Lock);
					bRestore = Reduced.Num() > 0 && Reduced.Remove(Key) > 0;
				}
				if (bRestore && Self->IsProducing()) { Info->SetDynamicProductionCapacity(Self->GetPowerProductionCapacity()); }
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

/**
 * Scanner d'objets : pour la zone d'hélium, portée = toute la carte (demande de tktoma, 2026-12-10) ; la barre de
 * proximité se remplit donc progressivement à l'échelle de la carte. Portée normale du scanner pour tout le reste.
 */
struct FPFObjectScannerHook : public AFGObjectScanner
{
	static void Install()
	{
		AFGObjectScanner* Sample = GetMutableDefault<AFGObjectScanner>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFObjectScannerHook::Tick, Sample,
			[](auto& Scope, AFGObjectScanner* Self, float Dt)
			{
				const AFGObjectScanner* Defaults = Self->GetClass()->GetDefaultObject<AFGObjectScanner>();
				const float Normal = Defaults->*(&FPFObjectScannerHook::mDetectionRange);
				const float Wanted = Self->GetCurrentScannableDescriptor() == UPFDesc_ZoneHelium::StaticClass() ? PFBalance::HeliumScanRange : Normal;
				float& Range = Self->*(&FPFObjectScannerHook::mDetectionRange);
				if (!FMath::IsNearlyEqual(Range, Wanted)) { Range = Wanted; }
			});
	}
};

/** Tuyau Mk3 : débit fixé sur chaque tuyau posé (le réglage du CDO au démarrage ne suffisait pas : la fenêtre du tuyau
 *  affichait toujours 600 m³/min, 2026-12-14). Avant et après le BeginPlay du jeu, qui inscrit le tuyau dans son réseau. */
struct FPFPipelineHook : public AFGBuildablePipeline
{
	static void Install()
	{
		AFGBuildablePipeline* Sample = GetMutableDefault<AFGBuildablePipeline>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFPipelineHook::BeginPlay, Sample,
			[](auto& Scope, AFGBuildablePipeline* Self)
			{
				const bool bMk3 = Self && Self->GetClass()->GetName().StartsWith(TEXT("Build_TuyauMk3"));
				if (bMk3) { Self->mFlowLimit = PFBalance::PipeMk3FlowPerMinute / 60.f; }
				Scope(Self);
				if (bMk3) { Self->mFlowLimit = PFBalance::PipeMk3FlowPerMinute / 60.f; }
			});
	}
};

/**
 * Surlignage des câbles thermiques (2026-12-25, capture de tktoma : bouts droits qui dépassent au démontage). Pour tout tuyau, le jeu ajoute
 * ses « instances légères », des tronçons droits que seul son propre matériau courbe. Le câble a déjà ses vrais maillages, que le jeu
 * surligne aussi : on demande le surlignage sans ces copies. Vaut pour le démontage, le démontage en masse, la peinture et la pose.
 */
struct FPFCableOutlineHook
{
	static void Install()
	{
		SUBSCRIBE_METHOD(UFGOutlineComponent::ShowOutline,
			[](auto& Scope, UFGOutlineComponent* Self, AActor* Actor, EOutlineColor Color, bool bCreateDefaultProxies, bool bOnlyHighlightProxies)
			{
				if (bCreateDefaultProxies && Cast<APFThermalCable>(Actor)) { Scope(Self, Actor, Color, false, false); }
			});
	}
};

void PFHeatHooks::Install()
{
	FPFCableOutlineHook::Install();
	FPFPipelineHook::Install();
	FPFObjectScannerHook::Install();
	FPFManufacturerHook::Install();
	FPFExtractorHook::Install();
	FPFFrackingHook::Install();
	FPFGeneratorHook::Install();
	FPFPipeHologramHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : hooks de chaleur installés"));
}
