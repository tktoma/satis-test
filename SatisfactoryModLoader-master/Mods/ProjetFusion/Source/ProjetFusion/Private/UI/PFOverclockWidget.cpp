#include "UI/PFOverclockWidget.h"
#include "UI/PFLaserPanelWidget.h"
#include "UI/PFRemoteCallObject.h"
#include "Core/PFBalance.h"
#include "Thermal/PFHeatSubsystem.h"
#include "Thermal/PFShardUtils.h"
#include "Content/PFRecipes.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableGenerator.h"
#include "Resources/FGPowerShardDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "FGInventoryComponent.h"
#include "FGSchematicManager.h"
#include "FGPlayerController.h"
#include "FGCharacterPlayer.h"
#include "FGRecipe.h"
#include "UI/FGInteractWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Border.h"
#include "Components/EditableText.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Blueprint/DragDropOperation.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Matériau de la barre du jeu, si on ne peut pas le lire sur la barre du jeu. */
	const TCHAR* const BarMaterialPath = TEXT("/Game/FactoryGame/Interface/UI/Material/MM_UI_OverclockingSlider.MM_UI_OverclockingSlider");

	/** Couleurs du panneau du jeu : orange (#E59344) et gris (#575757). */
	const FLinearColor GameOrange(0.783538f, 0.291771f, 0.057806f, 1.f);
	const FLinearColor GameGrey(0.095307f, 0.095307f, 0.095307f, 1.f);
	/** Rouge foncé pour la ligne de production réelle. */
	const FLinearColor HeatRed(0.45f, 0.03f, 0.01f, 1.f);
	/** Fin du dégradé de la jauge de chaleur : rouge vif. */
	const FLinearColor BrightRed(1.f, 0.01f, 0.005f, 1.f);
	/** Partie vide de la jauge : le gris des barres du jeu, un peu transparent. */
	const FLinearColor GaugeEmpty(0.095307f, 0.095307f, 0.095307f, 0.35f);
	constexpr int32 NumHeatSegments = 28;

	/** Couleur de la jauge à une position (0 = chaleur normale, 1 = arrêt de sécurité). */
	FLinearColor HeatColorOf(float Alpha)
	{
		return FLinearColor::LerpUsingHSV(GameOrange, BrightRed, FMath::Clamp(Alpha, 0.f, 1.f));
	}

	/**
	 * Classe de l'objet glissé, cherchée par réflexion dans l'opération du jeu ou sa charge utile
	 * (structure d'inventaire ou classe d'objet) : la classe d'opération du jeu n'est pas exposée en C++.
	 */
	TSubclassOf<UFGItemDescriptor> FindDraggedItemClass(const UObject* Object)
	{
		if (!Object) { return nullptr; }
		for (TFieldIterator<FProperty> It(Object->GetClass()); It; ++It)
		{
			const void* Value = It->ContainerPtrToValuePtr<void>(Object);
			if (const FStructProperty* Struct = CastField<FStructProperty>(*It))
			{
				if (Struct->Struct == FInventoryStack::StaticStruct())
				{
					const FInventoryStack* Stack = static_cast<const FInventoryStack*>(Value);
					if (Stack->Item.GetItemClass()) { return Stack->Item.GetItemClass(); }
				}
				else if (Struct->Struct == FInventoryItem::StaticStruct())
				{
					const FInventoryItem* Item = static_cast<const FInventoryItem*>(Value);
					if (Item->GetItemClass()) { return Item->GetItemClass(); }
				}
			}
			else if (const FClassProperty* ClassProp = CastField<FClassProperty>(*It))
			{
				if (ClassProp->MetaClass && ClassProp->MetaClass->IsChildOf(UFGItemDescriptor::StaticClass()))
				{
					if (UClass* Found = Cast<UClass>(ClassProp->GetObjectPropertyValue(Value))) { return Found; }
				}
			}
		}
		return nullptr;
	}

	/** Bonus d'un shard d'overclock (0,5 = +50 %), lu sur le shard du jeu. */
	float ShardBoost()
	{
		UClass* ShardClass = PFShardUtils::ShardClass();
		const float Boost = ShardClass ? UFGPowerShardDescriptor::GetBoostValue(ShardClass) : 0.f;
		return Boost > KINDA_SMALL_NUMBER ? Boost : 0.5f;
	}

	/** Cherche la machine dans un widget du jeu : objet d'interaction, ou variable de type machine. */
	AFGBuildableFactory* ReadFactory(const UUserWidget* Widget)
	{
		if (const UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Widget))
		{
			if (AFGBuildableFactory* Found = Cast<AFGBuildableFactory>(Interact->mInteractObject)) { return Found; }
		}
		for (TFieldIterator<FObjectPropertyBase> It(Widget->GetClass()); It; ++It)
		{
			if (It->PropertyClass && It->PropertyClass->IsChildOf(AFGBuildableFactory::StaticClass()))
			{
				if (AFGBuildableFactory* Found = Cast<AFGBuildableFactory>(It->GetObjectPropertyValue_InContainer(Widget))) { return Found; }
			}
		}
		return nullptr;
	}

	/**
	 * Recopie le style d'un widget du jeu sur le nôtre (même classe) : polices, couleurs, textures,
	 * marges, styles de curseur et de champ de saisie... par réflexion, avant que le widget soit affiché.
	 * Ne recopie ni les liens vers le Blueprint du jeu (délégués, bindings), ni l'emplacement, ni la visibilité.
	 */
	void CopyWidgetStyle(const UWidget* From, UWidget* To, bool bCopyText)
	{
		if (!From || !To || From->GetClass() != To->GetClass()) { return; }
		static const FName Skipped[] = { FName(TEXT("Slot")), FName(TEXT("bIsVariable")), FName(TEXT("Visibility")), FName(TEXT("Navigation")) };
		for (TFieldIterator<FProperty> It(To->GetClass()); It; ++It)
		{
			FProperty* Prop = *It;
			if (Prop->IsA<FMulticastDelegateProperty>() || Prop->IsA<FDelegateProperty>()) { continue; }
			if (Prop->IsA<FObjectPropertyBase>() || Prop->IsA<FInterfaceProperty>()) { continue; }
			if (Prop->HasAnyPropertyFlags(CPF_Transient | CPF_InstancedReference | CPF_ContainsInstancedReference | CPF_EditorOnly)) { continue; }
			if (!bCopyText && Prop->GetFName() == FName(TEXT("Text"))) { continue; }
			bool bSkip = false;
			for (const FName& Name : Skipped) { bSkip |= Prop->GetFName() == Name; }
			if (bSkip) { continue; }
			Prop->CopyCompleteValue_InContainer(To, From);
		}
	}

	/** Pinceau d'une image (lu par réflexion : l'accès direct est obsolète selon la version du moteur). */
	const FSlateBrush* ImageBrush(const UImage* Image)
	{
		if (!Image) { return nullptr; }
		const FStructProperty* Prop = FindFProperty<FStructProperty>(UImage::StaticClass(), TEXT("Brush"));
		return Prop ? Prop->ContainerPtrToValuePtr<FSlateBrush>(Image) : nullptr;
	}



	/** Widgets du jeu que l'on remplace (cachés quand notre panneau est actif). */
	const TCHAR* const ReplacedGameWidgets[] = {
		TEXT("mProgressBar"), TEXT("MainSlider"), TEXT("VerticalBox_1"),
		TEXT("mBarText_0"), TEXT("mBarText_1"), TEXT("mBarText_2"), TEXT("mBarText_3"), TEXT("mBarText_4"),
	};
	constexpr int32 NumBarLabels = 5;
}

// ------------------------------------------------------------------ Construction
void UPFOverclockWidget::FindGameWidgets()
{
	if (GameOverclock.IsValid()) { return; }
	UUserWidget* Found = PFWidgetTools::FindGameOverclock(this);
	if (!Found || !Found->WidgetTree) { return; }
	GameOverclock = Found;

	HiddenGameWidgets.Reset();
	ActiveVisibility.Reset();
	for (const TCHAR* Name : ReplacedGameWidgets)
	{
		HiddenGameWidgets.Add(TWeakObjectPtr<UWidget>(Found->WidgetTree->FindWidget(FName(Name))));
		ActiveVisibility.Add(ESlateVisibility::Hidden);
	}
	// Emplacements de shards du jeu : toujours affichés, mais plus cliquables (nos zones de clic sont dessous).
	GameShardSlots.Reset();
	GameShardLabels.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UWidget* SlotOverlay = Found->WidgetTree->FindWidget(FName(*FString::Printf(TEXT("Overlay_%d"), Index + 1)));
		HiddenGameWidgets.Add(TWeakObjectPtr<UWidget>(SlotOverlay));
		ActiveVisibility.Add(ESlateVisibility::HitTestInvisible);
		GameShardSlots.Add(TWeakObjectPtr<UWidget>(SlotOverlay));

		UTextBlock* Label = nullptr;
		if (const UUserWidget* CostSlot = Cast<UUserWidget>(Found->WidgetTree->FindWidget(FName(*FString::Printf(TEXT("CostSlot_%d"), Index)))))
		{
			if (CostSlot->WidgetTree) { Label = Cast<UTextBlock>(CostSlot->WidgetTree->FindWidget(FName(TEXT("mStackSizeLbl")))); }
		}
		GameShardLabels.Add(TWeakObjectPtr<UTextBlock>(Label));
	}
	GameBar = Cast<UImage>(Found->WidgetTree->FindWidget(FName(TEXT("mProgressBar"))));
	GameTargetRateLabel = Cast<UTextBlock>(Found->WidgetTree->FindWidget(FName(TEXT("mTargetProductionRateText"))));
	GameRateUnitLabel = Cast<UTextBlock>(Found->WidgetTree->FindWidget(FName(TEXT("mPartsPerMinuteText"))));
}

void UPFOverclockWidget::BuildLayout()
{
	if (!WidgetTree || RootCanvas) { return; }
	FindGameWidgets();
	UWidgetTree* GameTree = GameOverclock.IsValid() ? GameOverclock->WidgetTree.Get() : nullptr;
	auto Game = [GameTree](const TCHAR* Name) -> UWidget* { return GameTree ? GameTree->FindWidget(FName(Name)) : nullptr; };

	// Même mise en page que le CanvasPanel_0 du jeu (le hook nous place avec la même marge 16/10/16/33).
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PF_Root"));
	RootCanvas->SetVisibility(ESlateVisibility::Collapsed);
	WidgetTree->RootWidget = RootCanvas;

	// --- Barre (matériau MM_UI_OverclockingSlider, notre propre instance dynamique)
	BarImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PF_Bar"));
	CopyWidgetStyle(Game(TEXT("mProgressBar")), BarImage, false);
	BarImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* BarSlot = RootCanvas->AddChildToCanvas(BarImage))
	{
		BarSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		BarSlot->SetOffsets(FMargin(0.f, 4.f, 0.f, 118.f));
	}
	{
		const FSlateBrush* Brush = ImageBrush(BarImage);
		UMaterialInterface* Base = Brush ? Cast<UMaterialInterface>(Brush->GetResourceObject()) : nullptr;
		if (UMaterialInstanceDynamic* GameDynamic = Cast<UMaterialInstanceDynamic>(Base)) { Base = GameDynamic->Parent; }
		if (!Base) { Base = LoadObject<UMaterialInterface>(nullptr, BarMaterialPath); }
		if (Base)
		{
			BarMaterial = UMaterialInstanceDynamic::Create(Base, this);
			BarImage->SetBrushFromMaterial(BarMaterial);
		}
	}

	// --- Colonne de gauche : « Clock Speed », [ 300 % ], « Target production rate: », [ 45 ] parts per minute
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PF_Column"));
	Column->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* ColumnSlot = RootCanvas->AddChildToCanvas(Column))
	{
		ColumnSlot->SetPosition(FVector2D(0.f, 5.f));
		ColumnSlot->SetSize(FVector2D(195.f, 95.f));
	}

	ClockSpeedLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PF_ClockSpeedLabel"));
	CopyWidgetStyle(Game(TEXT("TextBlock_44")), ClockSpeedLabel, true);
	ClockSpeedLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	UHorizontalBox* TitleRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PF_TitleRow"));
	TitleRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UHorizontalBoxSlot* CellSlot = TitleRow->AddChildToHorizontalBox(ClockSpeedLabel))
	{
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		CellSlot->SetVerticalAlignment(VAlign_Center);
	}
	if (UHorizontalBoxSlot* CellSlot = TitleRow->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("PF_TitleSpacer"))))
	{
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	// Jauge de chaleur : chaleur normale de la machine (à 100 %) → arrêt de sécurité, dégradé orange du jeu → rouge vif.
	{
		USizeBox* GaugeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PF_HeatGauge"));
		GaugeBox->SetWidthOverride(52.f);
		GaugeBox->SetHeightOverride(8.f);
		GaugeBox->SetVisibility(ESlateVisibility::Visible); // pour l'info-bulle
		UHorizontalBox* Segments = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PF_HeatSegments"));
		Segments->SetVisibility(ESlateVisibility::HitTestInvisible);
		GaugeBox->SetContent(Segments);
		HeatSegments.Reset();
		for (int32 Index = 0; Index < NumHeatSegments; ++Index)
		{
			UImage* Segment = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*FString::Printf(TEXT("PF_HeatSeg_%d"), Index)));
			Segment->SetColorAndOpacity(GaugeEmpty);
			if (UHorizontalBoxSlot* SegSlot = Segments->AddChildToHorizontalBox(Segment))
			{
				SegSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
			HeatSegments.Add(Segment);
		}
		HeatGauge = GaugeBox;
		if (UHorizontalBoxSlot* CellSlot = TitleRow->AddChildToHorizontalBox(GaugeBox))
		{
			CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			CellSlot->SetVerticalAlignment(VAlign_Center);
			CellSlot->SetPadding(FMargin(4.f, 0.f, 4.f, 0.f));
		}
		HeatTempText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PF_HeatTemp"));
		CopyWidgetStyle(Game(TEXT("TextBlock_44")), HeatTempText, false);
		HeatTempText->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UHorizontalBoxSlot* CellSlot = TitleRow->AddChildToHorizontalBox(HeatTempText))
		{
			CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			CellSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	if (UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(TitleRow))
	{
		LineSlot->SetPadding(FMargin(0.f, 0.f, 2.f, 1.f));
	}

	UBorder* PercentBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PF_PercentBox"));
	CopyWidgetStyle(Game(TEXT("Border_132")), PercentBox, false);
	PercentBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SpeedInput = WidgetTree->ConstructWidget<UEditableText>(UEditableText::StaticClass(), TEXT("PF_PercentInput"));
	CopyWidgetStyle(Game(TEXT("mPercentText")), SpeedInput, false);
	SpeedInput->SetVisibility(ESlateVisibility::Visible);
	PercentBox->SetContent(SpeedInput);
	if (UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(PercentBox))
	{
		LineSlot->SetPadding(FMargin(1.f, 0.f, 2.f, 0.f));
	}

	TargetRateLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PF_TargetRateLabel"));
	CopyWidgetStyle(Game(TEXT("mTargetProductionRateText")), TargetRateLabel, true);
	TargetRateLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(TargetRateLabel))
	{
		LineSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 1.f));
		LineSlot->SetHorizontalAlignment(HAlign_Left);
		LineSlot->SetVerticalAlignment(VAlign_Top);
	}

	UHorizontalBox* RateRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PF_RateRow"));
	RateRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UBorder* RateBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PF_RateBox"));
	CopyWidgetStyle(Game(TEXT("Border_223")), RateBox, false);
	RateBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	RateInput = WidgetTree->ConstructWidget<UEditableText>(UEditableText::StaticClass(), TEXT("PF_RateInput"));
	CopyWidgetStyle(Game(TEXT("mPartsPerMinutesInput")), RateInput, false);
	RateInput->SetVisibility(ESlateVisibility::Visible);
	RateBox->SetContent(RateInput);
	if (UHorizontalBoxSlot* CellSlot = RateRow->AddChildToHorizontalBox(RateBox))
	{
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
	}
	RateUnitLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PF_RateUnitLabel"));
	CopyWidgetStyle(Game(TEXT("mPartsPerMinuteText")), RateUnitLabel, true);
	RateUnitLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UHorizontalBoxSlot* CellSlot = RateRow->AddChildToHorizontalBox(RateUnitLabel))
	{
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		CellSlot->SetVerticalAlignment(VAlign_Top);
	}
	// Production réelle avec le rendement de chaleur, au bout de la ligne (même style que « Target production rate: »).
	if (UHorizontalBoxSlot* CellSlot = RateRow->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("PF_RateSpacer"))))
	{
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	HeatText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PF_HeatText"));
	CopyWidgetStyle(Game(TEXT("mTargetProductionRateText")), HeatText, false);
	HeatText->SetColorAndOpacity(FSlateColor(HeatRed));
	HeatText->SetVisibility(ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* CellSlot = RateRow->AddChildToHorizontalBox(HeatText))
	{
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		CellSlot->SetVerticalAlignment(VAlign_Center);
		CellSlot->SetPadding(FMargin(4.f, 0.f, 2.f, 0.f));
	}
	if (UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(RateRow))
	{
		LineSlot->SetPadding(FMargin(1.f, 0.f, 0.f, 0.f));
	}

	// --- Curseur (même poignée, même style que celui du jeu)
	SpeedSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("PF_Slider"));
	CopyWidgetStyle(Game(TEXT("MainSlider")), SpeedSlider, false);
	SpeedSlider->SetVisibility(ESlateVisibility::Visible);
	SpeedSlider->SetMinValue(0.f);
	SpeedSlider->SetMaxValue(1.f);
	if (UCanvasPanelSlot* SliderSlot = RootCanvas->AddChildToCanvas(SpeedSlider))
	{
		SliderSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		SliderSlot->SetOffsets(FMargin(0.f, 101.f, 0.f, 20.f));
	}

	// --- Graduations sous la barre : 0 % à gauche, puis une par emplacement, la dernière au bord droit.
	BarLabels.Reset();
	for (int32 Index = 0; Index < NumBarLabels; ++Index)
	{
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*FString::Printf(TEXT("PF_BarText_%d"), Index)));
		CopyWidgetStyle(Game(*FString::Printf(TEXT("mBarText_%d"), Index)), Label, false);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* LabelSlot = RootCanvas->AddChildToCanvas(Label))
		{
			LabelSlot->SetAutoSize(true);
			if (Index == NumBarLabels - 1)
			{
				LabelSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
				LabelSlot->SetAlignment(FVector2D(1.f, 0.f));
				LabelSlot->SetPosition(FVector2D(0.f, 125.f));
			}
			else if (Index == 0)
			{
				LabelSlot->SetPosition(FVector2D(0.f, 125.f));
			}
			else
			{
				LabelSlot->SetAlignment(FVector2D(1.f, 0.f));
				LabelSlot->SetPosition(FVector2D(100.f + 100.f * Index, 125.f));
			}
		}
		BarLabels.Add(Label);
	}

	// --- Zones de clic sur les 3 emplacements de shards du jeu (position et taille recalées à chaque image)
	ShardCatchers.Reset();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UPFShardSlotCatcher* Catcher = WidgetTree->ConstructWidget<UPFShardSlotCatcher>(UPFShardSlotCatcher::StaticClass(), FName(*FString::Printf(TEXT("PF_ShardSlot_%d"), Index)));
		Catcher->OwnerPanel = this;
		Catcher->SetToolTipText(NSLOCTEXT("ProjetFusion", "ShardSlotTip", "Clic gauche : poser un Power Shard\nClic droit : en retirer un\n(2 shards par emplacement)"));
		if (UCanvasPanelSlot* CatcherSlot = RootCanvas->AddChildToCanvas(Catcher))
		{
			CatcherSlot->SetPosition(FVector2D(216.f + 100.f * Index, 15.f));
			CatcherSlot->SetSize(FVector2D(84.f, 84.f));
		}
		ShardCatchers.Add(Catcher);
	}
	if (HeatGauge)
	{
		HeatGauge->SetToolTipText(NSLOCTEXT("ProjetFusion", "HeatGaugeTip", "Chaleur de la machine : de sa chaleur normale (à 100 %) à l'arrêt de sécurité (150 °C).\nLe rendement baisse au-delà de 100 °C."));
	}

	// --- Événements
	SpeedInput->OnTextCommitted.AddUniqueDynamic(this, &UPFOverclockWidget::HandlePercentCommitted);
	RateInput->OnTextCommitted.AddUniqueDynamic(this, &UPFOverclockWidget::HandleRateCommitted);
	SpeedSlider->OnValueChanged.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderChanged);
	SpeedSlider->OnMouseCaptureBegin.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureBegin);
	SpeedSlider->OnMouseCaptureEnd.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureEnd);
	SpeedSlider->OnControllerCaptureBegin.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureBegin);
	SpeedSlider->OnControllerCaptureEnd.AddUniqueDynamic(this, &UPFOverclockWidget::HandleSliderCaptureEnd);
}

TSharedRef<SWidget> UPFOverclockWidget::RebuildWidget()
{
	// Pas de Blueprint : l'arbre de widgets est construit ici, juste avant la création de l'affichage.
	BuildLayout();
	return Super::RebuildWidget();
}

void UPFOverclockWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// La racine reste « visible » pour continuer à se mettre à jour, sans bloquer la souris
	// (les emplacements de shards du jeu restent cliquables).
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	FindGameWidgets();
	Factory = FindFactory();
	UpdateVisibility();
	RefreshDisplay();
}

void UPFOverclockWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Le panneau du jeu peut être réutilisé pour une autre machine : on revérifie régulièrement.
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = 0.2f;
		Factory = FindFactory();
		ReadBarParameters();
	}
	UpdateVisibility();
	if (RootCanvas && RootCanvas->GetVisibility() != ESlateVisibility::Collapsed) { RefreshDisplay(); }
}

// ------------------------------------------------------------------ Affichage
void UPFOverclockWidget::ApplyGameVisibility(bool bHideGame)
{
	if (bHideGame)
	{
		if (!bGameHidden)
		{
			SavedVisibility.Reset();
			for (const TWeakObjectPtr<UWidget>& Widget : HiddenGameWidgets)
			{
				SavedVisibility.Add(Widget.IsValid() ? Widget->GetVisibility() : ESlateVisibility::Visible);
			}
			bGameHidden = true;
		}
		// Réappliqué à chaque image : le Blueprint du jeu peut réafficher ses graduations.
		for (int32 Index = 0; Index < HiddenGameWidgets.Num(); ++Index)
		{
			UWidget* Widget = HiddenGameWidgets[Index].Get();
			const ESlateVisibility Wanted = ActiveVisibility.IsValidIndex(Index) ? ActiveVisibility[Index] : ESlateVisibility::Hidden;
			if (Widget && Widget->GetVisibility() != Wanted) { Widget->SetVisibility(Wanted); }
		}
	}
	else if (bGameHidden)
	{
		for (int32 Index = 0; Index < HiddenGameWidgets.Num(); ++Index)
		{
			if (HiddenGameWidgets[Index].IsValid() && SavedVisibility.IsValidIndex(Index)) { HiddenGameWidgets[Index]->SetVisibility(SavedVisibility[Index]); }
		}
		bGameHidden = false;
	}
}

void UPFOverclockWidget::UpdateVisibility()
{
	if (!RootCanvas) { return; }
	const bool bActive = IsPanelActive();
	const ESlateVisibility Wanted = bActive ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	if (RootCanvas->GetVisibility() != Wanted) { RootCanvas->SetVisibility(Wanted); }
	ApplyGameVisibility(bActive);
}

void UPFOverclockWidget::ReadBarParameters()
{
	// Géométrie de la barre = nombre d'emplacements de shards (3) : le matériau dessine toujours
	// 0-100 % sur 2 parts puis une part par emplacement. Le « NumShards » que le jeu met dans son matériau
	// suit le nombre de shards posés (4 shards → 4, 6 → 6) : il ne sert pas à la géométrie (constaté en jeu
	// le 2026-12-14 : avec 6 shards, la barre et les graduations étaient calées sur 7 parts au lieu de 5).
	TArray<int32> Slots;
	PFShardUtils::OverclockSlots(Factory.Get(), Slots);
	if (Slots.Num() > 0) { BarNumSlots = Slots.Num() + 1.f; } // GetBarSegments() = BarNumSlots − 1

	const FSlateBrush* Brush = ImageBrush(GameBar.Get());
	UMaterialInstanceDynamic* GameMaterial = Brush ? Cast<UMaterialInstanceDynamic>(Brush->GetResourceObject()) : nullptr;
	if (!GameMaterial) { return; }
	const float Big = GameMaterial->K2_GetScalarParameterValue(TEXT("BigBarRatio"));
	const float Small = GameMaterial->K2_GetScalarParameterValue(TEXT("SmallBarRatio"));
	if (Big > KINDA_SMALL_NUMBER) { BarBigRatio = Big; }
	if (Small > KINDA_SMALL_NUMBER) { BarSmallRatio = Small; }
	BarSpacing = GameMaterial->K2_GetScalarParameterValue(TEXT("Spacing"));
	// Recopié tel quel sur notre barre (rendu identique au jeu).
	if (BarMaterial) { BarMaterial->SetScalarParameterValue(TEXT("NumShards"), GameMaterial->K2_GetScalarParameterValue(TEXT("NumShards"))); }
}

void UPFOverclockWidget::RefreshDisplay()
{
	const float Shown = bDragging ? DragPercent : GetPercent();
	const float Fraction = PercentToFraction(Shown);

	if (SpeedInput && !SpeedInput->HasKeyboardFocus()) { SpeedInput->SetText(FormatPercent(Shown)); }
	if (SpeedSlider && !bDragging && !FMath::IsNearlyEqual(SpeedSlider->GetValue(), Fraction, 0.0005f))
	{
		TGuardValue<bool> Guard(bSettingSlider, true);
		SpeedSlider->SetValue(Fraction);
	}
	if (BarMaterial)
	{
		BarMaterial->SetScalarParameterValue(TEXT("BigBarRatio"), BarBigRatio);
		BarMaterial->SetScalarParameterValue(TEXT("SmallBarRatio"), BarSmallRatio);
		BarMaterial->SetScalarParameterValue(TEXT("Spacing"), BarSpacing);
		BarMaterial->SetScalarParameterValue(TEXT("Value"), Fraction);
	}

	// Textes qui changent selon la machine (« parts per minute » / « m³ per minute ») : repris du jeu.
	if (TargetRateLabel && GameTargetRateLabel.IsValid()) { TargetRateLabel->SetText(GameTargetRateLabel->GetText()); }
	if (RateUnitLabel && GameRateUnitLabel.IsValid()) { RateUnitLabel->SetText(GameRateUnitLabel->GetText()); }

	const float Rate = GetTargetRatePerMinute(Shown);
	FNumberFormattingOptions RateOptions;
	RateOptions.MinimumFractionalDigits = 0;
	RateOptions.MaximumFractionalDigits = 1;
	if (RateInput && !RateInput->HasKeyboardFocus())
	{
		RateInput->SetText(Rate < 0.f ? FText::FromString(TEXT("-")) : FText::AsNumber(Rate, &RateOptions));
	}

	// Production réelle : la chaleur ralentit la machine.
	if (HeatText)
	{
		const AFGBuildableFactory* Machine = Factory.Get();
		const float Efficiency = IsValid(Machine) ? APFHeatSubsystem::GetSpeedMultiplier(Machine) : 1.f;
		if (Efficiency < 0.995f)
		{
			FNumberFormattingOptions PercentOptions;
			PercentOptions.MaximumFractionalDigits = 0;
			const FText EfficiencyText = FText::AsPercent(Efficiency, &PercentOptions);
			HeatText->SetText(Rate < 0.f
				? FText::Format(NSLOCTEXT("ProjetFusion", "HeatOnlyFmt", "Rendement {0}"), EfficiencyText)
				: FText::Format(NSLOCTEXT("ProjetFusion", "HeatRateFmt", "Réel {0} ({1})"), FText::AsNumber(Rate * Efficiency, &RateOptions), EfficiencyText));
			if (HeatText->GetVisibility() != ESlateVisibility::HitTestInvisible) { HeatText->SetVisibility(ESlateVisibility::HitTestInvisible); }
		}
		else if (HeatText->GetVisibility() != ESlateVisibility::Collapsed)
		{
			HeatText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	RefreshHeatGauge();
	RefreshShardSlots();

	// Graduations : 0 %, 100 %, puis +1 emplacement chacune ; orange si atteignable avec les shards posés.
	const int32 Slots = FMath::Clamp(FMath::RoundToInt(GetBarSegments()), 1, NumBarLabels - 2);
	const float Base = GetBasePercent();
	const float PerSlot = GetPercentPerSlot();
	const float Max = GetMaxPercent();
	const float Total = BarBigRatio + GetBarSegments() * BarSmallRatio;
	const float Width = (RootCanvas && RootCanvas->GetCachedGeometry().GetLocalSize().X > 1.f) ? RootCanvas->GetCachedGeometry().GetLocalSize().X : 500.f;
	FNumberFormattingOptions LabelOptions;
	LabelOptions.MaximumFractionalDigits = 0;
	for (int32 Index = 0; Index < BarLabels.Num(); ++Index)
	{
		UTextBlock* Label = BarLabels[Index];
		if (!Label) { continue; }
		float Value = 0.f;
		bool bShown = true;
		if (Index == NumBarLabels - 1)
		{
			Value = Base + Slots * PerSlot;
		}
		else if (Index > 0)
		{
			bShown = Index <= Slots;
			Value = Base + (Index - 1) * PerSlot;
			if (UCanvasPanelSlot* LabelSlot = Cast<UCanvasPanelSlot>(Label->Slot))
			{
				const float X = FMath::RoundToFloat(Width * (BarBigRatio + (Index - 1) * BarSmallRatio) / FMath::Max(Total, 0.01f));
				if (!FMath::IsNearlyEqual(LabelSlot->GetPosition().X, X)) { LabelSlot->SetPosition(FVector2D(X, 125.f)); }
			}
		}
		const ESlateVisibility WantedVisibility = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (Label->GetVisibility() != WantedVisibility) { Label->SetVisibility(WantedVisibility); }
		Label->SetText(FText::AsPercent(Value / 100.f, &LabelOptions));
		Label->SetColorAndOpacity(FSlateColor((Index == 0 || Value <= Max + 0.5f) ? GameOrange : GameGrey));
	}
}

void UPFOverclockWidget::RefreshHeatGauge()
{
	const AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine)) { return; }
	float Temperature = 0.f;
	const float Alpha = PFWidgetTools::HeatAlpha(Machine, this, Temperature);
	const int32 Lit = FMath::RoundToInt(Alpha * NumHeatSegments);
	for (int32 Index = 0; Index < HeatSegments.Num(); ++Index)
	{
		if (UImage* Segment = HeatSegments[Index])
		{
			Segment->SetColorAndOpacity(Index < Lit ? PFWidgetTools::HeatColor((Index + 0.5f) / NumHeatSegments) : GaugeEmpty);
		}
	}
	if (HeatTempText)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		HeatTempText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "HeatTempFmt", "{0} °C"), FText::AsNumber(Temperature, &Options)));
		HeatTempText->SetColorAndOpacity(FSlateColor(Alpha <= 0.f ? GameGrey : PFWidgetTools::HeatColor(Alpha)));
	}
}

void UPFOverclockWidget::GetSlotShards(int32 Index, int32& OutCount, int32& OutSize) const
{
	OutCount = 0;
	OutSize = 0;
	const AFGBuildableFactory* Machine = Factory.Get();
	const UFGInventoryComponent* Inventory = IsValid(Machine) ? Machine->GetPotentialInventory() : nullptr;
	TArray<int32> Slots;
	PFShardUtils::OverclockSlots(Machine, Slots);
	if (!Inventory || !Slots.IsValidIndex(Index) || !Inventory->IsValidIndex(Slots[Index])) { return; }
	FInventoryStack Stack;
	if (Inventory->GetStackFromIndex(Slots[Index], Stack) && Stack.HasItems()) { OutCount = Stack.NumItems; }
	OutSize = FMath::Max(Inventory->GetSlotSize(Slots[Index], PFShardUtils::ShardClass()), 1);
}

void UPFOverclockWidget::RefreshShardSlots()
{
	for (int32 Index = 0; Index < GameShardSlots.Num(); ++Index)
	{
		int32 Count = 0;
		int32 Size = 0;
		GetSlotShards(Index, Count, Size);

		// « 1/1 » du jeu → « x/2 » (le jeu ne connaît qu'un shard par emplacement).
		if (GameShardLabels.IsValidIndex(Index) && GameShardLabels[Index].IsValid() && Size > 0)
		{
			GameShardLabels[Index]->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "SlotFmt", "{0}/{1}"), Count, Size));
		}

		// Nos zones de clic suivent la position et la taille des emplacements du jeu.
		UWidget* GameSlot = GameShardSlots[Index].Get();
		UPFShardSlotCatcher* Catcher = ShardCatchers.IsValidIndex(Index) ? ShardCatchers[Index].Get() : nullptr;
		if (!GameSlot || !Catcher) { continue; }
		const ESlateVisibility Wanted = GameSlot->IsVisible() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
		if (Catcher->GetVisibility() != Wanted) { Catcher->SetVisibility(Wanted); }
		const UCanvasPanelSlot* GameCanvasSlot = Cast<UCanvasPanelSlot>(GameSlot->Slot);
		UCanvasPanelSlot* CatcherSlot = Cast<UCanvasPanelSlot>(Catcher->Slot);
		if (!GameCanvasSlot || !CatcherSlot) { continue; }
		const FVector2D Size2D = GameSlot->GetCachedGeometry().GetLocalSize();
		if (!CatcherSlot->GetPosition().Equals(GameCanvasSlot->GetPosition(), 0.5f)) { CatcherSlot->SetPosition(GameCanvasSlot->GetPosition()); }
		if (Size2D.X > 1.f && !CatcherSlot->GetSize().Equals(Size2D, 0.5f)) { CatcherSlot->SetSize(Size2D); }
	}
}

// ------------------------------------------------------------------ Événements des widgets
void UPFOverclockWidget::HandlePercentCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnCleared) { return; }
	SetPercentFromText(Text);
}

void UPFOverclockWidget::HandleRateCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnCleared) { return; }
	SetRateFromText(Text);
}

void UPFOverclockWidget::HandleSliderChanged(float Value)
{
	if (bSettingSlider) { return; }
	// Valeur visée pendant le glissement, bornée aux shards posés, arrondie à 1 %.
	DragPercent = FMath::Clamp(FMath::RoundToFloat(FractionToPercent(Value)), GetMinPercent(), GetMaxPercent());
	const float Clamped = PercentToFraction(DragPercent);
	// La poignée s'arrête au maximum permis par les shards posés, comme dans le jeu.
	if (SpeedSlider && !FMath::IsNearlyEqual(Clamped, Value, 0.002f))
	{
		TGuardValue<bool> Guard(bSettingSlider, true);
		SpeedSlider->SetValue(Clamped);
	}
	if (!bDragging) { SetPercent(DragPercent); } // clic simple ou manette
}

void UPFOverclockWidget::HandleSliderCaptureBegin()
{
	bDragging = true;
	DragPercent = GetPercent();
}

void UPFOverclockWidget::HandleSliderCaptureEnd()
{
	if (!bDragging) { return; }
	bDragging = false;
	SetPercent(DragPercent);
}

// ------------------------------------------------------------------ Outils partagés avec le panneau des lasers
UUserWidget* PFWidgetTools::FindGameOverclock(const UObject* From)
{
	// Notre widget est dans l'arbre du panneau du jeu : l'arbre a pour « outer » le Widget_Overclock.
	for (UObject* Outer = From ? From->GetOuter() : nullptr; Outer; Outer = Outer->GetOuter())
	{
		UUserWidget* Candidate = Cast<UUserWidget>(Outer);
		if (Candidate && Candidate->GetClass()->GetName().Contains(TEXT("Widget_Overclock"))) { return Candidate; }
	}
	return nullptr;
}

AFGBuildableFactory* PFWidgetTools::FindFactory(const UUserWidget* GameOverclock, const UWidget* From)
{
	if (GameOverclock)
	{
		if (AFGBuildableFactory* Found = ReadFactory(GameOverclock)) { return Found; }
	}
	const UWidget* Current = From;
	for (int32 Guard = 0; Current && Guard < 64; ++Guard)
	{
		if (const UUserWidget* AsUserWidget = Cast<UUserWidget>(Current))
		{
			if (AsUserWidget != From)
			{
				if (AFGBuildableFactory* Found = ReadFactory(AsUserWidget)) { return Found; }
			}
		}
		if (const UWidget* Parent = Current->GetParent())
		{
			Current = Parent;
			continue;
		}
		// Racine d'un arbre de widgets : on passe au widget qui le contient.
		const UUserWidget* Owner = Current->GetTypedOuter<UUserWidget>();
		if (!Owner || Owner == Current) { break; }
		Current = Owner;
	}
	return nullptr;
}

void PFWidgetTools::CopyStyle(const UWidget* From, UWidget* To, bool bCopyText) { CopyWidgetStyle(From, To, bCopyText); }

FLinearColor PFWidgetTools::HeatColor(float Alpha) { return HeatColorOf(Alpha); }

float PFWidgetTools::HeatAlpha(const AFGBuildableFactory* Machine, const UObject* Context, float& OutTemperature)
{
	OutTemperature = PFBalance::AmbientTemp;
	const APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Context);
	if (!IsValid(Machine) || !Heat) { return 0.f; }
	OutTemperature = Heat->GetHeat(Machine).Temperature;
	// Chaleur normale = machine à 100 % sans refroidissement (en difficile, toute la charge chauffe).
	const EPFHeatDifficulty Level = Heat->GetDifficulty();
	const float Normal = PFBalance::AmbientTemp + (Level == EPFHeatDifficulty::Easy ? 0.f : APFHeatSubsystem::GetHeatPerLoad(Level) * APFHeatSubsystem::GetHeatFactor(Machine));
	return FMath::Clamp((OutTemperature - Normal) / FMath::Max(PFBalance::ShutdownTemp - Normal, 1.f), 0.f, 1.f);
}

bool PFWidgetTools::ParseNumber(const FText& Text, float& Out)
{
	FString Value = Text.ToString();
	Value.ReplaceInline(TEXT("%"), TEXT(""));
	Value.ReplaceInline(TEXT(","), TEXT("."));
	Value.ReplaceInline(TEXT(" "), TEXT(""));
	Value.ReplaceInline(TEXT(" "), TEXT(""));
	Value.ReplaceInline(TEXT(" "), TEXT(""));
	if (Value.IsEmpty() || !Value.IsNumeric()) { return false; }
	Out = FCString::Atof(*Value);
	return FMath::IsFinite(Out);
}

AFGBuildableFactory* UPFOverclockWidget::FindFactory() const
{
	return PFWidgetTools::FindFactory(GameOverclock.Get(), this);
}

// ------------------------------------------------------------------ Échelle de la barre
float UPFOverclockWidget::GetBasePercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	const float Base = IsValid(Machine) ? Machine->GetMaxPotential() * 100.f : 100.f;
	return Base > 1.f ? Base : 100.f;
}

float UPFOverclockWidget::GetPercentPerSlot() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	TArray<int32> Slots;
	PFShardUtils::OverclockSlots(Machine, Slots);
	const float ShardsPerSlot = Slots.Num() > 0 ? float(GetShardCapacity()) / Slots.Num() : 1.f;
	const float PerSlot = FMath::Max(ShardsPerSlot, 1.f) * ShardBoost() * 100.f;
	return PerSlot > 1.f ? PerSlot : 50.f;
}

float UPFOverclockWidget::GetCapacityPercent() const
{
	return GetBasePercent() + GetBarSegments() * GetPercentPerSlot();
}

float UPFOverclockWidget::PercentToFraction(float Percent) const
{
	const float Total = FMath::Max(BarBigRatio + GetBarSegments() * BarSmallRatio, 0.01f);
	const float BaseFraction = BarBigRatio / Total;
	const float SlotFraction = BarSmallRatio / Total;
	const float Base = GetBasePercent();
	if (Percent <= Base) { return FMath::Clamp(BaseFraction * Percent / Base, 0.f, 1.f); }
	return FMath::Clamp(BaseFraction + SlotFraction * (Percent - Base) / GetPercentPerSlot(), 0.f, 1.f);
}

float UPFOverclockWidget::FractionToPercent(float Fraction) const
{
	const float Total = FMath::Max(BarBigRatio + GetBarSegments() * BarSmallRatio, 0.01f);
	const float BaseFraction = BarBigRatio / Total;
	const float SlotFraction = BarSmallRatio / Total;
	const float Base = GetBasePercent();
	Fraction = FMath::Clamp(Fraction, 0.f, 1.f);
	if (Fraction <= BaseFraction) { return Fraction / FMath::Max(BaseFraction, 0.0001f) * Base; }
	return Base + (Fraction - BaseFraction) / FMath::Max(SlotFraction, 0.0001f) * GetPercentPerSlot();
}

FText UPFOverclockWidget::FormatPercent(float Percent)
{
	// Comme le jeu : pourcentage au format de la langue (« 237.5% » en anglais, « 237,5 % » en français).
	FNumberFormattingOptions Options;
	Options.MinimumFractionalDigits = 0;
	Options.MaximumFractionalDigits = 1;
	return FText::AsPercent(Percent / 100.f, &Options);
}

// ------------------------------------------------------------------ Lecture
bool UPFOverclockWidget::IsPanelActive() const
{
	if (!GameOverclock.IsValid()) { return false; }
	const AFGBuildableFactory* Machine = Factory.Get();
	if (UPFLaserPanelWidget::IsLaser(Machine)) { return false; }   // foreuse et extracteur laser : UPFLaserPanelWidget
	if (!IsValid(Machine) || !Machine->GetCanChangePotential() || !APFHeatSubsystem::IsThermalLoad(Machine)
		|| (APFHeatSubsystem::KindOf(Machine) & APFHeatSubsystem::KindFusion)) { return false; }   // machines, centrales du jeu, pressuriseurs
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(const_cast<UPFOverclockWidget*>(this));
	return Schematics && Schematics->IsSchematicPurchased(UPFSchematic_ThermoAvancee::StaticClass());
}


float UPFOverclockWidget::GetPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	return IsValid(Machine) ? Machine->GetPendingPotential() * 100.f : 100.f;
}

float UPFOverclockWidget::GetMinPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	return IsValid(Machine) ? Machine->GetCurrentMinPotential() * 100.f : 0.f;
}

float UPFOverclockWidget::GetMaxPercent() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	return IsValid(Machine) ? FMath::Max(Machine->GetCurrentMaxPotential(), Machine->GetCurrentMinPotential()) * 100.f : 100.f;
}

int32 UPFOverclockWidget::GetShardCount() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	const UFGInventoryComponent* Inventory = IsValid(Machine) ? Machine->GetPotentialInventory() : nullptr;
	if (!Inventory) { return 0; }

	TArray<int32> Slots;
	PFShardUtils::OverclockSlots(Machine, Slots);
	int32 Count = 0;
	for (const int32 Index : Slots)
	{
		FInventoryStack Stack;
		if (Inventory->IsValidIndex(Index) && Inventory->GetStackFromIndex(Index, Stack) && Stack.HasItems()) { Count += Stack.NumItems; }
	}
	return Count;
}

int32 UPFOverclockWidget::GetShardCapacity() const
{
	const AFGBuildableFactory* Machine = Factory.Get();
	const UFGInventoryComponent* Inventory = IsValid(Machine) ? Machine->GetPotentialInventory() : nullptr;
	if (!Inventory) { return 0; }

	TArray<int32> Slots;
	PFShardUtils::OverclockSlots(Machine, Slots);
	int32 Capacity = 0;
	for (const int32 Index : Slots)
	{
		if (Inventory->IsValidIndex(Index)) { Capacity += FMath::Max(Inventory->GetSlotSize(Index, PFShardUtils::ShardClass()), 1); }
	}
	return Capacity;
}




float UPFOverclockWidget::GetTargetRatePerMinute(float Percent) const
{
	const float Scale = Percent / 100.f;

	if (const AFGBuildableManufacturer* Manufacturer = Cast<AFGBuildableManufacturer>(Factory.Get()))
	{
		const TSubclassOf<UFGRecipe> Recipe = Manufacturer->GetCurrentRecipe();
		const float Cycle = Manufacturer->GetDefaultProductionCycleTime();
		if (!Recipe || Cycle <= KINDA_SMALL_NUMBER) { return -1.f; }
		const TArray<FItemAmount> Products = UFGRecipe::GetProducts(Recipe);
		if (Products.Num() == 0 || !Products[0].ItemClass) { return -1.f; }

		float Amount = Products[0].Amount;
		if (UFGItemDescriptor::GetForm(Products[0].ItemClass) != EResourceForm::RF_SOLID) { Amount /= 1000.f; }
		return Amount * 60.f / Cycle * Scale;
	}

	if (const AFGBuildableGenerator* Generator = Cast<AFGBuildableGenerator>(Factory.Get())) { return Generator->CalcPowerProductionCapacityForPotential(Scale); }   // MW, comme le jeu

	if (const AFGBuildableResourceExtractor* Extractor = Cast<AFGBuildableResourceExtractor>(Factory.Get()))
	{
		const float Current = Extractor->GetCurrentPotential();
		if (Current <= KINDA_SMALL_NUMBER) { return -1.f; }
		return Extractor->GetExtractionPerMinute() / Current * Scale;
	}
	return -1.f;
}


// ------------------------------------------------------------------ Réglage
void UPFOverclockWidget::SetPercent(float Percent)
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine) || !FMath::IsFinite(Percent)) { return; }
	const float Clamped = FMath::Clamp(Percent, GetMinPercent(), GetMaxPercent());
	const float Potential = Clamped / 100.f;

	if (Machine->HasAuthority())
	{
		UPFRemoteCallObject::ApplyPotential(Machine, Potential);
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>())
		{
			Remote->Server_SetPotential(Machine, Potential);
		}
	}
}


void UPFOverclockWidget::SetPercentFromText(const FText& Text)
{
	float Value = 0.f;
	if (PFWidgetTools::ParseNumber(Text, Value)) { SetPercent(Value); }
}

void UPFOverclockWidget::SetRateFromText(const FText& Text)
{
	float Rate = 0.f;
	const float RateAt100 = GetTargetRatePerMinute(100.f);
	if (PFWidgetTools::ParseNumber(Text, Rate) && RateAt100 > KINDA_SMALL_NUMBER) { SetPercent(Rate / RateAt100 * 100.f); }
}

// ------------------------------------------------------------------ Shards
void UPFOverclockWidget::AddShard()
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine)) { return; }
	if (Machine->HasAuthority())
	{
		const AFGCharacterPlayer* Character = Cast<AFGCharacterPlayer>(GetOwningPlayerPawn());
		PFShardUtils::AddShard(Machine, Character ? Character->GetInventory() : nullptr);
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_AddShard(Machine); }
	}
}

void UPFOverclockWidget::RemoveShard()
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine)) { return; }
	if (Machine->HasAuthority())
	{
		const AFGCharacterPlayer* Character = Cast<AFGCharacterPlayer>(GetOwningPlayerPawn());
		if (PFShardUtils::RemoveShard(Machine, Character ? Character->GetInventory() : nullptr))
		{
			UPFRemoteCallObject::ApplyPotential(Machine, Machine->GetPendingPotential());
		}
		return;
	}
	if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_RemoveShard(Machine); }
	}
}

// ------------------------------------------------------------------ Zones de clic des emplacements de shards
TSharedRef<SWidget> UPFShardSlotCatcher::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Highlight = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PF_Highlight"));
		Highlight->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.f));
		Highlight->SetVisibility(ESlateVisibility::Visible);
		WidgetTree->RootWidget = Highlight;
	}
	return Super::RebuildWidget();
}

FReply UPFShardSlotCatcher::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UPFOverclockWidget* Panel = OwnerPanel.Get();
	if (!Panel) { return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent); }
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Panel->AddShard();
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Panel->RemoveShard();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UPFShardSlotCatcher::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Un double-clic compte comme un deuxième clic (sinon le 2e shard d'un emplacement demande d'attendre).
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UPFShardSlotCatcher::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	if (Highlight) { Highlight->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.12f)); }
}

void UPFShardSlotCatcher::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	if (Highlight) { Highlight->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.f)); }
}

bool UPFShardSlotCatcher::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UPFOverclockWidget* Panel = OwnerPanel.Get();
	if (!Panel || !InOperation) { return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation); }
	TSubclassOf<UFGItemDescriptor> Dragged = FindDraggedItemClass(InOperation);
	if (!Dragged) { Dragged = FindDraggedItemClass(InOperation->Payload); }
	// Objet connu mais pas un shard d'overclock : on laisse le jeu gérer (refus normal).
	if (Dragged && !PFShardUtils::IsOverclockShard(Dragged)) { return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation); }
	Panel->AddShard();
	return true;
}
