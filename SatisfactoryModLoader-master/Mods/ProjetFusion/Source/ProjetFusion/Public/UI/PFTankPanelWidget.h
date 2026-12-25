#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFTankPanelWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UProgressBar;
class USlider;
class UTextBlock;

/** Une cuve dans le panneau. */
USTRUCT()
struct FPFTankCard
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UImage> Icon = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Name = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Amount = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Pipes = nullptr;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> Level = nullptr;
	UPROPERTY(Transient) TObjectPtr<UButton> Flush = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FlushText = nullptr;
};

/**
 * Les quatre cuves du quai à fluide Mk2 et du wagon Mk2 (2026-12-25), à droite de la fenêtre du jeu, qui ne montre que la première. Contenu, tuyaux
 * branchés, et un bouton pour vider chaque cuve (deux clics, refusé si le contenu est radioactif). Caché sur les quais et les wagons du jeu.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFTankPanelWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UTextBlock* Text(const FString& Value, float Size, const TCHAR* Typeface, const FLinearColor& Color);
	void BuildLayout();
	void Refresh();
	void ClickFlush(int32 Tank);
	UFUNCTION() void FlushTank0() { ClickFlush(0); }
	UFUNCTION() void FlushTank1() { ClickFlush(1); }
	UFUNCTION() void FlushTank2() { ClickFlush(2); }
	UFUNCTION() void FlushTank3() { ClickFlush(3); }

	UPROPERTY(Transient) TArray<FPFTankCard> Cards;
	UPROPERTY(Transient) TObjectPtr<UWidget> Body;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Help;
	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;
	TWeakObjectPtr<AActor> Holder;
	float Timer = 0.f;
	int32 Armed = INDEX_NONE;          // cuve dont on attend le second clic
	float ArmedTime = 0.f;
};

/**
 * Posé par un hook dans la poignée de purge du jeu (BPW_FlushHandle : tuyaux, réservoirs, quais, wagons) : quand le contenu est radioactif, la
 * poignée est couverte et bloquée (2026-12-25, tktoma : « empêche de purger les ressources quand c'est radioactif »).
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFFlushGuard : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION() void Check();
	bool IsRadioactive() const;

	UPROPERTY(Transient) TObjectPtr<UBorder> Cover;
	FTimerHandle CheckTimer;
	bool bLocked = false;
};
