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
	UPROPERTY(Transient) TObjectPtr<UButton> Choose = nullptr;      // toute la carte : montre cette cuve dans la fenêtre du jeu
};

/**
 * Les quatre cuves du quai à fluide Mk2 et du wagon Mk2 (2026-12-25), à droite de la fenêtre du jeu, qui ne montre que la première. Contenu, tuyaux
 * branchés, et un bouton pour vider chaque cuve (deux clics, refusé si le contenu est radioactif). Caché sur les quais et les wagons du jeu.
 *
 * Un clic sur une cuve la montre dans la fenêtre du jeu (tktoma, 25/12) : grand réservoir, nom, icône, quantité, débits, et la poignée de purge,
 * qui vide alors cette cuve-là. La fenêtre du jeu lit toujours la première case : son drapeau « purge en cours » la fait taire, et on remplit
 * son affichage à sa place.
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
	void AskFlush(int32 Tank);
	void Choose(int32 Tank);
	UFUNCTION() void ChooseTank0() { Choose(0); }
	UFUNCTION() void ChooseTank1() { Choose(1); }
	UFUNCTION() void ChooseTank2() { Choose(2); }
	UFUNCTION() void ChooseTank3() { Choose(3); }

	/** Prend la main sur l'affichage de la fenêtre du jeu, une fois. Faux si ses pièces ne sont pas trouvées (mise à jour du jeu). */
	bool TakeOver();
	void ShowInGameWindow();
	/** Poignée de purge du jeu, tirée jusqu'au bout. Mêmes paramètres que ses événements : quai (module), wagon (poignée seule). */
	UFUNCTION() void OnPlatformFlush(bool bNetwork, double DrainDuration);
	UFUNCTION() void OnWagonFlush(double DrainDuration);
	UFUNCTION() void OnDrained();

	UPROPERTY(Transient) TArray<FPFTankCard> Cards;
	UPROPERTY(Transient) TObjectPtr<UWidget> Body;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Help;
	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;
	TWeakObjectPtr<AActor> Holder;
	float Timer = 0.f;
	int32 Armed = INDEX_NONE;          // cuve dont on attend le second clic
	float ArmedTime = 0.f;

	TWeakObjectPtr<UUserWidget> Window;        // fenêtre du jeu
	TWeakObjectPtr<UUserWidget> Display;       // quai : BPW_PipeModule ; wagon : la fenêtre elle-même
	bool bTakenOver = false;
	bool bGaveUp = false;
	bool bChosen = false;
	bool bDraining = false;                    // la poignée du jeu joue son animation : ne pas y toucher
	int32 Shown = 0;
	TWeakObjectPtr<UClass> ShownFluid;
	bool bRefreshFluid = true;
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
