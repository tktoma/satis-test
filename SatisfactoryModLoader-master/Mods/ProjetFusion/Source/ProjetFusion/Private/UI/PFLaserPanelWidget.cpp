#include "UI/PFLaserPanelWidget.h"
#include "UI/PFOverclockWidget.h"
#include "UI/PFRemoteCallObject.h"
#include "Core/PFBalance.h"
#include "Core/PFText.h"
#include "Content/PFContent.h"
#include "Machines/PFDrillModule.h"
#include "Thermal/PFHeatSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableText.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGPlayerController.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceDescriptor.h"

namespace
{
	const FLinearColor PanelOrange(0.783538f, 0.291771f, 0.057806f, 1.f);      // #E59344, l'orange du jeu
	const FLinearColor PanelGrey(0.095307f, 0.095307f, 0.095307f, 1.f);        // #575757
	const FLinearColor PanelDim(0.30f, 0.30f, 0.30f, 1.f);
	const FLinearColor PanelRed(0.62f, 0.03f, 0.01f, 1.f);
	const FLinearColor PanelGreen(0.05f, 0.42f, 0.12f, 1.f);
	const FLinearColor CardOpen(0.603828f, 0.597202f, 0.597202f, 0.25f);       // le gris des champs du jeu
	const FLinearColor CardLocked(0.603828f, 0.597202f, 0.597202f, 0.12f);
	const FLinearColor TrackOpen(0.024f, 0.026f, 0.03f, 1.f);
	const FLinearColor TrackLocked(0.60f, 0.60f, 0.60f, 0.45f);
	const FLinearColor BarOpen(0.55f, 0.55f, 0.55f, 1.f);
	const FLinearColor BarLocked(0.78f, 0.78f, 0.78f, 1.f);

	constexpr float PanelWidth = 500.f;
	constexpr float CellsLeft = 205.f;
	constexpr float CellGap = 6.f;
	constexpr float CellHeight = 62.f;
	constexpr float TrackHeight = 14.f;
	constexpr float LoadSize = 7.f;
	constexpr int32 NumHeatCells = 28;

	/** Ce qui est branché sur une sortie : débit maximal par minute, 0 si rien ne le limite. */
	struct FPFLink
	{
		bool bConnected = false;
		float Limit = 0.f;
	};

	FPFLink BeltLink(const UFGFactoryConnectionComponent* Belt)
	{
		FPFLink Link;
		Link.bConnected = Belt && Belt->IsConnected();
		const UFGFactoryConnectionComponent* Other = Link.bConnected ? Belt->GetConnection() : nullptr;
		// Tapis du jeu : 120 cm/s = 60 objets/min.
		if (const AFGBuildableConveyorBase* Conveyor = Other ? Cast<AFGBuildableConveyorBase>(Other->GetOwner()) : nullptr) { Link.Limit = Conveyor->GetSpeed() * 0.5f; }
		return Link;
	}

	FPFLink PipeLink(const UFGPipeConnectionComponent* Pipe)
	{
		FPFLink Link;
		Link.bConnected = Pipe && Pipe->IsConnected();
		const UFGPipeConnectionComponentBase* Other = Link.bConnected ? Pipe->GetConnection() : nullptr;
		if (const AFGBuildablePipeline* Pipeline = Other ? Cast<AFGBuildablePipeline>(Other->GetOwner()) : nullptr) { Link.Limit = Pipeline->GetFlowLimit() * 60.f; }
		return Link;
	}

	FString Number(float Value)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		return FText::AsNumber(FMath::RoundToInt(Value), &Options).ToString();
	}

	void Say(UTextBlock* Block, const FString& Value, const FLinearColor& Color)
	{
		if (!Block) { return; }
		Block->SetText(FText::FromString(Value));
		Block->SetColorAndOpacity(FSlateColor(Color));
	}

	/** Cherche un widget Blueprint du jeu par un morceau du nom de sa classe, dans une fenêtre et les widgets qu'elle contient. */
	UUserWidget* FindInside(UUserWidget* Window, const TCHAR* ClassPart, int32 Depth = 0)
	{
		UUserWidget* Found = nullptr;
		if (!Window || !Window->WidgetTree || Depth > 6) { return nullptr; }
		Window->WidgetTree->ForEachWidget([&Found, ClassPart, Depth](UWidget* Child)
		{
			UUserWidget* Inner = Found ? nullptr : Cast<UUserWidget>(Child);
			if (!Inner) { return; }
			Found = Inner->GetClass()->GetName().Contains(ClassPart) ? Inner : FindInside(Inner, ClassPart, Depth + 1);
		});
		return Found;
	}

	UTextBlock* FirstText(UUserWidget* Window)
	{
		UTextBlock* Found = nullptr;
		if (Window && Window->WidgetTree)
		{
			Window->WidgetTree->ForEachWidget([&Found](UWidget* Child) { if (!Found) { Found = Cast<UTextBlock>(Child); } });
		}
		return Found;
	}
}

bool UPFLaserPanelWidget::IsLaser(const AActor* Machine)
{
	return APFDrillModule::IsLaserDrill(Machine) || APFDrillModule::IsLaserPump(Machine);
}

// ------------------------------------------------------------------ Construction
UTextBlock* UPFLaserPanelWidget::NewText(const TCHAR* GameName, float Size, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	const UUserWidget* Game = GameOverclock.Get();
	PFWidgetTools::CopyStyle(Game && Game->WidgetTree ? Game->WidgetTree->FindWidget(FName(GameName)) : nullptr, Block, false);
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Block;
}

TSharedRef<SWidget> UPFLaserPanelWidget::RebuildWidget()
{
	BuildLayout();
	return Super::RebuildWidget();
}

void UPFLaserPanelWidget::BuildLayout()
{
	if (!WidgetTree || Root) { return; }
	GameOverclock = PFWidgetTools::FindGameOverclock(this);
	UWidgetTree* GameTree = GameOverclock.IsValid() ? GameOverclock->WidgetTree.Get() : nullptr;
	auto Game = [GameTree](const TCHAR* Name) -> UWidget* { return GameTree ? GameTree->FindWidget(FName(Name)) : nullptr; };

	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PF_LaserRoot"));
	Root->SetVisibility(ESlateVisibility::Collapsed);
	WidgetTree->RootWidget = Root;
	auto Place = [this](UWidget* Widget, float X, float Y, float Width, float Height)
	{
		UCanvasPanelSlot* Canvas = Root->AddChildToCanvas(Widget);
		Canvas->SetPosition(FVector2D(X, Y));
		if (Width > 0.f) { Canvas->SetSize(FVector2D(Width, Height)); }
		else { Canvas->SetAutoSize(true); }
		return Canvas;
	};

	// --- Colonne de gauche : température, débit visé, électricité
	UTextBlock* HeatLabel = NewText(TEXT("TextBlock_44"), 10.f, PanelGrey);
	HeatLabel->SetText(FText::FromString(PF_TR(TEXT("Température :"), TEXT("Temperature:"))));
	Place(HeatLabel, 0.f, 0.f, 0.f, 0.f);
	UHorizontalBox* Heat = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Heat->SetVisibility(ESlateVisibility::HitTestInvisible);
	for (int32 Index = 0; Index < NumHeatCells; ++Index)
	{
		UImage* Segment = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Heat->AddChildToHorizontalBox(Segment)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HeatSegments.Add(Segment);
	}
	Place(Heat, 96.f, 6.f, 48.f, 8.f);
	HeatText = NewText(TEXT("TextBlock_44"), 10.f, PanelGrey);
	Place(HeatText, 190.f, 0.f, 0.f, 0.f)->SetAlignment(FVector2D(1.f, 0.f));

	UTextBlock* RateLabel = NewText(TEXT("mTargetProductionRateText"), 10.f, PanelGrey);
	RateLabel->SetText(FText::FromString(PF_TR(TEXT("Débit visé :"), TEXT("Target production rate:"))));
	Place(RateLabel, 0.f, 22.f, 0.f, 0.f);
	UBorder* RateBox = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	PFWidgetTools::CopyStyle(Game(TEXT("Border_132")), RateBox, false);
	RateBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	RateInput = WidgetTree->ConstructWidget<UEditableText>(UEditableText::StaticClass(), TEXT("PF_LaserRate"));
	PFWidgetTools::CopyStyle(Game(TEXT("mPercentText")), RateInput, false);
	RateInput->SetVisibility(ESlateVisibility::Visible);
	RateInput->OnTextCommitted.AddUniqueDynamic(this, &UPFLaserPanelWidget::HandleRateCommitted);
	RateBox->SetContent(RateInput);
	UHorizontalBox* RateRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RateRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	RateRow->AddChildToHorizontalBox(RateBox);
	UnitText = NewText(TEXT("mPartsPerMinuteText"), 12.f, PanelGrey);
	UHorizontalBoxSlot* UnitSlot = RateRow->AddChildToHorizontalBox(UnitText);
	UnitSlot->SetVerticalAlignment(VAlign_Center);
	UnitSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
	Place(RateRow, 1.f, 40.f, 0.f, 0.f);
	PowerText = NewText(TEXT("mPartsPerMinuteText"), 9.f, PanelGrey);
	Place(PowerText, 1.f, 76.f, 0.f, 0.f);

	// --- À droite, à la place des shards : une carte par sortie
	Cells.SetNum(MaxCells);
	for (int32 Index = 0; Index < MaxCells; ++Index)
	{
		FPFLaserCell& Cell = Cells[Index];
		Cell.Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Cell.Card->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 5.f));
		Cell.Card->SetPadding(FMargin(0.f));
		Cell.Card->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanel* Inside = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Cell.Card->SetContent(Inside);
		if (UBorderSlot* InsideSlot = Cast<UBorderSlot>(Inside->Slot)) { InsideSlot->SetHorizontalAlignment(HAlign_Fill); InsideSlot->SetVerticalAlignment(VAlign_Fill); }
		Place(Cell.Card, CellsLeft, 0.f, 69.f, CellHeight);

		Cell.Title = NewText(TEXT("TextBlock_44"), 7.5f, PanelGrey);
		UCanvasPanelSlot* TitleSlot = Inside->AddChildToCanvas(Cell.Title);
		TitleSlot->SetAutoSize(true);
		TitleSlot->SetPosition(FVector2D(5.f, 2.f));
		Cell.Dot = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Cell.Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		UCanvasPanelSlot* DotSlot = Inside->AddChildToCanvas(Cell.Dot);
		DotSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
		DotSlot->SetPosition(FVector2D(-11.f, 6.f));
		DotSlot->SetSize(FVector2D(6.f, 6.f));

		Cell.Track = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Cell.Track->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		UCanvasPanelSlot* TrackSlot = Inside->AddChildToCanvas(Cell.Track);
		TrackSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 0.f));
		TrackSlot->SetOffsets(FMargin(4.f, 17.f, 4.f, TrackHeight));
		for (int32 Load = 0; Load < LoadsPerCell; ++Load)
		{
			UBorder* Item = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Item->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 2.f));
			UCanvasPanelSlot* ItemSlot = Inside->AddChildToCanvas(Item);
			ItemSlot->SetSize(FVector2D(LoadSize, LoadSize));
			Cell.Loads.Add(Item);
		}

		Cell.Value = NewText(TEXT("TextBlock_44"), 10.f, PanelOrange);
		UCanvasPanelSlot* ValueSlot = Inside->AddChildToCanvas(Cell.Value);
		ValueSlot->SetAutoSize(true);
		ValueSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
		ValueSlot->SetAlignment(FVector2D(0.5f, 0.f));
		ValueSlot->SetPosition(FVector2D(0.f, 31.f));
		Cell.State = NewText(TEXT("mPartsPerMinuteText"), 7.f, PanelGrey);
		UCanvasPanelSlot* StateSlot = Inside->AddChildToCanvas(Cell.State);
		StateSlot->SetAutoSize(true);
		StateSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 0.f));
		StateSlot->SetAlignment(FVector2D(0.5f, 0.f));
		StateSlot->SetPosition(FVector2D(0.f, 47.f));

		// Tranche de la barre du bas
		Cell.Bar = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Cell.Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Cell.Bar, 0.f, 101.f, 10.f, 20.f);
		Cell.BarFill = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Cell.BarFill->SetColorAndOpacity(PanelOrange);
		Cell.BarFill->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Cell.BarFill, 0.f, 101.f, 10.f, 20.f);
	}

	// --- Sous les cartes : le sous-produit du module
	UBorder* Side = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Side->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 5.f));
	Side->SetBrushColor(CardOpen);
	Side->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(Side, CellsLeft, 66.f, PanelWidth - CellsLeft, 30.f);
	SideIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	SideIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(SideIcon, CellsLeft + 5.f, 69.f, 24.f, 24.f);
	SideText = NewText(TEXT("TextBlock_44"), 8.f, PanelGrey);
	Place(SideText, CellsLeft + 35.f, 67.f, 0.f, 0.f);
	SideState = NewText(TEXT("mPartsPerMinuteText"), 7.5f, PanelGrey);
	Place(SideState, CellsLeft + 35.f, 80.f, 0.f, 0.f);

	// --- Curseur du jeu, et graduations dessous
	Slider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), TEXT("PF_LaserSlider"));
	PFWidgetTools::CopyStyle(Game(TEXT("MainSlider")), Slider, false);
	Slider->SetVisibility(ESlateVisibility::Visible);
	Slider->SetMinValue(0.f);
	Slider->SetMaxValue(1.f);
	Slider->OnValueChanged.AddUniqueDynamic(this, &UPFLaserPanelWidget::HandleSliderChanged);
	Slider->OnMouseCaptureBegin.AddUniqueDynamic(this, &UPFLaserPanelWidget::HandleCaptureBegin);
	Slider->OnMouseCaptureEnd.AddUniqueDynamic(this, &UPFLaserPanelWidget::HandleCaptureEnd);
	Slider->OnControllerCaptureBegin.AddUniqueDynamic(this, &UPFLaserPanelWidget::HandleCaptureBegin);
	Slider->OnControllerCaptureEnd.AddUniqueDynamic(this, &UPFLaserPanelWidget::HandleCaptureEnd);
	Place(Slider, 0.f, 101.f, PanelWidth, 20.f);
	for (int32 Index = 0; Index <= MaxCells; ++Index)
	{
		UTextBlock* Tick = NewText(TEXT("mBarText_1"), 8.f, PanelGrey);
		Place(Tick, 0.f, 125.f, 0.f, 0.f);
		Ticks.Add(Tick);
	}
	Arrange(MaxCells);
}

void UPFLaserPanelWidget::Arrange(int32 Count)
{
	Count = FMath::Clamp(Count, 1, MaxCells);
	if (Arranged == Count) { return; }
	Arranged = Count;
	const float CellWidth = (PanelWidth - CellsLeft - CellGap * (Count - 1)) / Count;
	const float BarWidth = PanelWidth / Count;
	auto Move = [](const UWidget* Widget, float X, float Width)
	{
		if (UCanvasPanelSlot* Canvas = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			Canvas->SetPosition(FVector2D(X, Canvas->GetPosition().Y));
			Canvas->SetSize(FVector2D(Width, Canvas->GetSize().Y));
		}
	};
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const ESlateVisibility Shown = Index < Count ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		Cells[Index].Card->SetVisibility(Shown);
		Cells[Index].Bar->SetVisibility(Shown);
		Cells[Index].BarFill->SetVisibility(Shown);
		Move(Cells[Index].Card, CellsLeft + Index * (CellWidth + CellGap), CellWidth);
		Move(Cells[Index].Bar, Index * BarWidth, BarWidth - (Index + 1 < Count ? 1.f : 0.f));
		Move(Cells[Index].BarFill, Index * BarWidth, 0.01f);
	}
	for (int32 Index = 0; Index < Ticks.Num(); ++Index)
	{
		Ticks[Index]->SetVisibility(Index <= Count ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* Canvas = Cast<UCanvasPanelSlot>(Ticks[Index]->Slot))
		{
			Canvas->SetAlignment(FVector2D(Index == 0 ? 0.f : 1.f, 0.f));
			Canvas->SetPosition(FVector2D(Index * BarWidth, 125.f));
		}
	}
}

// ------------------------------------------------------------------ Cycle de vie
void UPFLaserPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	RefreshTimer = 0.f;
	DisplayTries = 0;
	Factory = PFWidgetTools::FindFactory(GameOverclock.Get(), this);
	ApplyGameVisibility(IsLaser(Factory.Get()));
	if (IsLaser(Factory.Get())) { Refresh(); }
}

void UPFLaserPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = 0.2f;
		Factory = PFWidgetTools::FindFactory(GameOverclock.Get(), this);   // la fenêtre du jeu peut resservir pour une autre machine
		ApplyGameVisibility(IsLaser(Factory.Get()));
		if (IsLaser(Factory.Get())) { Refresh(); }
	}
	if (Root && Root->GetVisibility() != ESlateVisibility::Collapsed) { Animate(InDeltaTime); }
}

void UPFLaserPanelWidget::ApplyGameVisibility(bool bLaser)
{
	UUserWidget* Game = GameOverclock.Get();
	if (!Root || !Game || !Game->WidgetTree) { return; }
	Root->SetVisibility(bLaser ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	UWidget* Content = Game->WidgetTree->FindWidget(FName(TEXT("CanvasPanel_0")));
	UWidget* Locked = Game->WidgetTree->FindWidget(FName(TEXT("mOverClockPanelLocked")));
	UTextBlock* Label = FirstText(Cast<UUserWidget>(Game->WidgetTree->FindWidget(FName(TEXT("OverclockLabel")))));

	if (bLaser)
	{
		if (!bGameHidden)
		{
			if (Content) { ContentVisibility = Content->GetVisibility(); }
			if (Locked) { LockedVisibility = Locked->GetVisibility(); }
			if (Label) { GameLabel = Label->GetText(); }
			bGameHidden = true;
		}
		// Réappliqué à chaque passage : le Blueprint du jeu peut réafficher ses morceaux.
		if (Content && Content->GetVisibility() != ESlateVisibility::Collapsed) { Content->SetVisibility(ESlateVisibility::Collapsed); }
		if (Locked && Locked->GetVisibility() != ESlateVisibility::Collapsed) { Locked->SetVisibility(ESlateVisibility::Collapsed); }
		if (Label) { Label->SetText(FText::FromString(PF_TR(TEXT("DÉBIT"), TEXT("OUTPUT RATE")))); }
	}
	else if (bGameHidden)
	{
		if (Content) { Content->SetVisibility(ContentVisibility); }
		if (Locked) { Locked->SetVisibility(LockedVisibility); }
		if (Label) { Label->SetText(GameLabel); }
		bGameHidden = false;
	}

	// En haut, « 0 s » par cycle n'apprend rien et recouvre l'électricité (« 1 397,5 MW0 s ») : on laisse la place aux mégawatts.
	if (!ProductionDisplay.IsValid() && bLaser && DisplayTries < 25)
	{
		++DisplayTries;
		ProductionDisplay = FindInside(Game->GetTypedOuter<UUserWidget>(), TEXT("ProductionDisplayModule_Production"));
	}
	if (UUserWidget* Display = ProductionDisplay.Get(); Display && Display->WidgetTree)
	{
		const ESlateVisibility Wanted = bLaser ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible;
		for (const TCHAR* Name : { TEXT("mCycleTimeIcon"), TEXT("mCycleTimeText") })
		{
			UWidget* Widget = Display->WidgetTree->FindWidget(FName(Name));
			if (Widget && (bLaser ? Widget->GetVisibility() != Wanted : Widget->GetVisibility() == ESlateVisibility::Collapsed)) { Widget->SetVisibility(Wanted); }
		}
		if (!bLaser) { ProductionDisplay.Reset(); }
	}
}

// ------------------------------------------------------------------ Affichage
void UPFLaserPanelWidget::Refresh()
{
	const AFGBuildableResourceExtractor* Machine = Cast<AFGBuildableResourceExtractor>(Factory.Get());
	if (!IsValid(Machine) || !Root || Cells.Num() != MaxCells) { return; }
	const bool bPump = APFDrillModule::IsLaserPump(Machine);
	const float PerOutput = bPump ? PFBalance::LaserPipeRate : PFBalance::LaserBeltRate;

	// Le module rattaché donne les sorties en plus.
	const APFDrillModule* Module = nullptr;
	for (TActorIterator<APFDrillModule> It(Machine->GetWorld()); It; ++It)
	{
		if (It->GetLinkedMiner() == Machine && !It->GetIsDismantled()) { Module = *It; break; }
	}
	const int32 Count = bPump ? PFBalance::LaserPumpMaxOutputs : PFBalance::LaserDrillMaxOutputs;
	const int32 Outputs = FMath::Clamp(1 + (Module ? Module->GetExtraOutputs() : 0), 1, Count);
	Arrange(Count);
	FullScale = Count * PerOutput;
	Available = Outputs * PerOutput;
	Lowest = Available * FMath::Clamp(Machine->GetCurrentMinPotential(), 0.f, 1.f);
	bRunning = Machine->IsProducing();

	const float Potential = bDragging ? DragRate / Available : FMath::Clamp(Machine->GetPendingPotential(), 0.f, 1.f);
	const float Rate = Potential * Available;

	// Colonne de gauche
	if (RateInput && !RateInput->HasKeyboardFocus()) { RateInput->SetText(FText::FromString(Number(Rate))); }
	Say(UnitText, bPump ? PF_TR(TEXT("m³/min"), TEXT("m³/min")) : PF_TR(TEXT("par min"), TEXT("per min")), PanelGrey);
	const float Yield = APFHeatSubsystem::GetSpeedMultiplier(Machine);
	const float Power = Machine->CalcProducingPowerConsumptionForPotential(Potential);
	if (Yield < 0.995f) { Say(PowerText, PF_PRINTF(TEXT("%s MW · chaleur : %s réels"), TEXT("%s MW · heat: %s actual"), *Number(Power), *Number(Rate * Yield)), PanelRed); }
	else { Say(PowerText, PF_PRINTF(TEXT("%s MW à ce débit"), TEXT("%s MW at this rate"), *Number(Power)), PanelGrey); }

	float Temperature = 0.f;
	const float HeatAlpha = PFWidgetTools::HeatAlpha(Machine, this, Temperature);
	for (int32 Index = 0; Index < HeatSegments.Num(); ++Index)
	{
		const bool bLit = Index < FMath::RoundToInt(HeatAlpha * HeatSegments.Num());
		HeatSegments[Index]->SetColorAndOpacity(bLit ? PFWidgetTools::HeatColor((Index + 0.5f) / HeatSegments.Num()) : FLinearColor(0.095f, 0.095f, 0.095f, 0.35f));
	}
	Say(HeatText, FString::Printf(TEXT("%s °C"), *Number(Temperature)), HeatAlpha > 0.f ? PFWidgetTools::HeatColor(HeatAlpha) : PanelGrey);

	// Branchements, dans l'ordre : la sortie de la machine, puis celles du module.
	TArray<FPFLink, TInlineAllocator<MaxCells>> Links;
	if (bPump)
	{
		TInlineComponentArray<UFGPipeConnectionComponent*> Pipes(Machine);
		UFGPipeConnectionComponent* const* Own = Pipes.FindByPredicate([](const UFGPipeConnectionComponent* Pipe) { return Pipe && Pipe->GetPipeConnectionType() != EPipeConnectionType::PCT_CONSUMER; });
		Links.Add(PipeLink(Own ? *Own : nullptr));
		if (Module) { for (const UFGPipeConnectionComponent* Pipe : Module->GetPipeOutputs()) { Links.Add(PipeLink(Pipe)); } }
	}
	else
	{
		TInlineComponentArray<UFGFactoryConnectionComponent*> Belts(Machine);
		UFGFactoryConnectionComponent* const* Own = Belts.FindByPredicate([](const UFGFactoryConnectionComponent* Belt) { return Belt && Belt->GetDirection() == EFactoryConnectionDirection::FCD_OUTPUT; });
		Links.Add(BeltLink(Own ? *Own : nullptr));
		if (Module) { for (const UFGFactoryConnectionComponent* Belt : Module->GetBeltOutputs()) { Links.Add(BeltLink(Belt)); } }
	}

	// Cartes et barre : la machine remplit d'abord sa propre sortie, le reste passe par le module.
	FString Problem;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FPFLaserCell& Cell = Cells[Index];
		const bool bOpen = Index < Outputs;
		const float Flow = bOpen ? FMath::Clamp(Rate - Index * PerOutput, 0.f, PerOutput) : 0.f;
		const FPFLink Link = Links.IsValidIndex(Index) ? Links[Index] : FPFLink();
		const bool bLimited = Link.bConnected && Link.Limit > 0.f && Link.Limit < Flow - 1.f;
		Cell.Flow = Link.bConnected ? (bLimited ? Link.Limit : Flow) / PerOutput : 0.f;

		Cell.Card->SetBrushColor(bOpen ? CardOpen : CardLocked);
		Cell.Track->SetBrushColor(bOpen ? TrackOpen : TrackLocked);
		Say(Cell.Title, Index == 0 ? FString(PF_TR(TEXT("BASE"), TEXT("BASE"))) : PF_PRINTF(TEXT("MODULE %d"), TEXT("MODULE %d"), Index), bOpen ? PanelGrey : PanelDim);
		if (!bOpen)
		{
			Say(Cell.Value, TEXT("-"), PanelDim);
			Say(Cell.State, PF_PRINTF(TEXT("module Mk%d"), TEXT("Mk.%d module"), Index), PanelDim);
			Cell.Dot->SetColorAndOpacity(PanelDim);
		}
		else
		{
			Say(Cell.Value, Number(Flow), Flow > 0.5f ? PanelOrange : PanelDim);
			if (!Link.bConnected)
			{
				Say(Cell.State, PF_TR(TEXT("débranchée"), TEXT("unplugged")), Flow > 0.5f ? PanelRed : PanelDim);
				Cell.Dot->SetColorAndOpacity(Flow > 0.5f ? PanelRed : PanelDim);
			}
			else if (bLimited)
			{
				Say(Cell.State, PF_PRINTF(TEXT("limitée à %s"), TEXT("capped at %s"), *Number(Link.Limit)), PanelRed);
				Cell.Dot->SetColorAndOpacity(PanelOrange);
				if (bPump && Problem.IsEmpty())
				{
					Problem = PF_PRINTF(TEXT("sortie %d : tuyau limité à %s m³/min, il faut un Mk3"), TEXT("output %d: pipe capped at %s m³/min, use a Mk.3"), Index + 1, *Number(Link.Limit));
				}
			}
			else
			{
				Say(Cell.State, Flow > 0.5f ? PF_TR(TEXT("tout passe"), TEXT("all good")) : PF_TR(TEXT("en réserve"), TEXT("spare")), Flow > 0.5f ? PanelGreen : PanelDim);
				Cell.Dot->SetColorAndOpacity(Flow > 0.5f ? PanelGreen : PanelDim);
			}
		}

		Cell.Bar->SetColorAndOpacity(bOpen ? BarOpen : BarLocked);
		if (UCanvasPanelSlot* Canvas = Cast<UCanvasPanelSlot>(Cell.BarFill->Slot))
		{
			const float BarWidth = PanelWidth / Count - (Index + 1 < Count ? 1.f : 0.f);
			Canvas->SetSize(FVector2D(FMath::Max(0.01f, BarWidth * Flow / PerOutput), 20.f));
		}
	}
	for (int32 Index = 0; Index <= Count && Ticks.IsValidIndex(Index); ++Index)
	{
		Say(Ticks[Index], Number(Index * PerOutput), Index <= Outputs ? PanelOrange : PanelGrey);
	}
	if (Slider && !bDragging)
	{
		TGuardValue<bool> Guard(bSettingSlider, true);
		Slider->SetValue(Rate / FullScale);
	}
	RefreshByproduct(Machine, Module, Rate, Potential, Outputs, bPump, Problem);
}

void UPFLaserPanelWidget::RefreshByproduct(const AFGBuildableResourceExtractor* Machine, const APFDrillModule* Module, float Rate, float Potential, int32 Outputs, bool bPump, const FString& Problem)
{
	const TScriptInterface<IFGExtractableResourceInterface> Extractable = Machine->GetExtractableResource();
	const TSubclassOf<UFGResourceDescriptor> Resource = Extractable.GetInterface() ? Extractable->GetResourceClass() : nullptr;
	const FPFByproduct Byproduct = bPump ? FPFByproduct() : FPFContent::GetDrillByproduct(Resource);

	const TSubclassOf<UFGItemDescriptor> Shown = Byproduct.Item ? Byproduct.Item : TSubclassOf<UFGItemDescriptor>(Resource);
	UTexture2D* Icon = Shown ? UFGItemDescriptor::GetSmallIcon(Shown) : nullptr;
	if (Icon) { SideIcon->SetBrushFromTexture(Icon); }
	SideIcon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	if (bPump)
	{
		const FString Fluid = Resource ? UFGItemDescriptor::GetItemName(Resource).ToString() : FString(TEXT("-"));
		Say(SideText, PF_PRINTF(TEXT("%s : 1 200 m³/min par tuyau Mk3"), TEXT("%s: 1,200 m³/min per Mk.3 pipe"), *Fluid), PanelGrey);
		if (!Problem.IsEmpty()) { Say(SideState, Problem, PanelRed); }
		else { Say(SideState, Outputs < Arranged ? PF_TR(TEXT("un module ajoute des sorties"), TEXT("a module adds outputs")) : PF_TR(TEXT("toutes les sorties sont ouvertes"), TEXT("every output is open")), PanelDim); }
		return;
	}
	if (GetNameSafe(Resource).Contains(TEXT("OreUranium")))
	{
		Say(SideText, PF_TR(TEXT("Uranium refusé"), TEXT("Uranium refused")), PanelRed);
		Say(SideState, PF_TR(TEXT("la foreuse laser reste arrêtée sur ce gisement"), TEXT("the laser miner stays off on this node")), PanelRed);
		return;
	}
	if (!Byproduct.Item)
	{
		Say(SideText, PF_TR(TEXT("Pas de sous-produit"), TEXT("No byproduct")), PanelGrey);
		Say(SideState, PF_TR(TEXT("cette ressource n'en donne pas"), TEXT("this resource gives none")), PanelDim);
		return;
	}

	const FString Name = UFGItemDescriptor::GetItemName(Byproduct.Item).ToString();
	if (!Module)
	{
		Say(SideText, PF_PRINTF(TEXT("Sous-produit : %s"), TEXT("Byproduct: %s"), *Name), PanelGrey);
		Say(SideState, PF_TR(TEXT("posez un module pour le récupérer"), TEXT("add a module to collect it")), PanelDim);
		return;
	}
	// Même calcul que le module (APFDrillModule::GameThreadUpdate).
	const float Side = Rate * PFBalance::ByproductRatio * FMath::Pow(FMath::Max(Potential, 0.01f), PFBalance::ByproductExponent - 1.f);
	Say(SideText, Byproduct.bIsGas ? FString::Printf(TEXT("%s : %s m³/min"), *Name, *Number(Side)) : FString::Printf(TEXT("%s : %s /min"), *Name, *Number(Side)), PanelGrey);
	if (Byproduct.bIsGas)
	{
		const FPFLink Link = PipeLink(Module->GetPipeOutputs().Num() > 0 ? Module->GetPipeOutputs()[0].Get() : nullptr);
		const float Limit = Link.Limit > 0.f ? Link.Limit : PFBalance::PipeMk3FlowPerMinute;
		if (!Link.bConnected) { Say(SideState, PF_TR(TEXT("aucun tuyau sur le module : il est perdu"), TEXT("no pipe on the module: it is lost")), PanelRed); }
		else if (Limit < Side) { Say(SideState, PF_PRINTF(TEXT("tuyau trop petit : %s m³/min perdus"), TEXT("pipe too small: %s m³/min lost"), *Number(Side - Limit)), PanelRed); }
		else { Say(SideState, PF_PRINTF(TEXT("le tuyau suit : %s %% de ses %s m³/min"), TEXT("the pipe keeps up: %s%% of its %s m³/min"), *Number(100.f * Side / Limit), *Number(Limit)), PanelGreen); }
		return;
	}
	// Solide : il part par les mêmes tapis que le minerai du module.
	const float Room = Available - FMath::Max(Rate, PFBalance::LaserBeltRate);
	if (Side <= Room + 1.f) { Say(SideState, PF_TR(TEXT("par les tapis du module"), TEXT("on the module's belts")), PanelGreen); }
	else { Say(SideState, PF_PRINTF(TEXT("tapis pleins : le minerai descend à %s /min"), TEXT("belts full: ore drops to %s /min"), *Number(Available * Rate / FMath::Max(Rate + Side, 1.f))), PanelOrange); }
}

void UPFLaserPanelWidget::Animate(float DeltaTime)
{
	const bool bPump = APFDrillModule::IsLaserPump(Factory.Get());
	Phase = FMath::Fmod(Phase + DeltaTime, 1000.f);
	for (FPFLaserCell& Cell : Cells)
	{
		if (!Cell.Card || Cell.Card->GetVisibility() == ESlateVisibility::Collapsed) { continue; }
		const float Width = static_cast<float>(Cell.Card->GetCachedGeometry().GetLocalSize().X) - 8.f - LoadSize;
		const bool bShown = Cell.Flow > 0.001f && Width > 1.f;
		for (int32 Index = 0; Index < Cell.Loads.Num(); ++Index)
		{
			UBorder* Item = Cell.Loads[Index];
			const ESlateVisibility Wanted = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
			if (Item->GetVisibility() != Wanted) { Item->SetVisibility(Wanted); }
			if (!bShown) { continue; }
			// À l'arrêt, le contenu reste en place, éteint. En marche, un passage complet par seconde à plein débit.
			const float At = FMath::Frac((bRunning ? Phase * (0.25f + 0.75f * Cell.Flow) : 0.12f) + static_cast<float>(Index) / Cell.Loads.Num());
			if (UCanvasPanelSlot* Canvas = Cast<UCanvasPanelSlot>(Item->Slot)) { Canvas->SetPosition(FVector2D(4.f + At * Width, 17.f + 0.5f * (TrackHeight - LoadSize))); }
			const float Fade = FMath::Clamp(6.f * FMath::Min(At, 1.f - At), 0.f, 1.f);
			FLinearColor Color = bPump ? FLinearColor(0.16f, 0.55f, 0.89f, 1.f) : PanelOrange;
			Color.A = Fade * (bRunning ? 1.f : 0.35f);
			Item->SetBrushColor(Color);
		}
	}
}

// ------------------------------------------------------------------ Réglage
float UPFLaserPanelWidget::SnapRate(float Rate) const
{
	const float PerOutput = PFBalance::LaserBeltRate;
	const float Whole = FMath::RoundToFloat(Rate / PerOutput) * PerOutput;
	Rate = FMath::Abs(Rate - Whole) < 40.f ? Whole : FMath::RoundToFloat(Rate / 10.f) * 10.f;
	return FMath::Clamp(Rate, Lowest, Available);
}

void UPFLaserPanelWidget::HandleSliderChanged(float NewValue)
{
	if (bSettingSlider || !Slider) { return; }
	DragRate = SnapRate(NewValue * FullScale);
	{
		TGuardValue<bool> Guard(bSettingSlider, true);
		Slider->SetValue(DragRate / FullScale);      // la poignée s'arrête au bout de ce que permet le module
	}
	if (bDragging) { Refresh(); }
	else { SendRate(DragRate); }
}

void UPFLaserPanelWidget::HandleCaptureBegin()
{
	const AFGBuildableFactory* Machine = Factory.Get();
	DragRate = IsValid(Machine) ? FMath::Clamp(Machine->GetPendingPotential(), 0.f, 1.f) * Available : Available;
	bDragging = true;
}

void UPFLaserPanelWidget::HandleCaptureEnd()
{
	if (!bDragging) { return; }
	bDragging = false;
	SendRate(DragRate);
}

void UPFLaserPanelWidget::HandleRateCommitted(const FText& NewText, ETextCommit::Type CommitMethod)
{
	float Rate = 0.f;
	if (CommitMethod == ETextCommit::OnCleared || !PFWidgetTools::ParseNumber(NewText, Rate)) { return; }
	SendRate(FMath::Clamp(Rate, Lowest, Available));
}

void UPFLaserPanelWidget::SendRate(float Rate)
{
	AFGBuildableFactory* Machine = Factory.Get();
	if (!IsValid(Machine) || Available <= 0.f) { return; }
	const float Potential = Rate / Available;
	if (Machine->HasAuthority())
	{
		UPFRemoteCallObject::ApplyPotential(Machine, Potential);
		Refresh();
		return;
	}
	AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer());
	if (UPFRemoteCallObject* Remote = Controller ? Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>() : nullptr) { Remote->Server_SetPotential(Machine, Potential); }
}
