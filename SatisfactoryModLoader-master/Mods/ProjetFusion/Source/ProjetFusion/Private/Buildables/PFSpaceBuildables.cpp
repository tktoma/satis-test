#include "Buildables/PFSpaceBuildables.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "PFBalance.h"
#include "FGInventoryComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGRecipe.h"
#include "Net/UnrealNetwork.h"

// ===================================================== Piège magnétique
APFMagneticTrap::APFMagneticTrap()
{
	Storage = CreateDefaultSubobject<UFGInventoryComponent>(TEXT("Storage"));
}

void APFMagneticTrap::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFMagneticTrap, StoredCount);
	DOREPLIFETIME(APFMagneticTrap, bTrapPowered);
}

int32 APFMagneticTrap::GetTrapCapacity() const
{
	return PFBalance::MagneticTrapCapacity;
}

void APFMagneticTrap::BeginPlay()
{
	Super::BeginPlay();
	if (Storage)
	{
		if (Storage->GetSizeLinear() < 1) { Storage->Resize(1); }
		Storage->AddArbitrarySlotSize(0, PFBalance::MagneticTrapCapacity);
	}

	TArray<UFGFactoryConnectionComponent*> Belts;
	GetComponents<UFGFactoryConnectionComponent>(Belts);
	for (UFGFactoryConnectionComponent* Belt : Belts)
	{
		if (!Belt) { continue; }
		if (Belt->GetDirection() == EFactoryConnectionDirection::FCD_OUTPUT && Storage)
		{
			Belt->SetInventory(Storage);
			Belt->SetInventoryAccessIndex(-1);
		}
		else if (Belt->GetDirection() == EFactoryConnectionDirection::FCD_INPUT)
		{
			BeltInputs.Add(Belt);
		}
	}
	if (BeltInputs.Num() == 0) { UE_LOG(LogProjetFusion, Warning, TEXT("%s : aucune entrée tapis dans le Blueprint"), *GetName()); }
}

void APFMagneticTrap::Factory_Tick(float dt)
{
	Super::Factory_Tick(dt);
	if (!HasAuthority() || !Storage) { return; }

	// Entrée : uniquement de l'antimatière (le reste attend sur le tapis). On ne touche qu'à nos propres objets (sûr en parallèle).
	const TSubclassOf<UFGItemDescriptor> Antimatter = UPFDesc_Antimatiere::StaticClass();
	for (UFGFactoryConnectionComponent* Input : BeltInputs)
	{
		if (!Input || !Input->IsConnected()) { continue; }
		if (Storage->GetNumItems(Antimatter) >= PFBalance::MagneticTrapCapacity) { return; }
		FInventoryItem Item;
		float Offset = 0.f;
		if (Input->Factory_GrabOutput(Item, Offset, Antimatter))
		{
			Storage->AddStack(FInventoryStack(1, Item.GetItemClass()), true);
		}
	}
}

int32 APFMagneticTrap::GameThreadUpdate()
{
	StoredCount = Storage ? Storage->GetNumItems(UPFDesc_Antimatiere::StaticClass()) : 0;
	bTrapPowered = HasPower();
	return StoredCount;
}

void APFMagneticTrap::DestroyAntimatter()
{
	if (Storage) { Storage->Empty(); }
	StoredCount = 0;
}

// ===================================================== Catapulte orbitale
void APFOrbitalCatapult::Factory_TickProducing(float dt)
{
	Super::Factory_TickProducing(dt);
	// Fin de cycle = la progression repart de zéro. Lancement de capsule : la caisse est posée sur le thread de jeu.
	const float Progress = GetProductionProgress();
	const TSubclassOf<UFGRecipe> Recipe = GetCurrentRecipe();
	if (Progress + 0.5f < LastProgress && Recipe && Recipe->IsChildOf(UPFRecipe_LancementCapsule::StaticClass()))
	{
		PendingLaunches.Increment();
	}
	LastProgress = Progress;
}

bool APFOrbitalCatapult::AssignOutputAccessIndices(TSubclassOf<UFGRecipe> Recipe)
{
	if (Recipe && UFGRecipe::GetProducts(Recipe).Num() == 0) { return true; }
	return Super::AssignOutputAccessIndices(Recipe);
}
