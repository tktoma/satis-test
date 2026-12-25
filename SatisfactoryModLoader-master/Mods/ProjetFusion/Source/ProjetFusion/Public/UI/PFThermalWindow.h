#pragma once

#include "CoreMinimal.h"
#include "UI/FGInteractWidget.h"
#include "PFThermalWindow.generated.h"

class AFGBuildableFactory;
class UTextBlock;
class UImage;
class UBorder;
class USizeBox;
class UPanelWidget;
class UVerticalBox;
class UHorizontalBox;
class UWidget;

/** Une ligne « machine reliée » de la fenêtre du radiateur. */
USTRUCT()
struct FPFMachineRow
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UWidget> Root = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Abbr = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Name = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Temp = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Efficiency = nullptr;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> Segments;
};

/** Une barre du graphique des échanges du réservoir (partie haute = charge, basse = rend du froid). */
USTRUCT()
struct FPFExchangeBar
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<USizeBox> Up = nullptr;
	UPROPERTY(Transient) TObjectPtr<USizeBox> Down = nullptr;
};

/**
 * Fenêtre du radiateur, des refroidisseurs et du réservoir de froid, dans le style des fenêtres du jeu.
 * Entièrement en C++ : cadre du jeu (Widget_Window_DarkMode, titre et bouton de fermeture) et contenu construit ici.
 * - Radiateur / refroidisseur : réseau thermique (bilan, machines reliées avec leur température en dégradé et leur
 *   rendement), état de l'appareil (marche, pause, sans courant), refroidissement donné, électricité, part du réseau,
 *   et le panneau Overclock du jeu (avec le panneau 400 % du mod).
 * - Réservoir de froid : jauge du froid stocké, état (charge, rend du froid), échange, temps avant plein / vide,
 *   graphique des échanges depuis l'ouverture, résumé du réseau.
 * - Cheminée de dégazage : jauge du débit relâché, état, gaz relâchés, électricité, graphique du débit des
 *   2 dernières minutes, état de chaque port de tuyau (gaz, liquide refusé, rien de branché).
 * - Modules de foreuse et d'extracteur : réserve de sortie, état, foreuse rattachée, électricité ajoutée,
 *   surplus et sous-produit, graphique du surplus des 2 dernières minutes, état de chaque sortie.
 * - Piège magnétique (25/12) : jauge de l'antimatière stockée, état, accumulateur, électricité, prochaine antimatière, sorties.
 * Dans le Blueprint du bâtiment : Interact Widget Class = PFThermalWindow (les modules et le piège la prennent d'eux-mêmes).
 */
UCLASS(Blueprintable)
class PROJETFUSION_API UPFThermalWindow : public UFGInteractWidget
{
	GENERATED_BODY()
public:
	UPFThermalWindow(const FObjectInitializer& ObjectInitializer);

	/** Bâtiment affiché (l'objet avec lequel le joueur a interagi). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion")
	AFGBuildableFactory* GetBuilding() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Bouton de fermeture du cadre du jeu (son délégué OnClose). */
	UFUNCTION()
	void HandleWindowClose();

private:
	void BuildLayout();
	UWidget* BuildCoolerBody();
	UWidget* BuildReservoirBody();
	UWidget* BuildVentBody();
	UWidget* BuildModuleBody();
	UWidget* BuildTrapBody();
	void RefreshCooler();
	void RefreshReservoir();
	void RefreshVent();
	void RefreshModule();
	void RefreshTrap();
	bool IsReservoir() const;
	bool IsVent() const;
	bool IsModule() const;
	bool IsTrap() const;

	// Petits outils de construction
	UTextBlock* Text(const FString& Value, float Size, const TCHAR* Typeface, const FLinearColor& Color);
	UBorder* Panel(const FLinearColor& Color, const FMargin& Padding, float Radius = 8.f);
	USizeBox* Sized(UWidget* Content, float Width, float Height);
	UWidget* StatCard(const FString& Label, UTextBlock*& OutValue, UTextBlock** OutSub, const FLinearColor& Background);
	UHorizontalBox* SegmentBar(int32 Count, TArray<TObjectPtr<UImage>>& OutSegments);

	UPROPERTY(Transient) TObjectPtr<UUserWidget> GameWindow;
	UPROPERTY(Transient) TObjectPtr<UUserWidget> GameOverclock;
	UPROPERTY(Transient) TObjectPtr<UPanelWidget> FallbackFrame;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FallbackTitle;

	// Radiateur / refroidisseur
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NetCountText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NetHeatText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NetCoolingText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NetCablesText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NoNetworkText;
	UPROPERTY(Transient) TArray<FPFMachineRow> MachineRows;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MoreMachinesText;
	UPROPERTY(Transient) TObjectPtr<UImage> StateDot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StateText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StateSubText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CoolingText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CoolingFormulaText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PowerText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> ShareFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ShareText;

	// Réservoir
	UPROPERTY(Transient) TObjectPtr<USizeBox> TankFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TankPercentText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TankStoredText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResStateText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResStateSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResExchangeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResTimeLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResTimeText;
	UPROPERTY(Transient) TArray<FPFExchangeBar> ExchangeBars;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResMachinesText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResHeatText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResCoolingText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResReservoirsText;

	// Cheminée de dégazage
	UPROPERTY(Transient) TObjectPtr<USizeBox> FlowFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FlowPercentText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FlowValueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VentStateText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VentStateSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VentGasText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VentGasSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VentPowerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VentPowerSub;
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> FlowBars;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FlowScaleText;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> PortNames;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> PortStates;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> PortDots;
	UPROPERTY(Transient) TArray<TObjectPtr<UWidget>> PortCells;

	// Modules de foreuse / d'extracteur
	UPROPERTY(Transient) TObjectPtr<USizeBox> ModFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModFillPercent;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModFillValue;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModFillSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModStateText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModStateSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModMinerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModMinerSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModPowerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModPowerSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModSurplusLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModSurplusValue;
	UPROPERTY(Transient) TObjectPtr<USizeBox> ModSurplusBar;
	UPROPERTY(Transient) TObjectPtr<UWidget> ModByproductRow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModByproductLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModByproductValue;
	UPROPERTY(Transient) TObjectPtr<USizeBox> ModByproductBar;
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> ModBars;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModScaleText;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ModOutStates;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> ModOutDots;

	// Piège magnétique
	UPROPERTY(Transient) TObjectPtr<USizeBox> TrapFill;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapCount;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapCountSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapStateText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapStateSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapAccuText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapAccuSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapPowerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapPowerSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapNextText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> TrapNextBar;
	UPROPERTY(Transient) TObjectPtr<UImage> TrapOutDot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TrapOutText;

	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;
	bool bBuiltForReservoir = false;
	bool bBuiltForVent = false;
	bool bBuiltForModule = false;
	bool bBuiltForTrap = false;
	float RefreshTimer = 0.f;
	float SampleTimer = 0.f;
	/** Échanges du réservoir relevés toutes les 5 s depuis l'ouverture (°C, + charge, - décharge). */
	TArray<float> ExchangeHistory;
};
