#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Resources/FGItemDescriptor.h"
#include "PFPortFilterWidget.generated.h"

class AFGBuildableTrainPlatformCargo;
class UBorder;
class UEditableTextBox;
class UImage;
class UPFPortFilterWidget;
class USizeBox;
class UTextBlock;
class UWrapBox;

/** Case cliquable : une sortie du quai (Item vide, bPort) ou une ressource à choisir. */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFPortTile : public UUserWidget
{
	GENERATED_BODY()
public:
	TWeakObjectPtr<UPFPortFilterWidget> OwnerPanel;
	int32 Port = INDEX_NONE;                          // case d'une sortie
	TSubclassOf<UFGItemDescriptor> Item;              // case d'une ressource (vide : ordre de l'inventaire)

	/** Contenu et couleur au repos ; à appeler avant l'affichage. */
	void Setup(UWidget* Content, const FLinearColor& Color, const FMargin& InPadding);
	void SetBaseColor(const FLinearColor& Color);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:
	void Paint(bool bHover);
	UPROPERTY(Transient) TObjectPtr<UBorder> Frame;
	UPROPERTY(Transient) TObjectPtr<UWidget> Inner;
	FLinearColor BaseColor = FLinearColor::White;
	FMargin InnerPadding;
};

/** Une sortie du quai dans le panneau. */
USTRUCT()
struct FPFPortCard
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<UPFPortTile> Tile = nullptr;
	UPROPERTY(Transient) TObjectPtr<UImage> Icon = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Name = nullptr;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> State = nullptr;
};

/**
 * Panneau « Sorties » ajouté à droite de la fenêtre du quai de fret (2026-12-23), entièrement en C++. Les 4 cartes sont à la place des 4 sorties
 * quand on regarde le quai de face ; un clic sur une carte puis sur une ressource la règle. Clic droit sur une carte : ordre de l'inventaire.
 * Les ressources du quai viennent en premier, puis toutes celles que l'usine sait produire (recherche par nom). Caché sur les autres quais.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFPortFilterWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void ClickPort(int32 Port, bool bReset);
	void ClickItem(TSubclassOf<UFGItemDescriptor> Item);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	AFGBuildableTrainPlatformCargo* FindPlatform() const;
	UTextBlock* Text(const FString& Value, float Size, const TCHAR* Typeface, const FLinearColor& Color);
	void BuildLayout();
	void Apply(int32 Port, TSubclassOf<UFGItemDescriptor> Item);
	void RefreshCards();
	/** Refait la liste des ressources si le contenu du quai ou la recherche a changé. */
	void RefreshItems(bool bForce);
	UPFPortTile* MakeItemTile(TSubclassOf<UFGItemDescriptor> Item, bool bInPlatform);

	UPROPERTY(Transient) TObjectPtr<USizeBox> Root;
	UPROPERTY(Transient) TArray<FPFPortCard> Cards;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TargetText;
	UPROPERTY(Transient) TObjectPtr<UEditableTextBox> Search;
	UPROPERTY(Transient) TObjectPtr<UWrapBox> ItemGrid;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;
	TWeakObjectPtr<AFGBuildableTrainPlatformCargo> Platform;
	int32 Selected = 0;
	float Timer = 0.f;
	FString LastSearch;
	TArray<TSubclassOf<UFGItemDescriptor>> LastInside;
};
