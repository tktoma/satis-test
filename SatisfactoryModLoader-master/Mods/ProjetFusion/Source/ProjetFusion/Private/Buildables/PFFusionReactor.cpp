#include "Buildables/PFFusionReactor.h"
#include "Content/PFItems.h"
#include "PFBalance.h"
#include "FGPowerInfoComponent.h"
#include "FGInventoryComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "Misc/ScopeLock.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** Réglages imposés par le code (les valeurs du Blueprint sont ignorées, comme pour les autres bâtiments). */
	void ApplyFusionSettings(APFFusionReactor* Reactor, float& PowerProduction, TArray<TSoftClassPtr<UFGItemDescriptor>>& FuelClasses,
		bool& bRequiresSupplemental, TSubclassOf<UFGItemDescriptor>& Supplemental, float& SupplementalRatio, int32& SupplementalLoad)
	{
		PowerProduction = PFBalance::FusionPowerMW;
		FuelClasses = { TSoftClassPtr<UFGItemDescriptor>(UPFDesc_PastilleFusion::StaticClass()) };
		bRequiresSupplemental = true;
		Supplemental = UPFDesc_Helium::StaticClass();
		// Litres par MW et par seconde : 30 m³/min à 2 500 MW = 30000 / 60 / 2500 = 0,2.
		SupplementalRatio = PFBalance::FusionHeliumPerMinute * 1000.f / 60.f / PFBalance::FusionPowerMW;
		SupplementalLoad = 1000; // 1 m³ chargé à la fois
	}
}

APFFusionReactor::APFFusionReactor()
{
	ApplyFusionSettings(this, mPowerProduction, mDefaultFuelClasses, mRequiresSupplementalResource, mSupplementalResourceClass,
		mSupplementalToPowerRatio, mSupplementalLoadAmount);
}

void APFFusionReactor::BeginPlay()
{
	ApplyFusionSettings(this, mPowerProduction, mDefaultFuelClasses, mRequiresSupplementalResource, mSupplementalResourceClass,
		mSupplementalToPowerRatio, mSupplementalLoadAmount);
	Super::BeginPlay();

	// Plasma déjà allumé (sauvegarde) : aucune demande au réseau. Sinon le circuit peut garder la centrale pour
	// une machine qui consomme et ne pas compter sa capacité (elle restait à 0 % dès qu'une autre source produisait).
	if (bPlasmaLit)
	{
		if (UFGPowerInfoComponent* Power = GetPowerInfo())
		{
			Power->SetTargetConsumption(0.f);
			Power->SetMaximumTargetConsumption(0.f);
		}
	}
}

void APFFusionReactor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFFusionReactor, bPlasmaLit);
	DOREPLIFETIME(APFFusionReactor, IgnitionTime);
}

float APFFusionReactor::GetIgnitionProgress() const
{
	return bPlasmaLit ? 1.f : FMath::Clamp(IgnitionTime / PFBalance::FusionIgnitionTime, 0.f, 1.f);
}

float APFFusionReactor::GetHeliumInBuilding() const
{
	FInventoryStack Stack;
	if (mFuelInventory && mFuelInventory->IsValidIndex(mSupplementalInventoryIndex)
		&& mFuelInventory->GetStackFromIndex(mSupplementalInventoryIndex, Stack) && Stack.HasItems())
	{
		return Stack.NumItems / 1000.f;
	}
	return 0.f;
}

float APFFusionReactor::GetHeliumCapacity() const
{
	if (mFuelInventory && mFuelInventory->IsValidIndex(mSupplementalInventoryIndex))
	{
		return mFuelInventory->GetSlotSize(mSupplementalInventoryIndex, mSupplementalResourceClass) / 1000.f;
	}
	return 0.f;
}

int32 APFFusionReactor::GetPelletCount() const
{
	FInventoryStack Stack;
	if (mFuelInventory && mFuelInventory->IsValidIndex(mFuelInventoryIndex)
		&& mFuelInventory->GetStackFromIndex(mFuelInventoryIndex, Stack) && Stack.HasItems())
	{
		return Stack.NumItems;
	}
	return 0;
}

float APFFusionReactor::GetCurrentPowerMW() const
{
	// GetLoadPercentage est une fraction (0 à 1), malgré son nom (2026-12-09 : 101 MW affichés « 1 MW »).
	return IsProducing() ? GetPowerProductionCapacity() * GetLoadPercentage() : 0.f;
}

bool APFFusionReactor::CanStartPowerProduction_Implementation() const
{
	return bPlasmaLit && Super::CanStartPowerProduction_Implementation();
}

void APFFusionReactor::Factory_StopPowerProduction_Implementation()
{
	Super::Factory_StopPowerProduction_Implementation();
	// Plus de combustible ou plus d'hélium : le plasma s'éteint, sans danger.
	bPlasmaLit = false;
	IgnitionTime = 0.f;
}

void APFFusionReactor::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority()) { return; }

	// Pastilles par tapis : le jeu ignore les objets du mod sur les tapis (comme la glace). On les prend nous-mêmes,
	// sans filtre de type (Peek puis Grab), jusqu'à remplir la case de combustible.
	if (mFuelInventory && mFuelInventory->IsValidIndex(mFuelInventoryIndex))
	{
		const TSubclassOf<UFGItemDescriptor> Pellet = UPFDesc_PastilleFusion::StaticClass();
		const int32 SlotSize = FMath::Max(mFuelInventory->GetSlotSize(mFuelInventoryIndex, Pellet), 1);
		FInventoryStack Stack;
		int32 Have = 0;
		if (mFuelInventory->GetStackFromIndex(mFuelInventoryIndex, Stack) && Stack.HasItems())
		{
			Have = Stack.Item.GetItemClass() == Pellet ? Stack.NumItems : SlotSize;
		}
		for (UFGFactoryConnectionComponent* Connection : mCachedInputConnections)
		{
			if (Have >= SlotSize) { break; }
			if (!Connection || !Connection->IsConnected()) { continue; }
			TArray<FInventoryItem> Peeked;
			if (!Connection->Factory_PeekOutput(Peeked, nullptr) || Peeked.Num() == 0 || Peeked[0].GetItemClass() != Pellet) { continue; }
			FInventoryItem Grabbed;
			float OffsetBeyond = 0.f;
			if (Connection->Factory_GrabOutput(Grabbed, OffsetBeyond, nullptr))
			{
				Have += mFuelInventory->AddStackToIndex(mFuelInventoryIndex, FInventoryStack(1, Grabbed.GetItemClass()), true);
			}
		}
	}

	// Trace [Fusion] toutes les 5 s (diagnostic de l'entrée d'hélium, 2026-12-09).
	{
		static FCriticalSection Lock;
		static TMap<const AActor*, double> LastTrace;
		const double Now = FPlatformTime::Seconds();
		bool bTrace = false;
		{
			FScopeLock ScopeLock(&Lock);
			double& Last = LastTrace.FindOrAdd(this, -100.0);
			if (Now - Last >= 5.0) { Last = Now; bTrace = true; }
		}
		if (bTrace)
		{
			FString HeliumSlot = TEXT("?");
			if (mFuelInventory && mFuelInventory->IsValidIndex(mSupplementalInventoryIndex))
			{
				FInventoryStack Stack;
				const bool bHas = mFuelInventory->GetStackFromIndex(mSupplementalInventoryIndex, Stack) && Stack.HasItems();
				HeliumSlot = FString::Printf(TEXT("%.1f / %.0f m³ (%s)"), bHas ? Stack.NumItems / 1000.f : 0.f,
					mFuelInventory->GetSlotSize(mSupplementalInventoryIndex, mSupplementalResourceClass) / 1000.f,
					bHas ? *GetNameSafe(Stack.Item.GetItemClass()) : TEXT("vide"));
			}
			FString Pipes;
			for (const UFGPipeConnectionComponent* Pipe : mCachedPipeInputConnections)
			{
				if (!Pipe) { continue; }
				Pipes += FString::Printf(TEXT(" [%s : %s, fluide %s]"), *Pipe->GetName(), Pipe->IsConnected() ? TEXT("branché") : TEXT("libre"),
					*GetNameSafe(Pipe->GetFluidDescriptor()));
			}
			UE_LOG(LogProjetFusion, Display,
				TEXT("[Fusion] %s : plasma %s (allumage %.0f %%), produit %s, charge %.0f %%, pastilles %.0f, hélium chargé %.1f m³, case hélium %s, conso hélium %.1f m³/min (max %.1f), %d tuyau(x)%s"),
				*GetName(), bPlasmaLit ? TEXT("allumé") : TEXT("éteint"), GetIgnitionProgress() * 100.f, IsProducing() ? TEXT("oui") : TEXT("non"),
				GetLoadPercentage() * 100.f, GetFuelAmount(), mCurrentSupplementalAmount / 1000.f, *HeliumSlot,
				GetSupplementalConsumptionRateCurrent() * 60.f, GetSupplementalConsumptionRateMaximum() * 60.f, mCachedPipeInputConnections.Num(), *Pipes);
			// État électrique : la centrale doit apparaître comme une source (capacité) sur son circuit.
			const UFGPowerInfoComponent* Info = GetPowerInfo();
			UE_LOG(LogProjetFusion, Display,
				TEXT("[Fusion] %s électricité : capacité %.0f MW, combustible %s (reste %.0f MWs), hélium %s, info %s, circuit %s, courant %s, fusible %s, demande %.1f (max %.1f, réelle %.1f), production de base %.1f, capacité dynamique %.1f, facteur %.2f, production régulée %.1f, plein régime %s"),
				*GetName(), GetPowerProductionCapacity(), HasFuel() ? TEXT("oui") : TEXT("non"), mCurrentFuelAmount,
				HasSupplementalResource() ? TEXT("oui") : TEXT("non"), Info ? TEXT("oui") : TEXT("NON"),
				(Info && Info->IsConnected()) ? TEXT("oui") : TEXT("non"), (Info && Info->HasPower()) ? TEXT("oui") : TEXT("non"),
				(Info && Info->IsFuseTriggered()) ? TEXT("SAUTÉ") : TEXT("ok"),
				Info ? Info->GetTargetConsumption() : 0.f, Info ? Info->GetMaximumTargetConsumption() : 0.f, Info ? Info->GetActualConsumption() : 0.f,
				Info ? Info->GetBaseProduction() : 0.f, Info ? Info->GetDynamicProductionCapacity() : 0.f,
				Info ? Info->GetDynamicProductionDemandFactor() : 0.f, Info ? Info->GetRegulatedDynamicProduction() : 0.f,
				(Info && Info->IsFullBlast()) ? TEXT("oui") : TEXT("non"));
		}
	}

	if (bPlasmaLit) { return; }

	UFGPowerInfoComponent* Power = GetPowerInfo();
	// L'allumage ne démarre que si la centrale a de quoi tourner (pastilles + hélium).
	const bool bReady = Super::CanStartPowerProduction_Implementation();
	if (!bReady)
	{
		IgnitionTime = 0.f;
		if (Power) { Power->SetTargetConsumption(0.f); Power->SetMaximumTargetConsumption(0.f); }
		return;
	}

	// Pendant l'allumage, la centrale demande 1 500 MW au réseau.
	// L'allumage progresse dans tous les cas : si le réseau est trop faible, ses fusibles sauteront,
	// ce qui reste la punition prévue, sans risque de bloquer la centrale pour toujours.
	// Un générateur a une demande maximale de 0 : sans la relever, les 1 500 MW seraient plafonnés à 0 (allumage gratuit).
	if (Power)
	{
		Power->SetMaximumTargetConsumption(PFBalance::FusionIgnitionPowerMW);
		Power->SetTargetConsumption(PFBalance::FusionIgnitionPowerMW);
	}
	IgnitionTime += dt;

	if (IgnitionTime >= PFBalance::FusionIgnitionTime)
	{
		bPlasmaLit = true;
		if (Power)
		{
			Power->SetTargetConsumption(0.f);
			Power->SetMaximumTargetConsumption(0.f);
		}
		UE_LOG(LogProjetFusion, Display, TEXT("Centrale à fusion %s : plasma allumé"), *GetName());
	}
}
