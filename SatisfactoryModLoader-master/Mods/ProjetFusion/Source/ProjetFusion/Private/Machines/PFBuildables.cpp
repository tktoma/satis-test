#include "Machines/PFBuildables.h"
#include "Content/PFContentBase.h"
#include "Core/PFBalance.h"
#include "MachineEffects/PFAnimBudget.h"
#include "Content/PFResearch.h"
#include "Content/PFRecipes.h"
#include "FGPipeConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "FGPowerConnectionComponent.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"

void PFSetFactoryPowerConsumption(AFGBuildableFactory* Factory, float MW)
{
	static FFloatProperty* Prop = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumption"));
	if (Prop && Factory)
	{
		Prop->SetPropertyValue_InContainer(Factory, MW);
	}
}

void PFAllowDaisyChaining(AFGBuildableFactory* Factory)
{
	if (!Factory || !Factory->GetClass()->GetPathName().StartsWith(TEXT("/ProjetFusion/"))) { return; }
	// Décoché par défaut dans le jeu, coché dans le Blueprint de chacune de ses machines ; protégé, donc par réflexion.
	static FBoolProperty* Prop = FindFProperty<FBoolProperty>(UFGCircuitConnectionComponent::StaticClass(), TEXT("mAllowDaisyChaining"));
	if (!Prop)
	{
		static bool bWarned = false;
		if (!bWarned) { UE_LOG(LogProjetFusion, Warning, TEXT("[Courant] mAllowDaisyChaining introuvable : un seul câble par machine du mod")); }
		bWarned = true;
		return;
	}
	TInlineComponentArray<UFGPowerConnectionComponent*> Connections(Factory);
	for (UFGPowerConnectionComponent* Connection : Connections)
	{
		if (Connection) { Prop->SetPropertyValue_InContainer(Connection, true); }
	}
}

void PFCheckBuildingPower(AFGBuildableFactory* Factory, bool bLog)
{
	if (!Factory) { return; }
	// Consommation attendue par classe (-1 = pas un bâtiment du mod, -2 = bâtiment du mod sans valeur imposée).
	static TMap<const UClass*, float> Expected;
	UClass* Class = Factory->GetClass();
	const float* Found = Expected.Find(Class);
	if (!Found)
	{
		float MW = -1.f;
		if (Class->GetPathName().StartsWith(TEXT("/ProjetFusion/")))
		{
			FString Name = Class->GetName();
			MW = (Name.RemoveFromStart(TEXT("Build_")) && Name.RemoveFromEnd(TEXT("_C"))) ? PFBalance::GetBuildingPowerMW(Name) : -1.f;
			if (MW < 0.f) { MW = -2.f; }
		}
		Found = &Expected.Add(Class, MW);
	}
	if (*Found == -1.f) { return; }

	// Consommation imposée sur le bâtiment posé (pas seulement sur le Blueprint).
	static FFloatProperty* Prop = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumption"));
	const float Before = Prop ? Prop->GetPropertyValue_InContainer(Factory) : -1.f;
	const bool bThermostat = Factory->IsA<APFRadiator>() || Factory->IsA<APFFluidCooler>();   // leur consommation suit PFSetThermostat
	if (*Found >= 0.f && Prop && !bThermostat && !FMath::IsNearlyEqual(Before, *Found))
	{
		Prop->SetPropertyValue_InContainer(Factory, *Found);
	}

	// Une connexion électrique doit pointer vers l'info électrique de la machine, sinon le courant n'arrive pas.
	UFGPowerInfoComponent* Info = Factory->GetPowerInfo();

	// Demande maximale au réseau : calculée par la machine quand elle est posée ou chargée. Une machine posée
	// pendant que sa consommation valait 0 gardait un maximum de 0 -> demande 0, jamais de courant, jamais de
	// production pour relancer le calcul (log 2026-12-08 17:32 : même circuit, « demande 0.0 MW, courant non »).
	bool bWoken = false;
	if (Info && *Found > 0.f)
	{
		const float Producing = Factory->GetProducingPowerConsumption();
		if (Info->GetMaximumTargetConsumption() + 0.01f < Producing)
		{
			Info->SetMaximumTargetConsumption(Producing);
			bWoken = true;
		}
		if (Info->IsConnected() && !Info->HasPower() && Info->GetTargetConsumption() <= 0.f)
		{
			Info->SetTargetConsumption(FMath::Max(Factory->GetIdlePowerConsumption(), 0.1f));
			bWoken = true;
		}
	}
	TInlineComponentArray<UFGPowerConnectionComponent*> Connections(Factory);
	int32 Repaired = 0;
	FString ConnectionText;
	for (UFGPowerConnectionComponent* Connection : Connections)
	{
		if (!Connection) { continue; }
		if (Info && !Connection->GetPowerInfo())
		{
			Connection->SetPowerInfo(Info);
			++Repaired;
		}
		const UFGPowerInfoComponent* ConnectionInfo = Connection->GetPowerInfo();
		ConnectionText += FString::Printf(TEXT(" [%s : câbles %d, cachés %d, circuit %d, info %s]"),
			*Connection->GetName(), Connection->GetNumConnections(), Connection->GetNumHiddenConnections(), Connection->GetCircuitID(),
			!ConnectionInfo ? TEXT("AUCUNE") : (ConnectionInfo == Info ? TEXT("celle de la machine") : TEXT("une autre")));
	}

	// Réparations : toujours écrites. État périodique : masqué (Verbose ; console « Log LogProjetFusion Verbose »).
	if (Repaired > 0 || bWoken)
	{
		UE_LOG(LogProjetFusion, Display, TEXT("[Courant] réparation sur %s (détail ci-dessous)"), *Factory->GetName());
	}
	if (bLog || Repaired > 0 || bWoken)
	{
		UE_LOG(LogProjetFusion, Verbose,
			TEXT("[Courant] %s : conso %.1f MW (imposée %.1f), info électrique %s, sur un circuit %s, courant %s, demande %.1f MW (max %.1f)%s, la machine a du courant %s, %d connexion(s)%s%s"),
			*Factory->GetName(), Before, *Found, Info ? TEXT("oui") : TEXT("NON"),
			(Info && Info->IsConnected()) ? TEXT("oui") : TEXT("non"), (Info && Info->HasPower()) ? TEXT("oui") : TEXT("non"),
			Info ? Info->GetTargetConsumption() : 0.f, Info ? Info->GetMaximumTargetConsumption() : 0.f,
			bWoken ? TEXT(" -> demande recalée") : TEXT(""), Factory->HasPower() ? TEXT("oui") : TEXT("non"),
			Connections.Num(), *ConnectionText,
			Repaired > 0 ? *FString::Printf(TEXT(" -> %d connexion(s) reliée(s) à l'info électrique"), Repaired) : TEXT(""));
	}
}

namespace
{
	/** Accès à RecalculateProducingPowerConsumption (protégée dans AFGBuildableFactory). Jamais instanciée. */
	struct FPFFactoryAccess : public AFGBuildableFactory
	{
		static void RecalculatePower(AFGBuildableFactory* Factory)
		{
			(Factory->*(&FPFFactoryAccess::RecalculateProducingPowerConsumption))();
		}
	};
}

void PFSetFactoryExtraPower(AFGBuildableFactory* Factory, float ExtraMW)
{
	static FFloatProperty* Prop = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumption"));
	if (!Factory || !Prop) { return; }
	const float Base = Prop->GetPropertyValue_InContainer(Factory->GetClass()->GetDefaultObject());
	const float Wanted = Base + ExtraMW;
	if (FMath::IsNearlyEqual(Prop->GetPropertyValue_InContainer(Factory), Wanted)) { return; }

	Prop->SetPropertyValue_InContainer(Factory, Wanted);
	// Changer la consommation ne suffit pas : la machine garde sa demande au réseau tant qu'on ne la recalcule pas.
	FPFFactoryAccess::RecalculatePower(Factory);
	if (UFGPowerInfoComponent* Info = Factory->GetPowerInfo())
	{
		const float Producing = Factory->GetProducingPowerConsumption();
		Info->SetMaximumTargetConsumption(Producing);
		if (Factory->IsProducing()) { Info->SetTargetConsumption(Producing); }
	}
	UE_LOG(LogProjetFusion, Display, TEXT("Module de foreuse : %s consomme %.0f MW à 100 %% (%.0f de base + %.0f de module(s))"),
		*Factory->GetName(), Wanted, Base, ExtraMW);
}

void PFSetFactoryTotalPower(AFGBuildableFactory* Factory, float MW)
{
	static FFloatProperty* Prop = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumption"));
	if (!Factory || !Prop) { return; }
	const float Current = Prop->GetPropertyValue_InContainer(Factory);
	if (FMath::Abs(Current - MW) <= FMath::Max(0.01f * MW, 0.1f)) { return; }
	Prop->SetPropertyValue_InContainer(Factory, MW);
	FPFFactoryAccess::RecalculatePower(Factory);
	if (UFGPowerInfoComponent* Info = Factory->GetPowerInfo())
	{
		const float Producing = Factory->GetProducingPowerConsumption();
		Info->SetMaximumTargetConsumption(Producing);
		if (Factory->IsProducing()) { Info->SetTargetConsumption(Producing); }
	}
}

// ================================================================= Thermostat
void PFSetThermostat(AFGBuildableFactory* Cooler, float Share)
{
	if (!Cooler || !Cooler->HasAuthority()) { return; }
	// Arrondi au centième : pas de réplication ni de demande électrique recalculée pour un frémissement.
	const float Rounded = FMath::RoundToFloat(FMath::Clamp(Share, 0.f, 1.f) * 100.f) / 100.f;
	float BaseMW = 0.f;
	if (APFRadiator* Radiator = Cast<APFRadiator>(Cooler)) { Radiator->ThermostatShare = Rounded; BaseMW = PFBalance::RadiatorPowerMW; }
	else if (APFFluidCooler* Fluid = Cast<APFFluidCooler>(Cooler)) { Fluid->ThermostatShare = Rounded; BaseMW = PFBalance::FluidCoolerPowerMW; }
	else { return; }
	PFSetFactoryTotalPower(Cooler, BaseMW * FMath::Max(Rounded, PFBalance::ThermostatIdlePower));
}

float PFGetThermostat(const AFGBuildableFactory* Cooler)
{
	if (const APFRadiator* Radiator = Cast<APFRadiator>(Cooler)) { return Radiator->ThermostatShare; }
	if (const APFFluidCooler* Fluid = Cast<APFFluidCooler>(Cooler)) { return Fluid->ThermostatShare; }
	return 1.f;
}

// ================================================================= Radiateur
namespace
{
	/**
	 * Radiateur réellement alimenté : relié à un circuit qui a du courant. Avant (2026-12-14, tktoma :
	 * « le radiateur reste allumé même lorsqu'il n'est pas branché ») il refroidissait et tournait sans courant :
	 * CanProduce renvoyait toujours vrai et le refroidissement ne regardait que IsProducing.
	 */
	bool IsRadiatorPowered(const AFGBuildableFactory* Radiator)
	{
		if (!Radiator || !Radiator->HasPower() || Radiator->IsProductionPaused()) { return false; }
		const UFGPowerInfoComponent* Info = Radiator->GetPowerInfo();
		return !Info || (Info->IsConnected() && Info->HasPower());
	}
}

void APFRadiator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFRadiator, ThermostatShare);
}

APFRadiator::APFRadiator()
{
	PrimaryActorTick.bCanEverTick = true;   // ventilateur (visuel)
	mCanChangePotential = true;
	mMinPotential = 0.01f;
	mMaxPotential = 1.f;
	mPowerConsumptionExponent = 1.321928f;
	PFSetFactoryPowerConsumption(this, PFBalance::RadiatorPowerMW);
}

void APFRadiator::BeginPlay()
{
	// Valeur imposée même si le Blueprint en a une autre (équilibrage centralisé dans PFBalance).
	PFSetFactoryPowerConsumption(this, PFBalance::RadiatorPowerMW);
	Super::BeginPlay();

	// Ventilateur (2026-12-14) : le composant du Blueprint nommé « Ventilateur » (ou portant SM_Radiateur_Ventilateur).
	if (GetNetMode() != NM_DedicatedServer)
	{
		TArray<UStaticMeshComponent*> Meshes;
		GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && (Mesh->GetName().Contains(TEXT("Ventilateur")) || GetNameSafe(Mesh->GetStaticMesh()).Contains(TEXT("Ventilateur"))))
			{
				Mesh->SetMobility(EComponentMobility::Movable);
				Fan = Mesh;
				break;
			}
		}
		if (Fan.IsValid()) { SetActorTickEnabled(true); }
	}
}

void APFRadiator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UStaticMeshComponent* Mesh = Fan.Get();
	if (!Mesh) { return; }
	BudgetTimer -= DeltaSeconds;
	if (BudgetTimer <= 0.f)
	{
		BudgetTimer = FPFAnimBudget::CheckPeriod;
		SetActorTickInterval(FPFAnimBudget::GetInterval(this));
	}
	// Alimenté et en marche : vitesse proportionnelle au curseur (0 à 250 %) ; sinon il ralentit jusqu'à l'arrêt.
	const bool bRunning = IsProducing() && IsRadiatorPowered(this);
	// Le thermostat le ralentit quand rien n'est chaud, sans jamais l'arrêter tout à fait.
	const float Target = bRunning ? PFBalance::RadiatorFanDegPerSec * FMath::Clamp(GetCurrentPotential(), 0.f, 2.5f) * FMath::Lerp(0.15f, 1.f, ThermostatShare) : 0.f;
	const float Rate = Target > FanSpeed ? PFBalance::RadiatorFanSpinUp : PFBalance::RadiatorFanSpinDown;
	FanSpeed += (Target - FanSpeed) * FMath::Min(1.f, Rate * DeltaSeconds);
	if (FanSpeed < 1.f && Target <= 0.f) { FanSpeed = 0.f; return; }
	Mesh->AddLocalRotation(FRotator(0.f, FanSpeed * DeltaSeconds, 0.f));
}

bool APFRadiator::CanProduce_Implementation() const
{
	// Sans courant, il s'arrête (voyant, refroidissement, ventilateur).
	return IsRadiatorPowered(this);
}

float APFRadiator::GetCoolingCapacity() const
{
	return (IsProducing() && IsRadiatorPowered(this)) ? PFBalance::RadiatorCooling * GetCurrentPotential() : 0.f;
}

// ===================================================== Réservoir de froid (2026-12-11)
APFColdReservoir::APFColdReservoir()
{
	PrimaryActorTick.bCanEverTick = true;   // jauge (visuel)
}

void APFColdReservoir::BeginPlay()
{
	Super::BeginPlay();
	// Jauge (2026-12-14) : le composant du Blueprint nommé « Jauge » (ou portant SM_ReservoirFroid_Jauge).
	if (GetNetMode() != NM_DedicatedServer)
	{
		TArray<UStaticMeshComponent*> Meshes;
		GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && (Mesh->GetName().Contains(TEXT("Jauge")) || GetNameSafe(Mesh->GetStaticMesh()).Contains(TEXT("Jauge"))))
			{
				Mesh->SetMobility(EComponentMobility::Movable);
				Gauge = Mesh;
				break;
			}
		}
	}
	SetActorTickEnabled(Gauge.IsValid());
}

void APFColdReservoir::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	BudgetTimer -= DeltaSeconds;
	if (BudgetTimer <= 0.f)
	{
		BudgetTimer = FPFAnimBudget::CheckPeriod;
		SetActorTickInterval(FPFAnimBudget::GetInterval(this));
	}
	// Historique des échanges pour le graphique de la fenêtre : une moyenne toutes les 5 s, 2 minutes gardées.
	HistorySum += LastExchange * DeltaSeconds;
	HistoryTime += DeltaSeconds;
	if (HistoryTime >= ExchangeSampleSeconds)
	{
		ExchangeHistory.Add(HistorySum / HistoryTime);
		if (ExchangeHistory.Num() > ExchangeHistoryLength) { ExchangeHistory.RemoveAt(0, ExchangeHistory.Num() - ExchangeHistoryLength); }
		HistorySum = 0.f;
		HistoryTime = 0.f;
	}
	UStaticMeshComponent* Mesh = Gauge.Get();
	if (!Mesh) { return; }
	// Monte et descend en douceur ; jamais tout à fait vide pour rester visible.
	const float Target = FMath::Clamp(GetFillRatio(), 0.01f, 1.f);
	GaugeFill = (GaugeFill < 0.f) ? Target : FMath::FInterpTo(GaugeFill, Target, DeltaSeconds, 2.f);
	FVector Scale = Mesh->GetRelativeScale3D();
	if (!FMath::IsNearlyEqual(Scale.Z, GaugeFill, 0.001f))
	{
		Scale.Z = GaugeFill;
		Mesh->SetRelativeScale3D(Scale);
	}
}

float APFColdReservoir::GetFillRatio() const
{
	return FMath::Clamp(StoredCold / PFBalance::ColdReservoirCapacity, 0.f, 1.f);
}

float APFColdReservoir::GetAvailableRelease(float Dt) const
{
	return (Dt > KINDA_SMALL_NUMBER) ? FMath::Min(PFBalance::ColdReservoirMaxRate, StoredCold / Dt) : 0.f;
}

float APFColdReservoir::GetAvailableCharge(float Dt) const
{
	return (Dt > KINDA_SMALL_NUMBER) ? FMath::Min(PFBalance::ColdReservoirMaxRate, (PFBalance::ColdReservoirCapacity - StoredCold) / Dt) : 0.f;
}

void APFColdReservoir::DebugSetFill(float Ratio)
{
	StoredCold = FMath::Clamp(Ratio, 0.f, 1.f) * PFBalance::ColdReservoirCapacity;
}

void APFColdReservoir::ApplyExchange(float Exchange, float Dt, bool bAuthority)
{
	LastExchange = Exchange;
	if (bAuthority) { StoredCold = FMath::Clamp(StoredCold + Exchange * Dt, 0.f, PFBalance::ColdReservoirCapacity); }
}

// ===================================================== Refroidisseur à fluide
void APFFluidCooler::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFFluidCooler, ThermostatShare);
}

void APFFluidCooler::Factory_TickProducing(float dt)
{
	Super::Factory_TickProducing(dt * ThermostatShare);
}

APFFluidCooler::APFFluidCooler()
{
	PFSetFactoryPowerConsumption(this, PFBalance::FluidCoolerPowerMW);
}

void APFFluidCooler::BeginPlay()
{
	// Valeur imposée même si le Blueprint en a une autre (équilibrage centralisé dans PFBalance).
	PFSetFactoryPowerConsumption(this, PFBalance::FluidCoolerPowerMW);
	Super::BeginPlay();
}

float APFFluidCooler::GetCoolingCapacity() const
{
	if (!IsProducing()) { return 0.f; }
	const TSubclassOf<UFGRecipe> Recipe = GetCurrentRecipe();
	const UPFRecipeBase* RecipeCDO = Recipe ? Cast<UPFRecipeBase>(Recipe->GetDefaultObject()) : nullptr;
	return RecipeCDO ? RecipeCDO->CoolingCapacity * GetCurrentPotential() : 0.f;
}

// =========================================================== Turbine à vapeur
APFSteamTurbine::APFSteamTurbine()
{
	PFSetFactoryPowerConsumption(this, 0.f);
}

void APFSteamTurbine::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (UFGPowerInfoComponent* Power = GetPowerInfo())
	{
		Power->SetBaseProduction(IsProducing() ? PFBalance::SteamTurbinePowerMW * GetCurrentPotential() : 0.f);
	}
}

// ========================================================= Collecteur de gaz
void APFGasCollector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFGasCollector, bNearToxicSite);
	DOREPLIFETIME(APFGasCollector, bNearHeliumSite);
}

void APFGasCollector::PostInitializeComponents()
{
	// Le jeu ne compte comme sortie qu'une connexion de type « Producer ». Laissée en « Any » dans le Blueprint,
	// elle était ignorée (log 2026-12-07 17:56 : « PipeConnectionComponent without PRODUCER or CONSUMER type »,
	// « tuyaux de sortie : 0 », recette Air ambiant refusée). Fait avant Super, qui recense les connexions.
	TInlineComponentArray<UFGPipeConnectionComponent*> Pipes(this);
	for (UFGPipeConnectionComponent* Pipe : Pipes)
	{
		if (Pipe && Pipe->GetPipeConnectionType() == EPipeConnectionType::PCT_ANY)
		{
			Pipe->SetPipeConnectionType(EPipeConnectionType::PCT_PRODUCER);
			UE_LOG(LogProjetFusion, Log, TEXT("Collecteur de gaz %s : connexion %s passée en sortie (Producer)"), *GetName(), *Pipe->GetName());
		}
	}
	Super::PostInitializeComponents();
}

TSubclassOf<UFGRecipe> APFGasCollector::GetSiteRecipe() const
{
	if (bNearHeliumSite) { return UPFRecipe_GazHelium::StaticClass(); }
	// Recherche « Gaz toxique » du M.A.M. (2026-12-24). Un collecteur qui en captait déjà (partie commencée avant) continue.
	if (bNearToxicSite && (GetCurrentRecipe() == UPFRecipe_GazToxique::StaticClass() || PFResearch::HasToxicGas(GetWorld()))) { return UPFRecipe_GazToxique::StaticClass(); }
	return UPFRecipe_AirAmbiant::StaticClass();
}

void APFGasCollector::UpdateAutoRecipe()
{
	if (!HasAuthority()) { return; }
	const TSubclassOf<UFGRecipe> Wanted = GetSiteRecipe();
	if (GetCurrentRecipe() == Wanted) { LastRefusedRecipe = nullptr; return; }

	const FString Previous = GetNameSafe(GetCurrentRecipe());
	// Le gaz de l'ancienne ressource ne correspond plus à la nouvelle : la sortie est vidée avant le changement.
	ClearOutputInventoryItems();
	SetRecipe(Wanted);

	const bool bApplied = GetCurrentRecipe() == Wanted;
	if (bApplied || LastRefusedRecipe != Wanted)
	{
		UE_LOG(LogProjetFusion, Display, TEXT("Collecteur de gaz %s : endroit (hélium=%s, toxique=%s) -> %s, ancienne recette %s : %s"),
			*GetName(), bNearHeliumSite ? TEXT("oui") : TEXT("non"), bNearToxicSite ? TEXT("oui") : TEXT("non"),
			*GetNameSafe(Wanted), *Previous, bApplied ? TEXT("appliquée") : TEXT("REFUSÉE par le jeu"));
	}
	LastRefusedRecipe = bApplied ? nullptr : Wanted;
}

bool APFGasCollector::CanProduce_Implementation() const
{
	if (!Super::CanProduce_Implementation()) { return false; }
	const TSubclassOf<UFGRecipe> Recipe = GetCurrentRecipe();
	const UPFRecipeBase* RecipeCDO = Recipe ? Cast<UPFRecipeBase>(Recipe->GetDefaultObject()) : nullptr;
	if (!RecipeCDO) { return true; }
	if (RecipeCDO->bRequiresToxicSite && !bNearToxicSite) { return false; }
	if (RecipeCDO->bRequiresHeliumSite && !bNearHeliumSite) { return false; }
	return true;
}

bool APFGasCollector::AssignInputAccessIndices(TSubclassOf<UFGRecipe> Recipe)
{
	if (Recipe && Recipe->GetDefaultObject<UFGRecipe>()->GetIngredients().Num() == 0)
	{
		UE_LOG(LogProjetFusion, Log, TEXT("Projet Fusion : collecteur %s, recette %s sans ingrédient -> entrées OK"), *GetName(), *GetNameSafe(Recipe));
		return true;
	}
	const bool bOk = Super::AssignInputAccessIndices(Recipe);
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : collecteur %s, entrées pour %s -> %s"), *GetName(), *GetNameSafe(Recipe), bOk ? TEXT("OK") : TEXT("REFUSÉ"));
	return bOk;
}

bool APFGasCollector::AssignOutputAccessIndices(TSubclassOf<UFGRecipe> Recipe)
{
	const bool bOk = Super::AssignOutputAccessIndices(Recipe);
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : collecteur %s, sorties pour %s -> %s (tuyaux de sortie : %d)"),
		*GetName(), *GetNameSafe(Recipe), bOk ? TEXT("OK") : TEXT("REFUSÉ"), mPipeOutputConnections.Num());
	return bOk;
}

// =========================================================== Cheminée de dégazage
APFGasVent::APFGasVent()
{
	PFSetFactoryPowerConsumption(this, PFBalance::GetBuildingPowerMW(TEXT("Cheminee")));
	FlowHistory.Init(0.f, FlowHistoryLength);
}

void APFGasVent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFGasVent, VentedPerMinute);
	DOREPLIFETIME(APFGasVent, VentedGases);
	DOREPLIFETIME(APFGasVent, bVentPowered);
	DOREPLIFETIME(APFGasVent, FlowHistory);
}

float APFGasVent::GetMaxVentPerMinute() const
{
	return PFBalance::GasVentFlowPerMinute;
}

FText APFGasVent::GetVentedGasNames() const
{
	TArray<FString> Names;
	for (const TSubclassOf<UFGItemDescriptor>& Gas : VentedGases)
	{
		if (Gas) { Names.Add(UFGItemDescriptor::GetItemName(Gas).ToString()); }
	}
	return Names.Num() > 0 ? FText::FromString(FString::Join(Names, TEXT(", "))) : NSLOCTEXT("ProjetFusion", "VentNone", "Aucun");
}

void APFGasVent::BeginPlay()
{
	// Valeur imposée même si le Blueprint en a une autre (équilibrage centralisé dans PFBalance).
	PFSetFactoryPowerConsumption(this, PFBalance::GetBuildingPowerMW(TEXT("Cheminee")));
	Super::BeginPlay();
	TArray<UFGPipeConnectionComponent*> Found;
	GetComponents<UFGPipeConnectionComponent>(Found);
	PipeInputs.Reset();
	for (UFGPipeConnectionComponent* Connection : Found) { PipeInputs.Add(Connection); }
}

void APFGasVent::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority()) { return; }

	// Sans électricité, la cheminée ne relâche rien. HasPower() seul ne suffit pas (le jeu la croyait alimentée
	// sans câble, comme le radiateur et le collecteur) : son info électrique doit être reliée et alimentée.
	const UFGPowerInfoComponent* PowerInfo = GetPowerInfo();
	const bool bPowered = HasPower() && (!PowerInfo || (PowerInfo->IsConnected() && PowerInfo->HasPower()));
	if (bPowered && PipeInputs.Num() > 0)
	{
		// Débit maximal partagé entre les ports, en unités du jeu (1 m³ = 1000).
		const int32 MaxPerPort = FMath::Max(1, FMath::RoundToInt(PFBalance::GasVentFlowPerMinute / 60.f * dt * 1000.f / PipeInputs.Num()));
		for (UFGPipeConnectionComponent* Connection : PipeInputs)
		{
			if (!Connection || !Connection->IsConnected()) { continue; }
			const TSubclassOf<UFGItemDescriptor> Fluid = Connection->GetFluidDescriptor();
			if (!Fluid || UFGItemDescriptor::GetForm(Fluid) != EResourceForm::RF_GAS) { continue; }

			FInventoryStack Pulled;
			Connection->Factory_PullPipeInput(dt, Pulled, Fluid, MaxPerPort);
			// Le gaz tiré est simplement détruit : il est relâché dans l'atmosphère.
			if (Pulled.NumItems > 0)
			{
				PulledSinceUpdate += Pulled.NumItems;
				PulledSinceSample += Pulled.NumItems;
				GasesSinceUpdate.AddUnique(Fluid);
			}
		}
	}

	// Historique du débit pour le graphique de la fenêtre : une moyenne toutes les 5 s, 2 minutes gardées.
	// Le tableau garde sa taille : on décale les valeurs sur place (pas de réallocation hors du thread de jeu).
	TimeSinceSample += dt;
	if (TimeSinceSample >= FlowSampleSeconds)
	{
		if (FlowHistory.Num() != FlowHistoryLength) { FlowHistory.SetNumZeroed(FlowHistoryLength); }
		for (int32 Index = 0; Index + 1 < FlowHistory.Num(); ++Index) { FlowHistory[Index] = FlowHistory[Index + 1]; }
		FlowHistory.Last() = PulledSinceSample / 1000.f / TimeSinceSample * 60.f;
		PulledSinceSample = 0;
		TimeSinceSample = 0.f;
	}

	// Valeurs affichées par l'interface, mises à jour toutes les 2 s.
	TimeSinceUpdate += dt;
	if (TimeSinceUpdate >= 2.f)
	{
		VentedPerMinute = PulledSinceUpdate / 1000.f / TimeSinceUpdate * 60.f;
		VentedGases = GasesSinceUpdate;
		bVentPowered = bPowered;
		PulledSinceUpdate = 0;
		TimeSinceUpdate = 0.f;
		GasesSinceUpdate.Reset();
	}
}
