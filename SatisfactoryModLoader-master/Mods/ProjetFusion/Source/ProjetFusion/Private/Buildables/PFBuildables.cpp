#include "Buildables/PFBuildables.h"
#include "Content/PFContentBase.h"
#include "PFBalance.h"
#include "Content/PFRecipes.h"
#include "FGPipeConnectionComponent.h"
#include "FGPowerInfoComponent.h"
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
	PFSetFactoryPowerConsumption(this, PFBalance::RadiatorPowerMW);
}

void APFRadiator::BeginPlay()
{
	// Valeur imposée même si le Blueprint en a une autre (équilibrage centralisé dans PFBalance).
	PFSetFactoryPowerConsumption(this, PFBalance::RadiatorPowerMW);
	Super::BeginPlay();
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
	if (bNearToxicSite) { return UPFRecipe_GazToxique::StaticClass(); }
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

// ===================================================== Chambre d'irradiation
void APFIrradiationChamber::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFIrradiationChamber, bNearReactor);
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
