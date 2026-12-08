#include "Buildables/PFDrillModule.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Resources/FGResourceDescriptor.h"
#include "Content/PFContent.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "FGBuildableSubsystem.h"
#include "FGInventoryComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "Net/UnrealNetwork.h"

APFDrillModule::APFDrillModule()
{
	OutputInventory = CreateDefaultSubobject<UFGInventoryComponent>(TEXT("OutputInventory"));
	GasInventory = CreateDefaultSubobject<UFGInventoryComponent>(TEXT("GasInventory"));
	// Pas de prise : ses 10 MW s'ajoutent à la foreuse rattachée (APFHeatSubsystem, PFSetFactoryExtraPower).
	PFSetFactoryPowerConsumption(this, 0.f);
}

void APFDrillModule::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFDrillModule, CurrentByproduct);
	DOREPLIFETIME(APFDrillModule, ByproductPerMinute);
}

void APFDrillModule::BeginPlay()
{
	Super::BeginPlay();

	if (OutputInventory && OutputInventory->GetSizeLinear() < 4) { OutputInventory->Resize(4); }
	if (GasInventory && GasInventory->GetSizeLinear() < 1) { GasInventory->Resize(1); }

	// Les connexions sont placées dans le Blueprint : on prend la première sortie tapis et le premier tuyau.
	TArray<UFGFactoryConnectionComponent*> Belts;
	GetComponents<UFGFactoryConnectionComponent>(Belts);
	for (UFGFactoryConnectionComponent* Belt : Belts)
	{
		if (Belt && Belt->GetDirection() == EFactoryConnectionDirection::FCD_OUTPUT) { BeltOutput = Belt; break; }
	}
	if (BeltOutput && OutputInventory)
	{
		BeltOutput->SetInventory(OutputInventory);
		BeltOutput->SetInventoryAccessIndex(-1);
	}
	else
	{
		UE_LOG(LogProjetFusion, Warning, TEXT("%s : aucune sortie tapis trouvée dans le Blueprint"), *GetName());
	}

	TArray<UFGPipeConnectionComponent*> Pipes;
	GetComponents<UFGPipeConnectionComponent>(Pipes);
	if (Pipes.Num() > 0) { PipeOutput = Pipes[0]; }
}

bool APFDrillModule::CanProduce_Implementation() const
{
	// Lu depuis le thread de production : on ne lit qu'une copie mise à jour sur le thread de jeu.
	return bMinerProducing;
}

void APFDrillModule::TryLinkMiner()
{
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { return; }

	TArray<AFGBuildableResourceExtractor*> Extractors;
	Buildables->GetTypedBuildable<AFGBuildableResourceExtractor>(Extractors);

	AFGBuildableResourceExtractor* Best = nullptr;
	float BestDistSq = FMath::Square(PFBalance::DrillModuleLinkRadius);
	for (AFGBuildableResourceExtractor* Extractor : Extractors)
	{
		// Seules les foreuses Mk3 acceptent le module.
		if (!Extractor->GetClass()->GetName().Contains(TEXT("MinerMk3"))) { continue; }
		const float DistSq = FVector::DistSquared(Extractor->GetActorLocation(), GetActorLocation());
		if (DistSq < BestDistSq) { BestDistSq = DistSq; Best = Extractor; }
	}
	LinkedMiner = Best;
}

void APFDrillModule::GameThreadUpdate(float Dt)
{
	LinkTimer -= Dt;
	if (!LinkedMiner.IsValid() && LinkTimer <= 0.f)
	{
		LinkTimer = 5.f;
		TryLinkMiner();
	}

	AFGBuildableResourceExtractor* Miner = LinkedMiner.Get();
	bMinerProducing = Miner && Miner->IsProducing();
	if (!Miner || !OutputInventory || !GasInventory)
	{
		ByproductPerMinute = 0.f;
		CurrentByproduct = nullptr;
		return;
	}

	// ---- Sous-produit de la ressource extraite
	const TScriptInterface<IFGExtractableResourceInterface> Resource = Miner->GetExtractableResource();
	const TSubclassOf<UFGResourceDescriptor> ResourceClass = Resource.GetInterface() ? Resource->GetResourceClass() : nullptr;
	const FPFByproduct Byproduct = FPFContent::GetDrillByproduct(ResourceClass);
	CurrentByproduct = Byproduct.Item;

	if (bMinerProducing && Byproduct.Item)
	{
		const float CycleTime = FMath::Max(Miner->GetProductionCycleTime(), 0.01f);
		const float ActualPerMinute = 60.f / CycleTime * Miner->GetNumExtractedItemsPerCycle() * APFHeatSubsystem::GetSpeedMultiplier(Miner);
		const float Potential = FMath::Max(Miner->GetCurrentPotential(), 0.01f);
		ByproductPerMinute = ActualPerMinute * PFBalance::ByproductRatio * FMath::Pow(Potential, PFBalance::ByproductExponent - 1.f);

		// Pour un gaz : 1 m³ = 1000 unités du jeu.
		const float UnitsPerItem = Byproduct.bIsGas ? 1000.f : 1.f;
		Accumulated += ByproductPerMinute / 60.f * Dt * UnitsPerItem;

		const int32 Whole = FMath::FloorToInt(Accumulated);
		if (Whole > 0)
		{
			UFGInventoryComponent* Target = Byproduct.bIsGas ? GasInventory.Get() : OutputInventory.Get();
			// Si la sortie est pleine, le surplus est perdu : le module ne bloque jamais la foreuse.
			Target->AddStack(FInventoryStack(Whole, Byproduct.Item), true);
			Accumulated -= Whole;
		}
	}
	else
	{
		ByproductPerMinute = 0.f;
	}

	// ---- Surplus de minerai : quand la foreuse sature, l'excédent part par le module
	if (UFGInventoryComponent* MinerInventory = Miner->GetOutputInventory())
	{
		FInventoryStack Stack;
		if (MinerInventory->GetSizeLinear() > 0 && MinerInventory->GetStackFromIndex(0, Stack) && Stack.HasItems()
			&& UFGItemDescriptor::GetForm(Stack.Item.GetItemClass()) == EResourceForm::RF_SOLID)
		{
			const int32 SlotSize = MinerInventory->GetSlotSize(0, Stack.Item.GetItemClass());
			const int32 Threshold = FMath::RoundToInt(SlotSize * PFBalance::DrillOverflowThreshold);
			const int32 Excess = Stack.NumItems - Threshold;
			if (Excess > 0)
			{
				const int32 Moved = OutputInventory->AddStack(FInventoryStack(Excess, Stack.Item.GetItemClass()), true);
				if (Moved > 0) { MinerInventory->RemoveFromIndex(0, Moved); }
			}
		}
	}
}

void APFDrillModule::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority() || !GasInventory || GasInventory->GetSizeLinear() < 1) { return; }

	// Sortie gaz : on ne touche qu'à l'inventaire et au tuyau du module (sûr en parallèle).
	if (PipeOutput && PipeOutput->IsConnected())
	{
		FInventoryStack GasStack;
		if (GasInventory->GetStackFromIndex(0, GasStack) && GasStack.HasItems())
		{
			const int32 Pushed = PipeOutput->Factory_PushPipeOutput(dt, GasStack);
			if (Pushed > 0) { GasInventory->RemoveFromIndex(0, Pushed); }
		}
	}
}
