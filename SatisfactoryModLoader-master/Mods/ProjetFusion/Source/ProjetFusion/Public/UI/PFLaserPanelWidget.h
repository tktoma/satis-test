#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFLaserPanelWidget.generated.h"

class AFGBuildableFactory;
class AFGBuildableResourceExtractor;
class APFDrillModule;
class UBorder;
class UCanvasPanel;
class UEditableText;
class UImage;
class USlider;
class UTextBlock;

/** Une sortie de la machine laser : la sienne, ou une de celles du module. */
USTRUCT()
struct FPFLaserCell
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UBorder> Card = nullptr;
	UPROPERTY(Transient) TObjectPtr<UBorder> Track = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Title = nullptr;
	UPROPERTY(Transient) TObjectPtr<UImage> Dot = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Value = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> State = nullptr;
	/** Ce qui défile sur le tapis ou dans le tuyau. */
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> Loads;
	/** Tranche de la barre du bas : fond et partie remplie. */
	UPROPERTY(Transient) TObjectPtr<UImage> Bar = nullptr;
	UPROPERTY(Transient) TObjectPtr<UImage> BarFill = nullptr;
	/** Débit de cette sortie, en part de son maximum (0 à 1). */
	float Flow = 0.f;
};

/**
 * Panneau de réglage de la foreuse laser et de l'extracteur laser (2026-12-25, demande de tktoma), à la place du panneau d'overclock du jeu :
 *  - ni shards ni pourcentage : un curseur du minimum au maximum, en objets ou en m³ par minute. L'échelle va jusqu'au meilleur module
 *    (foreuse 4 × 1 200 = 4 800, extracteur 3 × 1 200 = 3 600) ; le curseur s'arrête à ce que permet le module posé ;
 *  - une carte par sortie : débit, ce qui est branché, et si ce branchement suit ;
 *  - une ligne pour le sous-produit du module : débit, et si son tuyau suit ;
 *  - la température et l'électricité au débit réglé.
 * Posé par un hook dans Widget_Overclock, il se cache sur toutes les autres machines. Mêmes positions que le panneau du jeu (500 × 145).
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFLaserPanelWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Machine à qui ce panneau est destiné. */
	static bool IsLaser(const AActor* Machine);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void HandleSliderChanged(float NewValue);
	UFUNCTION() void HandleCaptureBegin();
	UFUNCTION() void HandleCaptureEnd();
	UFUNCTION() void HandleRateCommitted(const FText& NewText, ETextCommit::Type CommitMethod);

private:
	static constexpr int32 MaxCells = 4;
	static constexpr int32 LoadsPerCell = 4;

	void BuildLayout();
	UTextBlock* NewText(const TCHAR* GameName, float Size, const FLinearColor& Color);
	/** Cache le contenu du panneau du jeu (ou le rend). */
	void ApplyGameVisibility(bool bLaser);
	/** Place les cartes et les tranches pour 3 ou 4 sorties. */
	void Arrange(int32 Count);
	void Refresh();
	void RefreshByproduct(const AFGBuildableResourceExtractor* Machine, const APFDrillModule* Module, float Rate, float Potential, int32 Outputs, bool bPump, const FString& Problem);
	void Animate(float DeltaTime);
	void SendRate(float Rate);
	/** Débit voulu → débit possible : bornes, pas de 10, accroche sur les tranches de 1 200. */
	float SnapRate(float Rate) const;

	TWeakObjectPtr<UUserWidget> GameOverclock;
	TWeakObjectPtr<AFGBuildableFactory> Factory;
	bool bGameHidden = false;
	ESlateVisibility ContentVisibility = ESlateVisibility::Visible;
	ESlateVisibility LockedVisibility = ESlateVisibility::Visible;
	FText GameLabel;
	/** Affichage du haut (électricité, durée, productivité) : la durée d'un cycle (0,05 s) y chevauche l'électricité. */
	TWeakObjectPtr<UUserWidget> ProductionDisplay;
	int32 DisplayTries = 0;

	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Root;
	UPROPERTY(Transient) TArray<FPFLaserCell> Cells;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> Ticks;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> HeatSegments;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeatText;
	UPROPERTY(Transient) TObjectPtr<UEditableText> RateInput;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> UnitText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PowerText;
	UPROPERTY(Transient) TObjectPtr<USlider> Slider;
	UPROPERTY(Transient) TObjectPtr<UImage> SideIcon;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SideText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SideState;

	int32 Arranged = 0;
	/** Débit maximal avec le module posé, au bout de l'échelle, et le plus petit permis par le jeu. */
	float Available = 1200.f;
	float FullScale = 4800.f;
	float Lowest = 12.f;
	float RefreshTimer = 0.f;
	float Phase = 0.f;
	bool bRunning = false;
	bool bDragging = false;
	float DragRate = 0.f;
	bool bSettingSlider = false;
};
