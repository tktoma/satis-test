#include "UI/PFVehicleHud.h"
#include "Core/PFBalance.h"
#include "Core/PFText.h"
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
#include "Content/PFItems.h"
#include "Content/PFResearch.h"
#include "Engine/Texture2D.h"
#include "Equipment/PFPlayerBattery.h"
#include "FGCharacterPlayer.h"
#include "FGHUD.h"
#include "FGPlayerController.h"
#include "Resources/FGItemDescriptor.h"
#include "UI/PFBatteryStyle.h"
#include "Vehicles/PFVehicleDrive.h"
#include "WheeledVehicles/FGWheeledVehicle.h"

UTextBlock* UPFVehicleHud::Text(float Size, const TCHAR* Typeface, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	if (GameFont) { Block->SetFont(FSlateFontInfo(GameFont, Size, FName(Typeface))); }
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

UWidget* UPFVehicleHud::Bar(TObjectPtr<UProgressBar>& Out, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetHeightOverride(Height);
	Out = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	PFBatteryUi::StyleBar(Out);
	Box->AddChild(Out);
	return Box;
}

TSharedRef<SWidget> UPFVehicleHud::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		GameFont = LoadObject<UObject>(nullptr, PFBatteryUi::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrush(FSlateRoundedBoxBrush(PFBatteryUi::Ground, 6.f));
		Panel->SetPadding(FMargin(12.f, 10.f));
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		UCanvasPanelSlot* PanelPlace = Canvas->AddChildToCanvas(Panel);
		// Même endroit que la jauge du pionnier, cachée en véhicule ; la vitesse et la case du jeu sont en bas au milieu.
		PanelPlace->SetAnchors(FAnchors(1.f, 0.66f, 1.f, 0.66f));
		PanelPlace->SetAlignment(FVector2D(1.0, 0.5));
		PanelPlace->SetPosition(FVector2D(-28.0, 0.0));
		PanelPlace->SetAutoSize(true);
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(270.f);
		Panel->SetContent(Width);
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Width->AddChild(Rows);

		// Batterie ou carburant entamé.
		UHorizontalBox* Fuel = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FuelRow = Fuel;
		Rows->AddChildToVerticalBox(Fuel);
		USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconBox->SetWidthOverride(44.f);
		IconBox->SetHeightOverride(44.f);
		FuelIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		IconBox->AddChild(FuelIcon);
		UHorizontalBoxSlot* IconPlace = Fuel->AddChildToHorizontalBox(IconBox);
		IconPlace->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		IconPlace->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* FuelColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBoxSlot* ColumnPlace = Fuel->AddChildToHorizontalBox(FuelColumn);
		ColumnPlace->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ColumnPlace->SetVerticalAlignment(VAlign_Center);
		FuelName = Text(11.f, TEXT("SemiBold"), PFBatteryUi::Light);
		FuelColumn->AddChildToVerticalBox(FuelName);
		FuelColumn->AddChildToVerticalBox(Bar(FuelBar, 9.f))->SetPadding(FMargin(0.f, 3.f));
		FuelTime = Text(10.f, TEXT("Regular"), PFBatteryUi::Dim);
		FuelColumn->AddChildToVerticalBox(FuelTime);

		// Vitesse engagée : quatre crans.
		UVerticalBox* GearColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		GearRow = GearColumn;
		Rows->AddChildToVerticalBox(GearColumn)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
		GearText = Text(11.f, TEXT("SemiBold"), PFBatteryUi::Light);
		GearColumn->AddChildToVerticalBox(GearText);
		UHorizontalBox* Steps = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		GearColumn->AddChildToVerticalBox(Steps)->SetPadding(FMargin(0.f, 3.f));
		for (int32 i = 0; i < PFBalance::VehicleGears; ++i)
		{
			TObjectPtr<UProgressBar> Step;
			UHorizontalBoxSlot* StepPlace = Steps->AddChildToHorizontalBox(Bar(Step, 7.f));
			StepPlace->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			StepPlace->SetPadding(FMargin(i > 0 ? 4.f : 0.f, 0.f, 0.f, 0.f));
			GearSteps.Add(Step);
		}
		GearKeys = Text(9.f, TEXT("Regular"), PFBatteryUi::Dim);
		GearColumn->AddChildToVerticalBox(GearKeys);

		// Turbo.
		UVerticalBox* TurboColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TurboRow = TurboColumn;
		Rows->AddChildToVerticalBox(TurboColumn)->SetPadding(FMargin(0.f, 9.f, 0.f, 0.f));
		TurboText = Text(11.f, TEXT("SemiBold"), PFBatteryUi::Cyan);
		TurboColumn->AddChildToVerticalBox(TurboText);
		TurboColumn->AddChildToVerticalBox(Bar(TurboBar, 9.f))->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
	}
	return Super::RebuildWidget();
}

void UPFVehicleHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Panel) { return; }
	const AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer());
	const AFGWheeledVehicle* Vehicle = Controller ? Cast<AFGWheeledVehicle>(Controller->GetPawn()) : nullptr;
	const APFPlayerBattery* State = Vehicle ? APFPlayerBattery::Find(Vehicle->GetDriver()) : nullptr;
	AFGHUD* Screen = Controller ? Cast<AFGHUD>(Controller->GetHUD()) : nullptr;
	const bool bFuel = PFVehicle::NeedsFuel(Vehicle);
	const int32 Gears = State ? PFResearch::GetVehicleGears(GetWorld()) : 0;
	const bool bShow = State && State->GetDriven() == Vehicle && (bFuel || Gears > 0) && (!Screen || Screen->GetHUDVisibility());
	const ESlateVisibility Wanted = bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (Panel->GetVisibility() != Wanted) { Panel->SetVisibility(Wanted); }
	if (!bShow) { return; }

	const PFVehicle::FFuel Fuel = PFVehicle::GetFuel(Vehicle);
	const bool bPhotonic = bFuel && Fuel.Item && Fuel.Item->IsChildOf(UPFDesc_BatteriePhotonique::StaticClass());
	const bool bTurbo = State->IsTurboOn();
	const float Turbo = State->GetTurboCharge();
	const FLinearColor TurboColor = bTurbo ? FLinearColor::White : Turbo >= 1.f ? PFBatteryUi::Cyan : PFBatteryUi::Orange;
	TurboBar->SetPercent(Turbo);
	TurboBar->SetFillColorAndOpacity(TurboColor);
	const float Now = PFVehicle::FullThrottleMW(Vehicle, State->GetGear()) * PFVehicle::GetThrottle(Vehicle) + (bTurbo ? PFBalance::VehicleTurboMW : 0.f);
	UsageMW = FMath::FInterpTo(UsageMW, Now, InDeltaTime, 4.f);
	Timer -= InDeltaTime;
	if (Timer > 0.f) { return; }
	Timer = 0.1f;

	FuelRow->SetVisibility(bFuel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	GearRow->SetVisibility(Gears > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	TurboRow->SetVisibility(bPhotonic ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (Gears > 0)
	{
		const int32 Gear = State->GetGear();
		GearText->SetText(FText::FromString(PF_PRINTF(TEXT("Vitesse %d / %d  •  +%d %%"), TEXT("Gear %d / %d  •  +%d%%"), Gear, Gears, FMath::RoundToInt(100.f * PFBalance::VehicleGearShare * Gear))));
		GearKeys->SetText(FText::FromString(PF_TR(TEXT("Maj : monter  •  Ctrl : descendre"), TEXT("Shift: up  •  Ctrl: down"))));
		for (int32 i = 0; i < GearSteps.Num(); ++i)
		{
			GearSteps[i]->SetPercent(i < Gear ? 1.f : 0.f);
			GearSteps[i]->SetFillColorAndOpacity(PFBatteryUi::Orange);
			GearSteps[i]->SetRenderOpacity(i < Gears ? 1.f : 0.3f);          // pas encore recherchée
		}
	}
	if (bPhotonic)
	{
		TurboText->SetText(FText::FromString(bTurbo ? PF_TR(TEXT("TURBO"), TEXT("TURBO"))
			: Turbo >= 1.f ? PF_TR(TEXT("Turbo prêt  •  tenir le clic droit"), TEXT("Turbo ready  •  hold right click"))
			: PF_TR(TEXT("Turbo : recharge"), TEXT("Turbo: recharging"))));
		TurboText->SetColorAndOpacity(FSlateColor(TurboColor));
	}
	if (!bFuel) { return; }

	if (ShownItem != Fuel.Item.Get())
	{
		ShownItem = Fuel.Item.Get();
		UTexture2D* Icon = Fuel.Item ? UFGItemDescriptor::GetSmallIcon(Fuel.Item) : nullptr;
		if (Icon) { FuelIcon->SetBrushFromTexture(Icon); }
		FuelIcon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (!Fuel.Item)
	{
		FuelName->SetText(FText::FromString(PF_TR(TEXT("Pas de batterie ni de carburant"), TEXT("No battery or fuel"))));
		FuelTime->SetText(FText::GetEmpty());
		FuelBar->SetPercent(0.f);
		return;
	}
	const FString Name = UFGItemDescriptor::GetItemName(Fuel.Item).ToString();
	FuelName->SetText(FText::FromString(Fuel.Count > 0 ? FString::Printf(TEXT("%s  +%d"), *Name, Fuel.Count) : Name));
	const bool bOpened = Fuel.ChargeMJ > 0.f && Fuel.CapacityMJ > 0.f;
	const float Part = bOpened ? Fuel.ChargeMJ / Fuel.CapacityMJ : 1.f;         // pas encore entamée : pleine
	const float Total = Fuel.ChargeMJ + (Fuel.Next ? Fuel.Count * UFGItemDescriptor::GetEnergyValue(Fuel.Next) : 0.f);
	const bool bLast = Fuel.Count == 0 && Part < 0.25f;
	FuelBar->SetPercent(Part);
	FuelBar->SetFillColorAndOpacity(bLast ? PFBatteryUi::Red : bPhotonic ? PFBatteryUi::Cyan : PFBatteryUi::Orange);
	const FString Reserve = FString::Printf(TEXT("%.1f GJ"), Total / 1000.f).Replace(TEXT("."), PFText::IsFrench() ? TEXT(",") : TEXT("."));
	FuelTime->SetText(FText::FromString(UsageMW > 1.f ? FString::Printf(TEXT("%s  •  %d MW  •  %s"), *Reserve, FMath::RoundToInt(UsageMW), *PFBatteryUi::Duration(Total / UsageMW)) : Reserve));
	FuelTime->SetColorAndOpacity(FSlateColor(bLast ? PFBatteryUi::Red : PFBatteryUi::Dim));
}
