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
#include "Components/Button.h"
#include "Components/Image.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/DragDropOperation.h"
#include "FGCharacterPlayer.h"
#include "Heat/PFShardUtils.h"
#include "UObject/UnrealType.h"

namespace
{
	UClass* ShardClassForSize() { return PFShardUtils::ShardClass(); }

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

	/**
	 * Cherche la classe de l'objet glissé dans l'opération du jeu ou sa charge utile
	 * (structure d'inventaire ou classe d'objet), par réflexion : la classe du jeu n'est pas exposée en C++.
	 */
	TSubclassOf<UFGItemDescriptor> FindDraggedItemClass(const UObject* Object)
	{
		if (!Object) { return nullptr; }
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			const void* Value = It->ContainerPtrToValuePtr<void>(Object);
			if (const FStructProperty* Struct = CastField<FStructProperty>(*It))
			{
				if (Struct->Struct == FInventoryStack::StaticStruct())
				{
					const FInventoryStack* Stack = static_cast<const FInventoryStack*>(Value);
					if (Stack->Item.GetItemClass()) { return Stack->Item.GetItemClass(); }
				}
				else if (Struct->Struct == FInventoryItem::StaticStruct())
				{
					const FInventoryItem* Item = static_cast<const FInventoryItem*>(Value);
					if (Item->GetItemClass()) { return Item->GetItemClass(); }
				}
			}
			else if (const FClassProperty* ClassProp = CastField<FClassProperty>(*It))
			{
				if (ClassProp->MetaClass && ClassProp->MetaClass->IsChildOf(UFGItemDescriptor::StaticClass()))
				{
					if (UClass* Found = Cast<UClass>(ClassProp->GetObjectPropertyValue(Value))) { return Found; }
				}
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
	if (AddShardButton) { AddShardButton->OnClicked.AddUniqueDynamic(this, &UPFOverclockWidget::HandleAddShardClicked); }
	if (RemoveShardButton) { RemoveShardButton->OnClicked.AddUniqueDynamic(this, &UPFOverclockWidget::HandleRemoveShardClicked); }

	// Icône du shard sur les images ShardIcon_0 à ShardIcon_5.
	UTexture2D* Icon = PFShardUtils::ShardClass() ? UFGItemDescriptor::GetSmallIcon(PFShardUtils::ShardClass()) : nullptr;
	for (int32 Index = 0; Index < 6 && WidgetTree; ++Index)
	{
		if (UImage* Image = Cast<UImage>(WidgetTree->FindWidget(FName(*FString::Printf(TEXT("ShardIcon_%d"), Index)))))
		{
			if (Icon) { Image->SetBrushFromTexture(Icon); }
		}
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
	// Icônes : pleines pour les shards posés, très pâles pour les emplacements libres.
	const int32 Count = GetShardCount();
	const int32 Capacity = GetShardCapacity();
	for (int32 Index = 0; Index < 6 && WidgetTree; ++Index)
	{
		if (UImage* Image = Cast<UImage>(WidgetTree->FindWidget(FName(*FString::Printf(TEXT("ShardIcon_%d"), Index)))))
		{
			Image->SetVisibility(Index < Capacity ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			Image->SetRenderOpacity(Index < Count ? 1.f : 0.2f);
		}
	}
	if (AddShardButton) { AddShardButton->SetIsEnabled(Count < Capacity); }
	if (RemoveShardButton) { RemoveShardButton->SetIsEnabled(Count > 0); }

	if (ShardText)
	{
		ShardText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ShardFmt", "Shards : {0} / {1}"), Count, Capacity));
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
	PFShardUtils::OverclockSlots(Machine, Slots);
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
	PFShardUtils::OverclockSlots(Machine, Slots);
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

// ------------------------------------------------------------------ Shards
void UPFOverclockWidget::AddShard()
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine)) { return; }
	if (Machine->HasAuthority())
	{
		const AFGCharacterPlayer* Character = Cast<AFGCharacterPlayer>(GetOwningPlayerPawn());
		PFShardUtils::AddShard(Machine, Character ? Character->GetInventory() : nullptr);
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_AddShard(Machine); }
	}
}

void UPFOverclockWidget::RemoveShard()
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine)) { return; }
	if (Machine->HasAuthority())
	{
		const AFGCharacterPlayer* Character = Cast<AFGCharacterPlayer>(GetOwningPlayerPawn());
		if (PFShardUtils::RemoveShard(Machine, Character ? Character->GetInventory() : nullptr))
		{
			UPFRemoteCallObject::ApplyPotential(Machine, Machine->GetPendingPotential());
		}
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_RemoveShard(Machine); }
	}
}

// ------------------------------------------------------------------ Glisser-déposer
bool UPFOverclockWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (!IsPanelActive() || !InOperation) { return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation); }

	TSubclassOf<UFGItemDescriptor> Dragged = FindDraggedItemClass(InOperation);
	if (!Dragged) { Dragged = FindDraggedItemClass(InOperation->Payload); }

	// Objet connu mais pas un shard d'overclock : on laisse le jeu gérer (refus normal).
	if (Dragged && !PFShardUtils::IsOverclockShard(Dragged)) { return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation); }

	// Un shard (ou objet non identifié) : on pose un shard de l'inventaire du joueur.
	AddShard();
	return true;
}
