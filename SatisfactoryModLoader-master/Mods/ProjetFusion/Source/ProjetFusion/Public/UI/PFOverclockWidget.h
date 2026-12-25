#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFOverclockWidget.generated.h"

class AFGBuildableFactory;
class UCanvasPanel;
class UCanvasPanelSlot;
class UEditableText;
class USlider;
class UTextBlock;
class UImage;
class UBorder;
class UMaterialInstanceDynamic;
class UPFOverclockWidget;
class UWidget;

/** Outils communs aux panneaux du mod posés dans Widget_Overclock (celui-ci et UPFLaserPanelWidget). */
namespace PFWidgetTools
{
	/** Panneau d'overclock du jeu qui contient ce widget. */
	UUserWidget* FindGameOverclock(const UObject* From);
	/** Machine de la fenêtre : lue dans le panneau du jeu, sinon en remontant la hiérarchie des widgets. */
	AFGBuildableFactory* FindFactory(const UUserWidget* GameOverclock, const UWidget* From);
	/** Recopie le style d'un widget du jeu sur le nôtre (même classe). */
	void CopyStyle(const UWidget* From, UWidget* To, bool bCopyText);
	/** « 250 », « 250% », « 237,5 » → nombre. Faux si le texte n'est pas un nombre. */
	bool ParseNumber(const FText& Text, float& Out);
	/** Jauge de chaleur : position (0 = chaleur normale, 1 = arrêt de sécurité), couleur, température. */
	float HeatAlpha(const AFGBuildableFactory* Machine, const UObject* Context, float& OutTemperature);
	FLinearColor HeatColor(float Alpha);
}

/**
 * Zone cliquable posée sur un emplacement de shards du jeu (le jeu n'en gère qu'un par emplacement).
 * Clic gauche : pose un shard de l'inventaire ; clic droit : en retire un ; glisser-déposer d'un shard : le pose.
 * Construite en C++ par UPFOverclockWidget, aucun Blueprint.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFShardSlotCatcher : public UUserWidget
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UPFOverclockWidget> OwnerPanel;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

private:
	/** Cadre transparent (reçoit la souris), légèrement éclairé au survol. */
	UPROPERTY(Transient) TObjectPtr<UBorder> Highlight;
};

/**
 * Panneau d'overclock du mod (jusqu'à 400 %), copie conforme du panneau du jeu (Widget_Overclock).
 *
 * Entièrement en C++ : aucun Blueprint. Le module d'instance de jeu l'insère dans le panneau du jeu
 * (Overlay « mOverClockPanel », juste sous le CanvasPanel du jeu) avec le hook de widget de SML.
 *
 * Quand « Thermodynamique avancée » est débloquée et que la machine chauffe :
 *  - les morceaux du jeu qui ne savent pas aller au-delà de 250 % sont cachés (barre, curseur,
 *    textes de gauche, graduations) ;
 *  - ce widget affiche à leur place des copies exactes (mêmes positions, polices, couleurs, textures,
 *    matériau de barre, styles recopiés depuis les widgets du jeu au lancement) ;
 *  - les 3 emplacements de shards du jeu restent ceux du jeu (2 shards par emplacement) et tombent
 *    pile sur les tranches 100→200, 200→300 et 300→400 % de la barre ;
 *  - une ligne en plus donne la production réelle avec le rendement de chaleur.
 * Sinon il se replie et le panneau du jeu est rendu tel quel.
 *
 * Les valeurs sont en pourcentage (100 = vitesse normale).
 */
UCLASS(Blueprintable)
class PROJETFUSION_API UPFOverclockWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Machine affichée (trouvée automatiquement dans le panneau du jeu). Peut être nulle. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	AFGBuildableFactory* GetFactory() const { return Factory.Get(); }

	/** Vrai si le panneau du mod remplace celui du jeu. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	bool IsPanelActive() const;

	/** Vitesse réglée (en attente d'application), en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetPercent() const;

	/** Vitesse minimum autorisée, en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetMinPercent() const;

	/** Vitesse maximum avec les shards actuellement posés, en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetMaxPercent() const;

	/** Vitesse au bout de la barre (tous les emplacements pleins : 400 %), en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetCapacityPercent() const;

	/** Shards d'overclock posés dans la machine. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	int32 GetShardCount() const;

	/** Shards d'overclock que la machine peut accueillir (6 après l'amélioration). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	int32 GetShardCapacity() const;

	/** Position sur la barre (0 à 1) d'un pourcentage, avec la géométrie du jeu (0-100 % sur 40 %, puis une tranche par emplacement). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float PercentToFraction(float Percent) const;

	/** Pourcentage correspondant à une position sur la barre (0 à 1). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float FractionToPercent(float Fraction) const;

	/** Production visée par minute à ce pourcentage (premier produit de la recette). -1 si inconnue. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetTargetRatePerMinute(float Percent) const;

	/** Texte prêt à afficher, comme le jeu, ex. « 237,5 % ». */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	static FText FormatPercent(float Percent);

	/** Règle la vitesse (bornée entre min et max). Fonctionne aussi en multijoueur. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void SetPercent(float Percent);

	/** Pose un shard de l'inventaire du joueur dans la machine. Fonctionne aussi en multijoueur. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void AddShard();

	/** Retire un shard de la machine et le rend au joueur. Fonctionne aussi en multijoueur. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void RemoveShard();

	/** Règle la vitesse depuis un texte saisi (« 250 », « 250% », « 237,5 »). Ignore un texte invalide. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void SetPercentFromText(const FText& Text);

	/** Règle la vitesse depuis une production par minute saisie (« 45 », « 22,5 »). Ignore un texte invalide. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void SetRateFromText(const FText& Text);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandlePercentCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION()
	void HandleRateCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION()
	void HandleSliderChanged(float Value);
	UFUNCTION()
	void HandleSliderCaptureBegin();
	UFUNCTION()
	void HandleSliderCaptureEnd();

private:
	/** Panneau du jeu qui nous contient, et ses widgets utiles (trouvés par nom). */
	void FindGameWidgets();
	/** Construit nos widgets (une seule fois) en recopiant les styles de ceux du jeu. */
	void BuildLayout();
	/** Cache (ou rend) les morceaux du jeu remplacés par les nôtres. */
	void ApplyGameVisibility(bool bHideGame);
	void UpdateVisibility();
	void RefreshDisplay();
	/** Paramètres du matériau de barre (lus sur celui du jeu) : emplacements débloqués, proportions. */
	void ReadBarParameters();
	float GetBasePercent() const;
	float GetPercentPerSlot() const;
	/** Nombre de tranches d'emplacements sur la barre (NumShards − 1). */
	float GetBarSegments() const { return FMath::Max(BarNumSlots - 1.f, 1.f); }
	/** Shards posés / place dans l'emplacement n° Index (ordre des emplacements du jeu). */
	void GetSlotShards(int32 Index, int32& OutCount, int32& OutSize) const;
	void RefreshHeatGauge();
	void RefreshShardSlots();

	/** Remonte la hiérarchie des widgets jusqu'à trouver la machine du panneau du jeu. */
	AFGBuildableFactory* FindFactory() const;

	TWeakObjectPtr<AFGBuildableFactory> Factory;
	TWeakObjectPtr<UUserWidget> GameOverclock;
	/** Barre du jeu (pour lire ses réglages de matériau) et textes du jeu recopiés en continu. */
	TWeakObjectPtr<UImage> GameBar;
	TWeakObjectPtr<UTextBlock> GameTargetRateLabel;
	TWeakObjectPtr<UTextBlock> GameRateUnitLabel;

	/** Widgets du jeu modifiés quand notre panneau est actif (cachés, ou visibles mais plus cliquables),
	 *  la visibilité voulue et leur visibilité d'origine. */
	TArray<TWeakObjectPtr<UWidget>> HiddenGameWidgets;
	TArray<ESlateVisibility> ActiveVisibility;
	TArray<ESlateVisibility> SavedVisibility;
	/** Emplacements de shards du jeu : conteneur (position, taille) et texte « 1/1 » réécrit en « x/2 ». */
	TArray<TWeakObjectPtr<UWidget>> GameShardSlots;
	TArray<TWeakObjectPtr<UTextBlock>> GameShardLabels;
	bool bGameHidden = false;

	// Nos widgets (construits en C++ dans notre WidgetTree).
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> RootCanvas;
	UPROPERTY(Transient) TObjectPtr<UImage> BarImage;
	UPROPERTY(Transient) TObjectPtr<USlider> SpeedSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ClockSpeedLabel;
	UPROPERTY(Transient) TObjectPtr<UEditableText> SpeedInput;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TargetRateLabel;
	UPROPERTY(Transient) TObjectPtr<UEditableText> RateInput;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RateUnitLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeatText;
	/** Jauge de chaleur : segments du dégradé (orange du jeu → rouge vif) et température. */
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> HeatSegments;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeatTempText;
	UPROPERTY(Transient) TObjectPtr<UWidget> HeatGauge;
	UPROPERTY(Transient) TArray<TObjectPtr<UPFShardSlotCatcher>> ShardCatchers;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> BarLabels;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BarMaterial;

	float RefreshTimer = 0.f;
	/** Vrai pendant qu'on fait glisser le curseur : on affiche la valeur visée sans l'envoyer. */
	bool bDragging = false;
	float DragPercent = 100.f;
	/** Vrai pendant que le code déplace lui-même le curseur (selon la version du moteur, cela déclenche OnValueChanged). */
	bool bSettingSlider = false;

	// Matériau de barre du jeu : MM_UI_OverclockingSlider (valeurs par défaut du matériau).
	/** « NumShards » du matériau : le jeu y met le nombre d'emplacements + 1 (segments = NumShards − 1). */
	float BarNumSlots = 4.f;
	float BarBigRatio = 2.f;
	float BarSmallRatio = 1.f;
	float BarSpacing = 1.f;
};
