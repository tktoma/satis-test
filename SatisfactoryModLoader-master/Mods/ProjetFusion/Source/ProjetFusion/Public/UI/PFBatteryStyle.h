#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/ProgressBar.h"
#include "Styling/SlateTypes.h"

/** Couleurs et barres communes aux jauges de batterie : joueur (PFBatteryWidgets.cpp) et véhicule (PFVehicleHud.cpp). */
namespace PFBatteryUi
{
	inline const TCHAR* const FontPath = TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText");
	inline const TCHAR* const GameInventory = TEXT("/Game/FactoryGame/Interface/UI/InGame/Widget_Inventory.Widget_Inventory_C");
	inline const FLinearColor Ground = FLinearColor::FromSRGBColor(FColor(22, 23, 25, 190));
	inline const FLinearColor Trough = FLinearColor::FromSRGBColor(FColor(56, 59, 63));
	inline const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(236, 236, 236));
	inline const FLinearColor Dim = FLinearColor::FromSRGBColor(FColor(160, 166, 172));
	inline const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(229, 147, 68));
	inline const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(226, 72, 52));
	inline const FLinearColor Cyan = FLinearColor::FromSRGBColor(FColor(96, 200, 245));

	inline void StyleBar(UProgressBar* Bar)
	{
		FProgressBarStyle Style;
		Style.SetBackgroundImage(FSlateRoundedBoxBrush(Trough, 3.f));
		Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		Style.SetMarqueeImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		Bar->SetWidgetStyle(Style);
		Bar->SetFillColorAndOpacity(Orange);
	}

	inline FString Duration(float Seconds)
	{
		const int32 Whole = FMath::FloorToInt(FMath::Min(Seconds, 359999.f));
		if (Whole >= 3600) { return FString::Printf(TEXT("%d h %02d"), Whole / 3600, (Whole / 60) % 60); }
		return Whole >= 60 ? FString::Printf(TEXT("%d min %02d s"), Whole / 60, Whole % 60) : FString::Printf(TEXT("%d s"), Whole);
	}
}
