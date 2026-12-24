#include "Machines/PFFusionReactor.h"
#include "Core/PFText.h"
#include "Content/PFItems.h"
#include "Core/PFBalance.h"
#include "Thermal/PFHeatSubsystem.h"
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
		// 2026-12-24 (tktoma) : la pastille D-³He des sondes entre aussi (2 fois l'énergie, aimants usés 2 fois moins vite).
		FuelClasses = { TSoftClassPtr<UFGItemDescriptor>(UPFDesc_PastilleFusion::StaticClass()), TSoftClassPtr<UFGItemDescriptor>(UPFDesc_PastilleDHe3::StaticClass()) };
		bRequiresSupplemental = true;
		Supplemental = UPFDesc_Helium::StaticClass();
		// Litres par MW et par seconde : 30 m³/min à 2 500 MW = 30000 / 60 / 2500 = 0,2.
		SupplementalRatio = PFBalance::FusionHeliumPerMinute * 1000.f / 60.f / PFBalance::FusionPowerMW;
		SupplementalLoad = 1000; // 1 m³ chargé à la fois
	}
}

bool APFFusionReactor::IsFusionPellet(TSubclassOf<UFGItemDescriptor> Item)
{
	return Item == UPFDesc_PastilleFusion::StaticClass() || Item == UPFDesc_PastilleDHe3::StaticClass();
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
	DOREPLIFETIME(APFFusionReactor, MagnetCount);
	DOREPLIFETIME(APFFusionReactor, MagnetWear);
}

void APFFusionReactor::SetThermalState(float InFreeCooling, float InRequiredCooling, bool bInOverheated, float InTemperature)
{
	CachedFreeCooling = InFreeCooling;
	CachedRequiredCooling = InRequiredCooling;
	CachedTemperature = InTemperature;
	bCachedOverheated = bInOverheated;
	bThermalStateValid = true;
}

float APFFusionReactor::GetMagnetTemperature() const
{
	if (bThermalStateValid) { return CachedTemperature; }
	// Client : état répliqué par le sous-système (thread de jeu uniquement).
	const APFHeatSubsystem* Heat = APFHeatSubsystem::Get(this);
	return Heat ? Heat->GetHeat(this).Temperature : PFBalance::AmbientTemp;
}

float APFFusionReactor::GetFreeCooling() const
{
	return CachedFreeCooling;
}

float APFFusionReactor::GetRequiredCooling() const
{
	return CachedRequiredCooling;
}

bool APFFusionReactor::IsOverheated() const
{
	return bThermalStateValid ? bCachedOverheated : APFHeatSubsystem::GetSpeedMultiplier(this) <= 0.001f;
}

int32 APFFusionReactor::DebugFillMagnets()
{
	const int32 Added = FMath::Max(PFBalance::FusionMagnetStock - MagnetCount, 0);
	MagnetCount += Added;
	return Added;
}

void APFFusionReactor::Quench(const TCHAR* Reason, int32 MagnetsLost)
{
	bPlasmaLit = false;
	IgnitionTime = 0.f;
	if (MagnetsLost > 0 && MagnetCount > 0)
	{
		MagnetCount = FMath::Max(MagnetCount - MagnetsLost, 0);
		MagnetWear = 0.f;
	}
	if (UFGPowerInfoComponent* Power = GetPowerInfo())
	{
		Power->SetTargetConsumption(0.f);
		Power->SetMaximumTargetConsumption(0.f);
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Fusion] %s : QUENCH (%s), %d aimant(s) détruit(s), %d en réserve"), *GetName(), Reason, MagnetsLost, MagnetCount);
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
	return bPlasmaLit && MagnetCount > 0 && Super::CanStartPowerProduction_Implementation();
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

	// Pastilles et aimants par tapis : le jeu ignore les objets du mod sur les tapis (comme la glace). On les prend
	// nous-mêmes, sans filtre de type (Peek puis Grab). Un objet dont la réserve est pleine reste sur le tapis :
	// mieux vaut un tapis pour les pastilles et un autre pour les aimants.
	if (mFuelInventory && mFuelInventory->IsValidIndex(mFuelInventoryIndex))
	{
		const TSubclassOf<UFGItemDescriptor> Magnet = UPFDesc_AimantSupra::StaticClass();
		FInventoryStack Stack;
		int32 Have = 0;
		TSubclassOf<UFGItemDescriptor> InSlot;             // une seule sorte de pastille à la fois : l'autre attend que la case soit vide
		if (mFuelInventory->GetStackFromIndex(mFuelInventoryIndex, Stack) && Stack.HasItems())
		{
			Have = Stack.NumItems;
			InSlot = Stack.Item.GetItemClass();
		}
		for (UFGFactoryConnectionComponent* Connection : mCachedInputConnections)
		{
			if (!Connection || !Connection->IsConnected()) { continue; }
			TArray<FInventoryItem> Peeked;
			if (!Connection->Factory_PeekOutput(Peeked, nullptr) || Peeked.Num() == 0) { continue; }
			const TSubclassOf<UFGItemDescriptor> Front = Peeked[0].GetItemClass();
			const bool bTakePellet = IsFusionPellet(Front) && (!InSlot || InSlot == Front) && Have < FMath::Max(mFuelInventory->GetSlotSize(mFuelInventoryIndex, Front), 1);
			const bool bTakeMagnet = Front == Magnet && MagnetCount < PFBalance::FusionMagnetStock;
			if (!bTakePellet && !bTakeMagnet) { continue; }
			FInventoryItem Grabbed;
			float OffsetBeyond = 0.f;
			if (!Connection->Factory_GrabOutput(Grabbed, OffsetBeyond, nullptr)) { continue; }
			if (bTakeMagnet) { ++MagnetCount; }
			else
			{
				Have += mFuelInventory->AddStackToIndex(mFuelInventoryIndex, FInventoryStack(1, Grabbed.GetItemClass()), true);
				InSlot = Grabbed.GetItemClass();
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
			UE_LOG(LogProjetFusion, Verbose, TEXT("[Fusion] %s aimants : %d en réserve, vie %.0f %%, température %.0f °C, refroidissement libre %.0f / %.0f °C requis%s"),
				*GetName(), MagnetCount, GetMagnetLife() * 100.f, GetMagnetTemperature(), GetFreeCooling(), GetRequiredCooling(),
				IsOverheated() ? TEXT(", SURCHAUFFE") : TEXT(""));
			UE_LOG(LogProjetFusion, Verbose,
				TEXT("[Fusion] %s : plasma %s (allumage %.0f %%), produit %s, charge %.0f %%, pastilles %.0f, hélium chargé %.1f m³, case hélium %s, conso hélium %.1f m³/min (max %.1f), %d tuyau(x)%s"),
				*GetName(), bPlasmaLit ? TEXT("allumé") : TEXT("éteint"), GetIgnitionProgress() * 100.f, IsProducing() ? TEXT("oui") : TEXT("non"),
				GetLoadPercentage() * 100.f, GetFuelAmount(), mCurrentSupplementalAmount / 1000.f, *HeliumSlot,
				GetSupplementalConsumptionRateCurrent() * 60.f, GetSupplementalConsumptionRateMaximum() * 60.f, mCachedPipeInputConnections.Num(), *Pipes);
			// État électrique : la centrale doit apparaître comme une source (capacité) sur son circuit.
			const UFGPowerInfoComponent* Info = GetPowerInfo();
			UE_LOG(LogProjetFusion, Verbose,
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

	if (bPlasmaLit)
	{
		// Surchauffe (150 °C) : quench, l'aimant en service est détruit.
		if (IsOverheated()) { Quench(PF_TR(TEXT("surchauffe des aimants"), TEXT("magnets overheated")), PFBalance::FusionQuenchMagnetLoss); return; }
		if (MagnetCount <= 0) { Quench(PF_TR(TEXT("plus d'aimant supraconducteur"), TEXT("no superconducting magnet left")), 0); return; }
		// Usure : 1 aimant par FusionMagnetLifeMinutes, plus vite entre 100 et 150 °C.
		const float Alpha = FMath::Clamp((GetMagnetTemperature() - PFBalance::PenaltyStartTemp) / (PFBalance::ShutdownTemp - PFBalance::PenaltyStartTemp), 0.f, 1.f);
		// Le plasma D-³He donne très peu de neutrons : aimants usés moins vite.
		const float FuelWear = GetCurrentFuelClass() == UPFDesc_PastilleDHe3::StaticClass() ? PFBalance::FusionDHe3WearFactor : 1.f;
		MagnetWear += dt / (PFBalance::FusionMagnetLifeMinutes * 60.f) * FuelWear * FMath::Lerp(1.f, PFBalance::FusionOverheatWearFactor, Alpha);
		while (MagnetWear >= 1.f && MagnetCount > 0)
		{
			MagnetWear -= 1.f;
			--MagnetCount;
			UE_LOG(LogProjetFusion, Display, TEXT("[Fusion] %s : un aimant supraconducteur usé, %d en réserve"), *GetName(), MagnetCount);
		}
		return;
	}

	UFGPowerInfoComponent* Power = GetPowerInfo();
	// L'allumage ne démarre que si la centrale a de quoi tourner (pastilles + hélium), au moins un aimant,
	// des aimants froids et assez de refroidissement libre sur son réseau thermique.
	// Le refroidissement libre n'est exigé que pour LANCER l'allumage : une fois lancé, seule la surchauffe l'arrête
	// (un refroidisseur qui hoquette ne remet plus l'allumage à zéro).
	const bool bReady = Super::CanStartPowerProduction_Implementation() && MagnetCount > 0 && bThermalStateValid
		&& !bCachedOverheated && (IgnitionTime > 0.f || CachedFreeCooling >= CachedRequiredCooling);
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
