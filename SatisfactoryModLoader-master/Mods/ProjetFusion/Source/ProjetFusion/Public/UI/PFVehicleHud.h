#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFVehicleHud.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UProgressBar;
class UTextBlock;
class UWidget;

/**
 * Écran de conduite (2026-12-25, tktoma : « une barre d'utilisation des batteries », puis « un indicateur » pour le turbo). Au bord droit, comme
 * la jauge du pionnier : batterie ou carburant entamé, réserve, consommation et temps restant ; vitesse engagée ; jauge du turbo.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFVehicleHud : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UTextBlock* Text(float Size, const TCHAR* Typeface, const FLinearColor& Color);
	UWidget* Bar(TObjectPtr<UProgressBar>& Out, float Height);
	UPROPERTY(Transient) TObjectPtr<UBorder> Panel;
	UPROPERTY(Transient) TObjectPtr<UWidget> FuelRow;
	UPROPERTY(Transient) TObjectPtr<UImage> FuelIcon;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FuelName;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> FuelBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FuelTime;
	UPROPERTY(Transient) TObjectPtr<UWidget> GearRow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> GearText;
	UPROPERTY(Transient) TArray<TObjectPtr<UProgressBar>> GearSteps;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> GearKeys;
	UPROPERTY(Transient) TObjectPtr<UWidget> TurboRow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TurboText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> TurboBar;
	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;
	UPROPERTY(Transient) TObjectPtr<UClass> ShownItem;
	float Timer = 0.f;
	float UsageMW = 0.f;
};
