#include "UI/PFOverclockWidget.h"
#include "UI/PFRemoteCallObject.h"
#include "Heat/PFHeatSubsystem.h"
#include "Content/PFRecipes.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Resources/FGPowerShardDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "FGInventoryComponent.h"
#include "FGSchematicManager.h"
#include "FGPlayerController.h"
#include "FGRecipe.h"
#include "UI/FGInteractWidget.h"
#include "Components/Widget.h"
#include "Components/EditableText.h"
#include "Components/Slider.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Accès à la fonction protégée qui liste les emplacements d'un type de shard. */
	struct FPFOverclockSlotAccess : public AFGBuildableFactory
	{
		static void OverclockSlots(const AFGBuildableFactory* Factory, TArray<int32>& OutSlots)
		{
			(Factory->*(&FPFOverclockSlotAccess::GetSlotsForPowerShardType))(EPowerShardType::PST_Overclock, OutSlots);
		}
	};

	/** Classe du Power Shard du jeu. */
	UClass* ShardClassForSize()
	{
		static TWeakObjectPtr<UClass> ShardClass;
		if (!ShardClass.IsValid())
		{
			ShardClass = LoadClass<UFGPowerShardDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));
		}
		return ShardClass.Get();
	}

	/** Bonus d'un shard d'overclock (0,5 = +50 %), lu sur le shard du jeu. */
	float ShardBoost()
	{
		UClass* ShardClass = ShardClassForSize();
		const float Boost = ShardClass ? UFGPowerShardDescriptor::GetBoostValue(ShardClass) : 0.f;
		return Boost > KINDA_SMALL_NUMBER ? Boost : 0.5f;
	}

	/** Cherche la machine dans un widget du jeu : objet d'interaction, ou variable de type machine. */
	AFGBuildableFactory* ReadFactory(const UUserWidget* Widget)
	{
		if (const UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Widget))
		{
			if (AFGBuildableFactory* Found = Cast<AFGBuildableFactory>(Interact->mInteractObject)) { return Found; }
		}
		for (TFieldIterator<FObjectPropertyBase> It(Widget->GetClass()); It; ++It)
		{
			if (It->PropertyClass && It->PropertyClass->IsChildOf(AFGBuildableFactory::StaticClass()))
			{
				if (AFGBuildableFactory* Found = Cast<AFGBuildableFactory>(It->GetObjectPropertyValue_InContainer(Widget))) { return Found; }
			}
		}
		return nullptr;
	}
}

// ------------------------------------------------------------------ Cycle de vie
void UPFOverclockWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// La racine reste « visible » pour continuer à se mettre à jour, sans bloquer la souris.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	// Idem pour le panneau racine du Blueprint : sinon il couvre tout le panneau du jeu
	// et bloque les clics sur les cases de shards.
	if (UWidget* Root = GetRootWidget())
	{
		if (Root != Content) { Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible); }
	}
	Factory = FindFactory();

	if (PercentInput) { PercentInput->OnTextCommitted.AddUniqueDynamic(this, &UPFOverclockWidget::HandleTextCommitted); }
	if (Slider)
	{
		Slider->SetMinValue(0.f);
		Slider->SetMaxValue(1.f);
		Slider->OnValueChanged.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderChanged);
		Slider->OnMouseCaptureBegin.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureBegin);
		Slider->OnMouseCaptureEnd.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureEnd);
		Slider->OnControllerCaptureBegin.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureBegin);
		Slider->OnControllerCaptureEnd.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureEnd);
	}
	UpdateVisibility();
	RefreshDisplay();
}

void UPFOverclockWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Le panneau du jeu peut être réutilisé pour une autre machine : on revérifie régulièrement.
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = 0.2f;
		Factory = FindFactory();
	}
	UpdateVisibility();
	if (Content && Content->GetVisibility() != ESlateVisibility::Collapsed) { RefreshDisplay(); }
}

void UPFOverclockWidget::RefreshDisplay()
{
	const float Shown = bDragging ? DragPercent : GetPercent();

	if (PercentInput && !PercentInput->HasKeyboardFocus())
	{
		PercentInput->SetText(FormatPercent(Shown));
	}
	if (Slider && !bDragging)
	{
		Slider->SetValue(PercentToFraction(Shown));
	}
	if (FillBar) { FillBar->SetPercent(PercentToFraction(Shown)); }
	if (LimitBar) { LimitBar->SetPercent(GetMaxFraction()); }
	if (RateText)
	{
		const float Rate = GetTargetRatePerMinute(Shown);
		if (Rate < 0.f)
		{
			RateText->SetText(FText::GetEmpty());
		}
		else
		{
			FNumberFormattingOptions Options;
			Options.MaximumFractionalDigits = 1;
			RateText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "RateFmt", "{0} / min"), FText::AsNumber(Rate, &Options)));
		}
	}
	if (ShardText)
	{
		ShardText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ShardFmt", "Shards : {0} / {1}"), GetShardCount(), GetShardCapacity()));
	}
}

// ------------------------------------------------------------------ Événements des widgets
void UPFOverclockWidget::HandleTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnCleared) { return; }
	SetPercentFromText(Text);
}

void UPFOverclockWidget::HandleSliderChanged(float Value)
{
	// Valeur visée pendant le glissement, bornée aux shards posés, arrondie à 1 %.
	DragPercent = FMath::Clamp(FMath::RoundToFloat(FractionToPercent(Value)), GetMinPercent(), GetMaxPercent());
	if (!bDragging) { SetPercent(DragPercent); } // clic simple ou manette
}

void UPFOverclockWidget::HandleSliderCaptureBegin()
{
	bDragging = true;
	DragPercent = GetPercent();
}

void UPFOverclockWidget::HandleSliderCaptureEnd()
{
	if (!bDragging) { return; }
	bDragging = false;
	SetPercent(DragPercent);
}

void UPFOverclockWidget::UpdateVisibility()
{
	if (!Content) { return; }
	// « Self Hit Test Invisible » : Content lui-même laisse passer les clics (les cases de shards du jeu
	// restent utilisables entre ses morceaux), ses enfants visibles les reçoivent normalement.
	const ESlateVisibility Wanted = IsPanelActive() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	if (Content->GetVisibility() != Wanted) { Content->SetVisibility(Wanted); }
}

AFGBuildableFactory* UPFOverclockWidget::FindFactory() const
{
	const UWidget* Current = this;
	for (int32 Guard = 0; Current && Guard < 64; ++Guard)
	{
		if (const UUserWidget* AsUserWidget = Cast<UUserWidget>(Current))
		{
			if (AsUserWidget != this)
			{
				if (AFGBuildableFactory* Found = ReadFactory(AsUserWidget)) { return Found; }
			}
		}
		if (const UWidget* Parent = Current->GetParent())
		{
			Current = Parent;
			continue;
		}
		// Racine d'un arbre de widgets : on passe au widget qui le contient.
		const UUserWidget* Owner = Current->GetTypedOuter<UUserWidget>();
		if (!Owner || Owner == Current) { break; }
		Current = Owner;
	}
	return nullptr;
}

// ------------------------------------------------------------------ Lecture
bool UPFOverclockWidget::IsPanelActive() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine) || !Machine->GetCanChangePotential() || !APFHeatSubsystem::IsHeatedMachine(Machine)) { return false; }
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(const_cast<UPFOverclockWidget*>(this));
	return Schematics && Schematics->IsSchematicPurchased(UPFSchematic_ThermoAvancee::StaticClass());
}

float UPFOverclockWidget::GetPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	return IsValid(Machine) ? Machine->GetPendingPotential() * 100.f : 100.f;
}

float UPFOverclockWidget::GetMinPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	return IsValid(Machine) ? Machine->GetCurrentMinPotential() * 100.f : 0.f;
}

float UPFOverclockWidget::GetMaxPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	return IsValid(Machine) ? FMath::Max(Machine->GetCurrentMaxPotential(), Machine->GetCurrentMinPotential()) * 100.f : 100.f;
}

int32 UPFOverclockWidget::GetShardCount() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	const UFGInventoryComponent* Inventory = IsValid(Machine) ? Machine->GetPotentialInventory() : nullptr;
	if (!Inventory) { return 0; }

	TArray<int32> Slots;
	FPFOverclockSlotAccess::OverclockSlots(Machine, Slots);
	int32 Count = 0;
	for (const int32 Index : Slots)
	{
		FInventoryStack Stack;
		if (Inventory->IsValidIndex(Index) && Inventory->GetStackFromIndex(Index, Stack) && Stack.HasItems()) { Count += Stack.NumItems; }
	}
	return Count;
}

int32 UPFOverclockWidget::GetShardCapacity() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	const UFGInventoryComponent* Inventory = IsValid(Machine) ? Machine->GetPotentialInventory() : nullptr;
	if (!Inventory) { return 0; }

	TArray<int32> Slots;
	FPFOverclockSlotAccess::OverclockSlots(Machine, Slots);
	int32 Capacity = 0;
	for (const int32 Index : Slots)
	{
		if (Inventory->IsValidIndex(Index)) { Capacity += FMath::Max(Inventory->GetSlotSize(Index, ShardClassForSize()), 1); }
	}
	return Capacity;
}

float UPFOverclockWidget::GetCapacityPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine)) { return 100.f; }
	const float Capacity = (Machine->GetMaxPotential() + GetShardCapacity() * ShardBoost()) * 100.f;
	return FMath::Max3(Capacity, GetMaxPercent(), 1.f);
}

float UPFOverclockWidget::PercentToFraction(float Percent) const
{
	return FMath::Clamp(Percent / GetCapacityPercent(), 0.f, 1.f);
}

float UPFOverclockWidget::FractionToPercent(float Fraction) const
{
	return FMath::Clamp(Fraction, 0.f, 1.f) * GetCapacityPercent();
}

float UPFOverclockWidget::GetTargetRatePerMinute(float Percent) const
{
	const float Scale = Percent / 100.f;

	if (const AFGBuildableManufacturer* Manufacturer = Cast<AFGBuildableManufacturer>(Factory.Get()))
	{
		const TSubclassOf<UFGRecipe> Recipe = Manufacturer->GetCurrentRecipe();
		const float Cycle = Manufacturer->GetDefaultProductionCycleTime();
		if (!Recipe || Cycle <= KINDA_SMALL_NUMBER) { return -1.f; }
		const TArray<FItemAmount> Products = UFGRecipe::GetProducts(Recipe);
		if (Products.Num() == 0 || !Products[0].ItemClass) { return -1.f; }

		float Amount = Products[0].Amount;
		if (UFGItemDescriptor::GetForm(Products[0].ItemClass) != EResourceForm::RF_SOLID) { Amount /= 1000.f; }
		return Amount * 60.f / Cycle * Scale;
	}

	if (const AFGBuildableResourceExtractor* Extractor = Cast<AFGBuildableResourceExtractor>(Factory.Get()))
	{
		const float Current = Extractor->GetCurrentPotential();
		if (Current <= KINDA_SMALL_NUMBER) { return -1.f; }
		return Extractor->GetExtractionPerMinute() / Current * Scale;
	}
	return -1.f;
}

FText UPFOverclockWidget::FormatPercent(float Percent)
{
	FNumberFormattingOptions Options;
	Options.MinimumFractionalDigits = 0;
	Options.MaximumFractionalDigits = 1;
	return FText::Format(NSLOCTEXT("ProjetFusion", "PercentFmt", "{0} %"), FText::AsNumber(Percent, &Options));
}

// ------------------------------------------------------------------ Réglage
void UPFOverclockWidget::SetPercent(float Percent)
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine) || !FMath::IsFinite(Percent)) { return; }
	const float Clamped = FMath::Clamp(Percent, GetMinPercent(), GetMaxPercent());
	const float Potential = Clamped / 100.f;

	if (Machine->HasAuthority())
	{
		UPFRemoteCallObject::ApplyPotential(Machine, Potential);
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>())
		{
			Remote->Server_SetPotential(Machine, Potential);
		}
	}
}

void UPFOverclockWidget::SetFraction(float Fraction)
{
	SetPercent(FMath::RoundToFloat(FractionToPercent(Fraction)));
}

void UPFOverclockWidget::SetPercentFromText(const FText& Text)
{
	FString Value = Text.ToString();
	Value.ReplaceInline(TEXT("%"), TEXT(""));
	Value.ReplaceInline(TEXT(","), TEXT("."));
	Value.ReplaceInline(TEXT(" "), TEXT(""));
	Value.ReplaceInline(TEXT(" "), TEXT(""));
	Value.ReplaceInline(TEXT(" "), TEXT(""));
	if (Value.IsEmpty() || !Value.IsNumeric()) { return; }
	SetPercent(FCString::Atof(*Value));
}
