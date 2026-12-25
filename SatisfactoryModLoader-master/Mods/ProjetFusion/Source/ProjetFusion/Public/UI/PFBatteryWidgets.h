#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFBatteryWidgets.generated.h"

class APFPlayerBattery;
class UBorder;
class UButton;
class UImage;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
class UWidget;

/**
 * Emplacement de batterie dans la page d'équipement (2026-12-24) : la case du jeu, avec son glisser-déposer, sur l'inventaire à une case de
 * APFPlayerBattery, et la charge de la batterie entamée juste dessous.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFBatterySlotWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Connect();
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Column;
	UPROPERTY(Transient) TObjectPtr<UUserWidget> GameSlot;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> Charge;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> State;
	TWeakObjectPtr<APFPlayerBattery> Battery;
	float Timer = 0.f;
};

/**
 * Choix de priorité des Blade Runners Mk2 (2026-12-25), sous les emplacements de la page d'équipement : double saut ou sac à dos d'abord.
 * Visible seulement quand ils sont portés.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFJumpChoiceWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void ChooseJump() { Choose(false); }
	UFUNCTION() void ChoosePack() { Choose(true); }
	void Choose(bool bPackFirst);
	void Refresh();
	UPROPERTY(Transient) TObjectPtr<UWidget> Body;
	UPROPERTY(Transient) TObjectPtr<UButton> JumpButton;
	UPROPERTY(Transient) TObjectPtr<UButton> PackButton;
	float Timer = 0.f;
	int32 Drawn = -1;
	/** Choix fait ici, affiché tout de suite chez un joueur invité, en attendant la réponse de l'hôte. */
	int32 Asked = -1;
	float AskedTime = 0.f;
};

/** Jauge à l'écran : batterie entamée, réserve, temps restant à ce rythme, et points du bouclier. Visible avec un équipement sur batterie. */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFBatteryHud : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UTextBlock* Text(float Size, const TCHAR* Typeface, const FLinearColor& Color);
	UPROPERTY(Transient) TObjectPtr<UBorder> Panel;
	UPROPERTY(Transient) TObjectPtr<UImage> BatteryIcon;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BatteryName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BatteryTime;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> BatteryBar;
	UPROPERTY(Transient) TObjectPtr<UWidget> ShieldRow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ShieldText;
	UPROPERTY(Transient) TObjectPtr<UWidget> BatteryRow;
	UPROPERTY(Transient) TObjectPtr<UWidget> JumpRow;
	UPROPERTY(Transient) TObjectPtr<UImage> JumpIcon;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JumpText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JumpOrder;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ShieldBar;
	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;
	UPROPERTY(Transient) TObjectPtr<UClass> ShownItem;
	float Timer = 0.f;
	float ShieldShown = 0.f;
	float JumpLight = 1.f;
};
