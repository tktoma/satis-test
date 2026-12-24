#include "UI/PFBatteryWidgets.h"
#include "Core/PFText.h"
#include "Core/PFBalance.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Equipment/FGHoverPack.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFPlayerBattery.h"
#include "FGCharacterPlayer.h"
#include "FGHUD.h"
#include "FGInventoryComponent.h"
#include "FGPlayerController.h"
#include "Resources/FGItemDescriptor.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace PFBatteryUi
{
	const TCHAR* const FontPath = TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText");
	const TCHAR* const GameInventory = TEXT("/Game/FactoryGame/Interface/UI/InGame/Widget_Inventory.Widget_Inventory_C");
	const FLinearColor Ground = FLinearColor::FromSRGBColor(FColor(22, 23, 25, 190));
	const FLinearColor Trough = FLinearColor::FromSRGBColor(FColor(56, 59, 63));
	const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(236, 236, 236));
	const FLinearColor Dim = FLinearColor::FromSRGBColor(FColor(160, 166, 172));
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(229, 147, 68));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(226, 72, 52));
	const FLinearColor Cyan = FLinearColor::FromSRGBColor(FColor(96, 200, 245));

	void StyleBar(UProgressBar* Bar)
	{
		FProgressBarStyle Style;
		Style.SetBackgroundImage(FSlateRoundedBoxBrush(Trough, 3.f));
		Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		Style.SetMarqueeImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		Bar->SetWidgetStyle(Style);
		Bar->SetFillColorAndOpacity(Orange);
	}

	FString Duration(float Seconds)
	{
		const int32 Whole = FMath::FloorToInt(FMath::Min(Seconds, 359999.f));
		if (Whole >= 3600) { return FString::Printf(TEXT("%d h %02d"), Whole / 3600, (Whole / 60) % 60); }
		return Whole >= 60 ? FString::Printf(TEXT("%d min %02d s"), Whole / 60, Whole % 60) : FString::Printf(TEXT("%d s"), Whole);
	}
}

// ================================================================ Case de la page d'équipement
TSharedRef<SWidget> UPFBatterySlotWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UObject* Font = LoadObject<UObject>(nullptr, PFBatteryUi::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		auto Label = [&](const FText& Value, float Size, const TCHAR* Typeface)
		{
			UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			if (Font) { Block->SetFont(FSlateFontInfo(Font, Size, FName(Typeface))); }
			Block->SetText(Value);
			Block->SetJustification(ETextJustify::Right);
			return Block;
		};
		Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		WidgetTree->RootWidget = Column;
		// Même titre que les autres emplacements de la page (11, demi-gras, à droite).
		UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Label(LOCTEXT("BatterySlot", "BATTERIE"), 11.f, TEXT("SemiBold")));
		TitleSlot->SetPadding(FMargin(6.f, 0.f));
		TitleSlot->SetHorizontalAlignment(HAlign_Right);

		if (UClass* InventoryClass = LoadClass<UUserWidget>(nullptr, PFBatteryUi::GameInventory, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			GameSlot = CreateWidget<UUserWidget>(this, InventoryClass);
			if (GameSlot)
			{
				if (const FBoolProperty* Big = FindFProperty<FBoolProperty>(InventoryClass, TEXT("mAlwaysBigSlot"))) { Big->SetPropertyValue_InContainer(GameSlot, true); }
				Column->AddChildToVerticalBox(GameSlot)->SetHorizontalAlignment(HAlign_Right);
			}
		}
		USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarSize->SetWidthOverride(66.f);
		BarSize->SetHeightOverride(5.f);
		Charge = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		PFBatteryUi::StyleBar(Charge);
		BarSize->AddChild(Charge);
		UVerticalBoxSlot* BarSlot = Column->AddChildToVerticalBox(BarSize);
		BarSlot->SetPadding(FMargin(4.f, 2.f));
		BarSlot->SetHorizontalAlignment(HAlign_Right);
		State = Label(FText::GetEmpty(), 9.f, TEXT("Regular"));
		State->SetColorAndOpacity(FSlateColor(PFBatteryUi::Dim));
		UVerticalBoxSlot* StateSlot = Column->AddChildToVerticalBox(State);
		StateSlot->SetPadding(FMargin(6.f, 0.f));
		StateSlot->SetHorizontalAlignment(HAlign_Right);
	}
	return Super::RebuildWidget();
}

void UPFBatterySlotWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Battery = nullptr;   // la page est recréée ou rouverte : on rebranche la case
	Timer = 0.f;
}

void UPFBatterySlotWidget::Connect()
{
	APFPlayerBattery* Found = APFPlayerBattery::Find(Cast<AFGCharacterPlayer>(GetOwningPlayerPawn()));
	// Chez un joueur invité, la case n'existe qu'une fois l'inventaire reçu de l'hôte.
	if (!Found || Found == Battery.Get() || !GameSlot || !Found->GetSlot() || Found->GetSlot()->GetSizeLinear() < 1) { return; }
	UFunction* Init = GameSlot->FindFunction(TEXT("Init"));
	const FObjectProperty* Param = Init ? FindFProperty<FObjectProperty>(Init, TEXT("component")) : nullptr;
	if (!Param) { return; }
	uint8* Buffer = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(1, Init->ParmsSize)));
	FMemory::Memzero(Buffer, Init->ParmsSize);
	Param->SetObjectPropertyValue_InContainer(Buffer, Found->GetSlot());
	GameSlot->ProcessEvent(Init, Buffer);
	Battery = Found;
}

void UPFBatterySlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Timer -= InDeltaTime;
	if (Timer > 0.f) { return; }
	Timer = 0.15f;
	Connect();
	const APFPlayerBattery* Source = Battery.Get();
	const float Part = Source && Source->GetCapacityMJ() > 0.f ? FMath::Clamp(Source->GetChargeMJ() / Source->GetCapacityMJ(), 0.f, 1.f) : 0.f;
	if (Charge) { Charge->SetPercent(Part); Charge->SetFillColorAndOpacity(Source && Source->GetOpened() && Source->GetOpened()->GetName().Contains(TEXT("Photonique")) ? PFBatteryUi::Cyan : PFBatteryUi::Orange); }
	if (State) { State->SetText(Part > 0.f ? FText::FromString(PF_PRINTF(TEXT("Entamée : %d %%"), TEXT("In use: %d %%"), FMath::CeilToInt(Part * 100.f))) : FText::GetEmpty()); }
}

// ================================================================ Jauge à l'écran
UTextBlock* UPFBatteryHud::Text(float Size, const TCHAR* Typeface, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	if (GameFont) { Block->SetFont(FSlateFontInfo(GameFont, Size, FName(Typeface))); }
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

TSharedRef<SWidget> UPFBatteryHud::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		GameFont = LoadObject<UObject>(nullptr, PFBatteryUi::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrush(FSlateRoundedBoxBrush(PFBatteryUi::Ground, 6.f));
		Panel->SetPadding(FMargin(10.f, 8.f));
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel);
		// Bord droit de l'écran, sous le milieu : entre la recette épinglée et les munitions.
		PanelSlot->SetAnchors(FAnchors(1.f, 0.66f, 1.f, 0.66f));
		PanelSlot->SetAlignment(FVector2D(1.0, 0.5));
		PanelSlot->SetPosition(FVector2D(-28.0, 0.0));
		PanelSlot->SetAutoSize(true);

		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(230.f);
		Panel->SetContent(Width);
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Width->AddChild(Rows);
		auto Bar = [&](TObjectPtr<UProgressBar>& Out)
		{
			USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Size->SetHeightOverride(7.f);
			Out = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			PFBatteryUi::StyleBar(Out);
			Size->AddChild(Out);
			return Size;
		};

		UHorizontalBox* BatteryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Rows->AddChildToVerticalBox(BatteryRow);
		USizeBox* IconSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconSize->SetWidthOverride(38.f);
		IconSize->SetHeightOverride(38.f);
		BatteryIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		IconSize->AddChild(BatteryIcon);
		UHorizontalBoxSlot* IconSlot = BatteryRow->AddChildToHorizontalBox(IconSize);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		IconSlot->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* BatteryColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBoxSlot* ColumnSlot = BatteryRow->AddChildToHorizontalBox(BatteryColumn);
		ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ColumnSlot->SetVerticalAlignment(VAlign_Center);
		BatteryName = Text(11.f, TEXT("SemiBold"), PFBatteryUi::Light);
		BatteryColumn->AddChildToVerticalBox(BatteryName);
		BatteryColumn->AddChildToVerticalBox(Bar(BatteryBar))->SetPadding(FMargin(0.f, 3.f));
		BatteryTime = Text(10.f, TEXT("Regular"), PFBatteryUi::Dim);
		BatteryColumn->AddChildToVerticalBox(BatteryTime);

		UVerticalBox* Shield = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ShieldRow = Shield;
		Rows->AddChildToVerticalBox(Shield)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		ShieldText = Text(10.f, TEXT("SemiBold"), PFBatteryUi::Cyan);
		Shield->AddChildToVerticalBox(ShieldText);
		Shield->AddChildToVerticalBox(Bar(ShieldBar))->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
		if (ShieldBar) { ShieldBar->SetFillColorAndOpacity(PFBatteryUi::Cyan); }
	}
	return Super::RebuildWidget();
}

void UPFBatteryHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Panel) { return; }
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer());
	AFGCharacterPlayer* Player = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
	AFGHUD* Screen = Controller ? Cast<AFGHUD>(Controller->GetHUD()) : nullptr;
	const APFPlayerBattery* Battery = Player ? APFPlayerBattery::Find(Player) : nullptr;
	const APFEnergyShield* Shield = Player ? Cast<APFEnergyShield>(Player->GetEquipmentInSlot(EEquipmentSlot::ES_BODY)) : nullptr;
	const AFGHoverPack* Hover = Player ? Cast<AFGHoverPack>(Player->GetEquipmentInSlot(EEquipmentSlot::ES_BACK)) : nullptr;
	const bool bPistol = Player && Cast<APFLaserPistol>(Player->GetEquipmentInSlot(EEquipmentSlot::ES_ARMS));
	const bool bShow = Battery && (Shield || Hover || bPistol) && (!Screen || Screen->GetHUDVisibility());
	const ESlateVisibility Wanted = bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (Panel->GetVisibility() != Wanted) { Panel->SetVisibility(Wanted); }
	if (!bShow) { return; }

	const float Points = Shield ? Shield->GetPoints() : 0.f;
	ShieldShown = FMath::FInterpTo(ShieldShown, Points, InDeltaTime, 10.f);
	if (ShieldBar) { ShieldBar->SetPercent(ShieldShown / PFBalance::ShieldMax); }
	Timer -= InDeltaTime;
	if (Timer > 0.f) { return; }
	Timer = 0.1f;

	ShieldRow->SetVisibility(Shield ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Shield) { ShieldText->SetText(FText::FromString(PF_PRINTF(TEXT("Bouclier : %d / %d"), TEXT("Shield: %d / %d"), FMath::CeilToInt(Points), FMath::RoundToInt(PFBalance::ShieldMax)))); }

	int32 Count = 0;
	const TSubclassOf<UFGItemDescriptor> Next = Battery->GetNext(Count);
	const float Part = Battery->GetCapacityMJ() > 0.f ? FMath::Clamp(Battery->GetChargeMJ() / Battery->GetCapacityMJ(), 0.f, 1.f) : 0.f;
	const TSubclassOf<UFGItemDescriptor> Item = Part > 0.f && Battery->GetOpened() ? Battery->GetOpened() : Next;
	if (ShownItem != Item.Get())
	{
		ShownItem = Item.Get();
		UTexture2D* Icon = Item ? UFGItemDescriptor::GetSmallIcon(Item) : nullptr;
		if (Icon) { BatteryIcon->SetBrushFromTexture(Icon); }
		BatteryIcon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (!Item)
	{
		BatteryName->SetText(LOCTEXT("NoBattery", "Pas de batterie"));
		BatteryTime->SetText(LOCTEXT("NoBattery_D", "Inventaire > emplacement BATTERIE"));
		BatteryBar->SetPercent(0.f);
		return;
	}
	const FString Name = UFGItemDescriptor::GetItemName(Item).ToString();
	BatteryName->SetText(FText::FromString(Count > 0 ? FString::Printf(TEXT("%s  +%d"), *Name, Count) : Name));
	const float Total = Battery->GetTotalMJ();
	const float Usage = Battery->GetUsageMW();
	const float Shown = Part > 0.f ? Part : 1.f;   // pas encore entamée : pleine
	BatteryBar->SetPercent(Shown);
	const bool bLast = Count == 0 && Shown < 0.25f;
	BatteryBar->SetFillColorAndOpacity(bLast ? PFBatteryUi::Red : (Item->GetName().Contains(TEXT("Photonique")) ? PFBatteryUi::Cyan : PFBatteryUi::Orange));
	const FString Reserve = FString::Printf(TEXT("%.1f GJ"), Total / 1000.f).Replace(TEXT("."), TEXT(","));
	BatteryTime->SetText(FText::FromString(Usage > 0.f ? FString::Printf(TEXT("%s  •  %s"), *Reserve, *PFBatteryUi::Duration(Total / Usage)) : Reserve));
	BatteryTime->SetColorAndOpacity(FSlateColor(bLast ? PFBatteryUi::Red : PFBatteryUi::Dim));
}

#undef LOCTEXT_NAMESPACE
