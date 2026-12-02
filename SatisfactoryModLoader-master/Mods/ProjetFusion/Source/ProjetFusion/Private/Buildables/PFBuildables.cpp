#include "Buildables/PFBuildables.h"
#include "Buildables/FGBuildableGeneratorNuclear.h"
#include "Content/PFContentBase.h"
#include "World/PFHeliumVent.h"
#include "PFBalance.h"
#include "FGBuildableSubsystem.h"
#include "FGGasPillar.h"
#include "FGPipeConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

void PFSetFactoryPowerConsumption(AFGBuildableFactory* Factory, float MW)
{
	static FFloatProperty* Prop = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumption"));
	if (Prop && Factory)
	{
		Prop->SetPropertyValue_InContainer(Factory, MW);
	}
}

// ================================================================= Radiateur
APFRadiator::APFRadiator()
{
	mCanChangePotential = true;
	mMinPotential = 0.01f;
	mMaxPotential = 1.f;
	mPowerConsumptionExponent = 1.321928f;
	PFSetFactoryPowerConsumption(this, 4.f);
}

bool APFRadiator::CanProduce_Implementation() const
{
	return true;
}

float APFRadiator::GetCoolingCapacity() const
{
	return IsProducing() ? PFBalance::RadiatorCooling * GetCurrentPotential() : 0.f;
}

// ===================================================== Refroidisseur à fluide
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

void APFGasCollector::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	SiteTimer -= dt;
	if (!bSitesChecked || SiteTimer <= 0.f)
	{
		SiteTimer = 10.f;
		bSitesChecked = true;
		RefreshSites();
	}
}

void APFGasCollector::RefreshSites()
{
	const FVector Here = GetActorLocation();
	const float RadiusSq = FMath::Square(PFBalance::GasSiteRadius);

	bool bToxic = false;
	for (TActorIterator<AFGGasPillar> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Here) <= RadiusSq) { bToxic = true; break; }
	}

	bool bHelium = false;
	for (TActorIterator<APFHeliumVent> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Here) <= RadiusSq) { bHelium = true; break; }
	}

	bNearToxicSite = bToxic;
	bNearHeliumSite = bHelium;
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

// ===================================================== Chambre d'irradiation
void APFIrradiationChamber::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFIrradiationChamber, bNearReactor);
}

void APFIrradiationChamber::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	CheckTimer -= dt;
	if (CheckTimer > 0.f) { return; }
	CheckTimer = 5.f;

	bool bFound = false;
	const FVector Here = GetActorLocation();
	const float RadiusSq = FMath::Square(PFBalance::IrradiationRadius);
	for (TActorIterator<AFGBuildableGeneratorNuclear> It(GetWorld()); It; ++It)
	{
		if (It->IsProducing() && FVector::DistSquared(It->GetActorLocation(), Here) <= RadiusSq) { bFound = true; break; }
	}
	bNearReactor = bFound;
}

bool APFIrradiationChamber::CanProduce_Implementation() const
{
	return Super::CanProduce_Implementation() && bNearReactor;
}

// =========================================================== Cheminée de dégazage
APFGasVent::APFGasVent()
{
	PFSetFactoryPowerConsumption(this, 0.f);
}

void APFGasVent::BeginPlay()
{
	Super::BeginPlay();
	TArray<UFGPipeConnectionComponent*> Found;
	GetComponents<UFGPipeConnectionComponent>(Found);
	PipeInputs.Reset();
	for (UFGPipeConnectionComponent* Connection : Found) { PipeInputs.Add(Connection); }
}

void APFGasVent::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority() || PipeInputs.Num() == 0) { return; }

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
	}
}
