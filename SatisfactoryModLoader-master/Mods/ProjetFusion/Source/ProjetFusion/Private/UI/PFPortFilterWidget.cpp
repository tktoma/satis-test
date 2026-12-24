#include "UI/PFPortFilterWidget.h"
#include "Core/PFText.h"
#include "UI/PFRemoteCallObject.h"
#include "Trains/PFPortFilterSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Engine/Texture2D.h"
#include "FGFactoryConnectionComponent.h"
#include "FGInventoryComponent.h"
#include "FGPlayerController.h"
#include "FGRecipe.h"
#include "FGRecipeManager.h"
#include "Resources/FGBuildDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "UI/FGInteractWidget.h"
#include "UObject/UnrealType.h"

namespace PFPortUi
{
	const TCHAR* const FontPath = TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText");
	const FLinearColor Ground = FLinearColor::FromSRGBColor(FColor(22, 23, 25, 235));
	const FLinearColor Card = FLinearColor::FromSRGBColor(FColor(46, 48, 51));
	const FLinearColor CardOn = FLinearColor::FromSRGBColor(FColor(229, 147, 68));
	const FLinearColor Tile = FLinearColor::FromSRGBColor(FColor(38, 40, 43));
	const FLinearColor TileInside = FLinearColor::FromSRGBColor(FColor(62, 66, 70));
	const FLinearColor TileOn = FLinearColor::FromSRGBColor(FColor(150, 92, 38));
	const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(236, 236, 236));
	const FLinearColor Dim = FLinearColor::FromSRGBColor(FColor(160, 166, 172));
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(229, 147, 68));

	/** Cartes comme on voit le quai de face : en haut les sorties hautes, à gauche les sorties du jeu (les plus proches du milieu). */
	constexpr int32 CardPort[4] = { 1, 3, 0, 2 };
	const TCHAR* CardPlace(int32 Index)
	{
		static const TCHAR* const French[4] = { TEXT("En haut à gauche"), TEXT("En haut à droite"), TEXT("En bas à gauche"), TEXT("En bas à droite") };
		static const TCHAR* const English[4] = { TEXT("Top left"), TEXT("Top right"), TEXT("Bottom left"), TEXT("Bottom right") };
		return PFText::IsFrench() ? French[Index] : English[Index];
	}
	const TCHAR* NoChoice() { return PF_TR(TEXT("Ordre de l'inventaire"), TEXT("Inventory order")); }

	FString NameOf(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item ? UFGItemDescriptor::GetItemName(Item).ToString() : FString(NoChoice());
	}

	/** Pour chercher « acier » en tapant « ACIER » ou « plaque » sans se soucier des accents. */
	FString Plain(const FString& Source)
	{
		FString Result = Source.ToLower();
		const TCHAR* const From = TEXT("àâäéèêëîïôöùûüç");
		const TCHAR* const To = TEXT("aaaeeeeiioouuuc");
		for (TCHAR& Letter : Result.GetCharArray())
		{
			for (int32 i = 0; From[i]; ++i) { if (Letter == From[i]) { Letter = To[i]; break; } }
		}
		return Result;
	}

	bool IsSolidItem(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item && !Item->IsChildOf(UFGBuildDescriptor::StaticClass()) && UFGItemDescriptor::GetForm(Item) == EResourceForm::RF_SOLID;
	}
}

// ---------------------------------------------------------------- Case cliquable
void UPFPortTile::Setup(UWidget* Content, const FLinearColor& Color, const FMargin& InPadding)
{
	Inner = Content;
	BaseColor = Color;
	InnerPadding = InPadding;
}

void UPFPortTile::SetBaseColor(const FLinearColor& Color)
{
	if (BaseColor.Equals(Color)) { return; }
	BaseColor = Color;
	Paint(IsHovered());
}

void UPFPortTile::Paint(bool bHover)
{
	if (Frame) { Frame->SetBrush(FSlateRoundedBoxBrush(bHover ? BaseColor + FLinearColor(0.05f, 0.05f, 0.05f, 0.f) : BaseColor, 5.f)); }
}

TSharedRef<SWidget> UPFPortTile::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetPadding(InnerPadding);
		Frame->SetVisibility(ESlateVisibility::Visible);
		if (Inner) { Frame->SetContent(Inner); }
		WidgetTree->RootWidget = Frame;
		Paint(false);
	}
	return Super::RebuildWidget();
}

FReply UPFPortTile::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const bool bRight = InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton;
	if (UPFPortFilterWidget* Panel = OwnerPanel.Get(); Panel && (bRight || InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton))
	{
		if (Port != INDEX_NONE) { Panel->ClickPort(Port, bRight); }
		else { Panel->ClickItem(Item); }
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UPFPortTile::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UPFPortTile::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	Paint(true);
}

void UPFPortTile::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	Paint(false);
}

// ---------------------------------------------------------------- Panneau
AFGBuildableTrainPlatformCargo* UPFPortFilterWidget::FindPlatform() const
{
	const UUserWidget* Current = this;
	for (int32 Depth = 0; Current && Depth < 8; ++Depth)
	{
		if (const UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Current))
		{
			if (AFGBuildableTrainPlatformCargo* Found = Cast<AFGBuildableTrainPlatformCargo>(Interact->mInteractObject)) { return Found; }
		}
		for (TFieldIterator<FObjectPropertyBase> It(Current->GetClass()); It; ++It)
		{
			if (Current != this && It->PropertyClass && It->PropertyClass->IsChildOf(AFGBuildableTrainPlatformCargo::StaticClass()))
			{
				if (AFGBuildableTrainPlatformCargo* Found = Cast<AFGBuildableTrainPlatformCargo>(It->GetObjectPropertyValue_InContainer(Current))) { return Found; }
			}
		}
		Current = Current->GetTypedOuter<UUserWidget>();
	}
	return nullptr;
}

UTextBlock* UPFPortFilterWidget::Text(const FString& Value, float Size, const TCHAR* Typeface, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Value));
	if (GameFont) { Block->SetFont(FSlateFontInfo(GameFont, Size, FName(Typeface))); }
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Block;
}

TSharedRef<SWidget> UPFPortFilterWidget::RebuildWidget()
{
	BuildLayout();
	return Super::RebuildWidget();
}

void UPFPortFilterWidget::BuildLayout()
{
	if (!WidgetTree || WidgetTree->RootWidget) { return; }
	GameFont = LoadObject<UObject>(nullptr, PFPortUi::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet);

	Root = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Root->SetWidthOverride(380.f);
	Root->SetHeightOverride(661.f);
	UBorder* Ground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Ground->SetBrush(FSlateRoundedBoxBrush(PFPortUi::Ground, 6.f));
	Ground->SetPadding(FMargin(16.f, 14.f));
	Root->SetContent(Ground);
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Ground->SetContent(Column);

	Column->AddChildToVerticalBox(Text(PF_TR(TEXT("SORTIES DU QUAI"), TEXT("PLATFORM OUTPUTS")), 13.f, TEXT("SemiBold"), PFPortUi::Orange));
	UTextBlock* Help = Text(PF_TR(TEXT("Vues de face. Choisir une sortie, puis sa ressource. Clic droit : ordre de l'inventaire."), TEXT("Front view. Pick an output, then its resource. Right-click: inventory order.")), 9.f, TEXT("Regular"), PFPortUi::Dim);
	Help->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Help)->SetPadding(FMargin(0.f, 2.f, 0.f, 8.f));

	Cards.Reset();
	Cards.SetNum(4);
	for (int32 Row = 0; Row < 2; ++Row)
	{
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 Index = Row * 2 + Side;
			FPFPortCard& Card = Cards[Index];
			UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Content->AddChildToVerticalBox(Text(PFPortUi::CardPlace(Index), 8.5f, TEXT("Regular"), PFPortUi::Dim));
			UHorizontalBox* Middle = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			IconBox->SetWidthOverride(38.f);
			IconBox->SetHeightOverride(38.f);
			Card.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Card.Icon->SetVisibility(ESlateVisibility::Hidden);
			IconBox->SetContent(Card.Icon);
			Middle->AddChildToHorizontalBox(IconBox)->SetPadding(FMargin(0.f, 2.f, 8.f, 2.f));
			Card.Name = Text(PFPortUi::NoChoice(), 10.f, TEXT("SemiBold"), PFPortUi::Light);
			Card.Name->SetAutoWrapText(true);
			UHorizontalBoxSlot* NameSlot = Middle->AddChildToHorizontalBox(Card.Name);
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			NameSlot->SetVerticalAlignment(VAlign_Center);
			Content->AddChildToVerticalBox(Middle);
			Card.State = Text(TEXT(" "), 8.5f, TEXT("Regular"), PFPortUi::Dim);
			Content->AddChildToVerticalBox(Card.State);
			Card.Tile = CreateWidget<UPFPortTile>(this, UPFPortTile::StaticClass());
			Card.Tile->OwnerPanel = this;
			Card.Tile->Port = Index;
			Card.Tile->Setup(Content, PFPortUi::Card, FMargin(8.f, 6.f));
			USizeBox* CardBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			CardBox->SetHeightOverride(86.f);
			CardBox->SetContent(Card.Tile);
			UHorizontalBoxSlot* CardSlot = Line->AddChildToHorizontalBox(CardBox);
			CardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			CardSlot->SetPadding(Side == 0 ? FMargin(0.f, 0.f, 3.f, 0.f) : FMargin(3.f, 0.f, 0.f, 0.f));
		}
		Column->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	TargetText = Text(TEXT(""), 10.f, TEXT("SemiBold"), PFPortUi::Light);
	Column->AddChildToVerticalBox(TargetText)->SetPadding(FMargin(0.f, 6.f, 0.f, 4.f));

	UPFPortTile* Reset = CreateWidget<UPFPortTile>(this, UPFPortTile::StaticClass());
	Reset->OwnerPanel = this;
	Reset->Setup(Text(PFPortUi::NoChoice(), 10.f, TEXT("Regular"), PFPortUi::Light), PFPortUi::TileInside, FMargin(10.f, 5.f));
	Column->AddChildToVerticalBox(Reset)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	Search = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	Search->SetHintText(FText::FromString(PF_TR(TEXT("Chercher une ressource"), TEXT("Search for a resource"))));
	Column->AddChildToVerticalBox(Search)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	ItemGrid = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
	ItemGrid->SetInnerSlotPadding(FVector2D(4.f, 4.f));
	EmptyText = Text(PF_TR(TEXT("Aucune ressource de ce nom."), TEXT("No resource with that name.")), 9.f, TEXT("Regular"), PFPortUi::Dim);
	EmptyText->SetVisibility(ESlateVisibility::Collapsed);
	Scroll->AddChild(EmptyText);
	Scroll->AddChild(ItemGrid);
	Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	WidgetTree->RootWidget = Root;
}

void UPFPortFilterWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Platform = FindPlatform();
	const bool bShow = APFPortFilterSubsystem::IsSupported(Platform.Get());
	SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow) { return; }
	RefreshItems(true);
	RefreshCards();
}

void UPFPortFilterWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Platform.IsValid()) { return; }
	Timer -= InDeltaTime;
	if (Timer > 0.f) { return; }
	Timer = 0.25f;
	RefreshItems(false);
	RefreshCards();
}

void UPFPortFilterWidget::RefreshCards()
{
	const APFPortFilterSubsystem* Filters = APFPortFilterSubsystem::Get(this);
	const AFGBuildableTrainPlatformCargo* Quay = Platform.Get();
	if (!Filters || !Quay) { return; }
	const UFGInventoryComponent* Inventory = Quay->GetInventory();
	UFGFactoryConnectionComponent* Ports[APFPortFilterSubsystem::NumPorts];
	APFPortFilterSubsystem::GetOutputs(Quay, Ports);
	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		FPFPortCard& Card = Cards[Index];
		if (!Card.Tile || !Card.Icon) { continue; }
		const int32 Port = PFPortUi::CardPort[Index];
		const TSubclassOf<UFGItemDescriptor> Item = Filters->GetFilter(Quay, Port);
		Card.Name->SetText(FText::FromString(PFPortUi::NameOf(Item)));
		if (UTexture2D* Icon = Item ? UFGItemDescriptor::GetBigIcon(Item) : nullptr)
		{
			Card.Icon->SetBrushFromTexture(Icon);
			Card.Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else { Card.Icon->SetVisibility(ESlateVisibility::Hidden); }
		const bool bLinked = Ports[Port] && Ports[Port]->IsConnected();
		FString State = bLinked ? PF_TR(TEXT("Tapis branché"), TEXT("Belt connected")) : PF_TR(TEXT("Rien de branché"), TEXT("Nothing connected"));
		if (Item && Inventory && Inventory->GetSizeLinear() > 0) { State += PF_PRINTF(TEXT(" · %d en stock"), TEXT(" · %d in stock"), Inventory->GetNumItems(Item)); }
		Card.State->SetText(FText::FromString(State));
		Card.Tile->SetBaseColor(Index == Selected ? PFPortUi::TileOn : PFPortUi::Card);
	}
	TargetText->SetText(FText::FromString(PF_PRINTF(TEXT("Ressource de la sortie : %s"), TEXT("Resource for output: %s"), *FString(PFPortUi::CardPlace(Selected)).ToLower())));
	const TSubclassOf<UFGItemDescriptor> Current = Filters->GetFilter(Quay, PFPortUi::CardPort[Selected]);
	for (int32 i = 0; i < ItemGrid->GetChildrenCount(); ++i)
	{
		if (UPFPortTile* Tile = Cast<UPFPortTile>(ItemGrid->GetChildAt(i)))
		{
			Tile->SetBaseColor(Tile->Item == Current ? PFPortUi::CardOn : (LastInside.Contains(Tile->Item) ? PFPortUi::TileInside : PFPortUi::Tile));
		}
	}
}

UPFPortTile* UPFPortFilterWidget::MakeItemTile(TSubclassOf<UFGItemDescriptor> Item, bool bInPlatform)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetWidthOverride(44.f);
	Box->SetHeightOverride(44.f);
	UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Texture = UFGItemDescriptor::GetSmallIcon(Item)) { Icon->SetBrushFromTexture(Texture); }
	Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
	Box->SetContent(Icon);
	UPFPortTile* Tile = CreateWidget<UPFPortTile>(this, UPFPortTile::StaticClass());
	Tile->OwnerPanel = this;
	Tile->Item = Item;
	Tile->Setup(Box, bInPlatform ? PFPortUi::TileInside : PFPortUi::Tile, FMargin(4.f));
	Tile->SetToolTipText(FText::FromString(bInPlatform ? PFPortUi::NameOf(Item) + PF_TR(TEXT(" (dans le quai)"), TEXT(" (in the platform)")) : PFPortUi::NameOf(Item)));
	return Tile;
}

void UPFPortFilterWidget::RefreshItems(bool bForce)
{
	const AFGBuildableTrainPlatformCargo* Quay = Platform.Get();
	if (!Quay || !ItemGrid || !Search) { return; }

	// Dans le quai, dans l'ordre de l'inventaire.
	TArray<TSubclassOf<UFGItemDescriptor>> Inside;
	if (const UFGInventoryComponent* Inventory = Quay->GetInventory())
	{
		for (int32 Index = 0; Index < Inventory->GetSizeLinear(); ++Index)
		{
			FInventoryStack Stack;
			if (Inventory->GetStackFromIndex(Index, Stack) && Stack.NumItems > 0 && Stack.Item.GetItemClass()) { Inside.AddUnique(Stack.Item.GetItemClass()); }
		}
	}
	const FString Wanted = PFPortUi::Plain(Search->GetText().ToString().TrimStartAndEnd());
	if (!bForce && Wanted == LastSearch && Inside == LastInside) { return; }
	LastSearch = Wanted;
	LastInside = Inside;

	// Puis tout ce que l'usine sait produire ou utiliser, par ordre alphabétique.
	TArray<TSubclassOf<UFGItemDescriptor>> Others;
	if (const AFGRecipeManager* Recipes = AFGRecipeManager::Get(GetWorld()))
	{
		for (const TSubclassOf<UFGRecipe>& RecipeClass : Recipes->GetAllAvailableRecipes())
		{
			const UFGRecipe* Recipe = RecipeClass ? RecipeClass->GetDefaultObject<UFGRecipe>() : nullptr;
			if (!Recipe) { continue; }
			for (const FItemAmount& Amount : Recipe->GetProducts()) { if (PFPortUi::IsSolidItem(Amount.ItemClass)) { Others.AddUnique(Amount.ItemClass); } }
			for (const FItemAmount& Amount : Recipe->GetIngredients()) { if (PFPortUi::IsSolidItem(Amount.ItemClass)) { Others.AddUnique(Amount.ItemClass); } }
		}
	}
	Others.RemoveAll([&Inside](const TSubclassOf<UFGItemDescriptor>& Item) { return Inside.Contains(Item); });
	TMap<UClass*, FString> Names;
	for (const TSubclassOf<UFGItemDescriptor>& Item : Others) { Names.Add(Item.Get(), PFPortUi::Plain(PFPortUi::NameOf(Item))); }
	Others.Sort([&Names](const TSubclassOf<UFGItemDescriptor>& L, const TSubclassOf<UFGItemDescriptor>& R) { return Names[L.Get()] < Names[R.Get()]; });

	ItemGrid->ClearChildren();
	auto Add = [this, &Wanted](TSubclassOf<UFGItemDescriptor> Item, bool bInPlatform)
	{
		if (!Wanted.IsEmpty() && !PFPortUi::Plain(PFPortUi::NameOf(Item)).Contains(Wanted)) { return; }
		ItemGrid->AddChildToWrapBox(MakeItemTile(Item, bInPlatform));
	};
	for (const TSubclassOf<UFGItemDescriptor>& Item : Inside) { Add(Item, true); }
	for (const TSubclassOf<UFGItemDescriptor>& Item : Others) { Add(Item, false); }
	EmptyText->SetVisibility(ItemGrid->GetChildrenCount() == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UPFPortFilterWidget::ClickPort(int32 Port, bool bReset)
{
	Selected = FMath::Clamp(Port, 0, Cards.Num() - 1);
	if (bReset) { Apply(PFPortUi::CardPort[Selected], nullptr); }
	Timer = 0.05f;
	RefreshCards();
}

void UPFPortFilterWidget::ClickItem(TSubclassOf<UFGItemDescriptor> Item)
{
	Apply(PFPortUi::CardPort[Selected], Item);
	Timer = 0.05f;
	RefreshCards();
}

void UPFPortFilterWidget::Apply(int32 Port, TSubclassOf<UFGItemDescriptor> Item)
{
	AFGBuildableTrainPlatformCargo* Quay = Platform.Get();
	if (!Quay) { return; }
	if (Quay->HasAuthority())
	{
		if (APFPortFilterSubsystem* Filters = APFPortFilterSubsystem::Get(this)) { Filters->SetFilter(Quay, Port, Item); }
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_SetPortFilter(Quay, Port, Item); }
	}
}
