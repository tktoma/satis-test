#include "UI/PFThermalWindow.h"
#include "Core/PFText.h"
#include "Core/PFBalance.h"
#include "Thermal/PFHeatSubsystem.h"
#include "Thermal/PFHeatLibrary.h"
#include "Machines/PFBuildables.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGPowerInfoComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "UObject/UnrealType.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Thermal/PFThermal.h"
#include "FGPipeConnectionComponent.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceDescriptor.h"
#include "Resources/FGExtractableResourceInterface.h"
#include "Machines/PFDrillModule.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "FGFactoryConnectionComponent.h"
#include "Space/PFSpaceSubsystem.h"
#include "Space/PFSpaceBuildables.h"
#include "Buildables/FGBuildableManufacturer.h"

namespace
{
	const TCHAR* const WindowClassPath = TEXT("/Game/FactoryGame/Interface/UI/Widget_Window_DarkMode.Widget_Window_DarkMode_C");
	const TCHAR* const OverclockClassPath = TEXT("/Game/FactoryGame/Interface/UI/InGame/-Shared/Widget_Overclock.Widget_Overclock_C");
	const TCHAR* const FontPath = TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText");
	// Fond des fenêtres du jeu (flou + noir à 89 %) et cadres des « écrans » (Widget_Manufacturing : TXUI_Screen en Box, marge 0,5).
	const TCHAR* const ContentBackgroundPath = TEXT("/Game/FactoryGame/Interface/UI/InGame/Widget_Window_ContentBackground_DarkMode.Widget_Window_ContentBackground_DarkMode_C");
	const TCHAR* const ScreenTexturePath = TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/TXUI_Screen.TXUI_Screen");
	const TCHAR* const ScreenFrameTexturePath = TEXT("/Game/FactoryGame/Interface/UI/Assets/Shared/TXUI_Screen_Frame.TXUI_Screen_Frame");
	/** Épaisseur du cadre sombre de TXUI_Screen dessiné à sa taille (64 px, coins de 32 px). */
	constexpr float ScreenBezel = 10.f;

	// Couleurs des fenêtres du jeu
	const FLinearColor White(1.f, 1.f, 1.f, 1.f);
	const FLinearColor CardGrey = FLinearColor::FromSRGBColor(FColor(241, 241, 241));
	const FLinearColor RowGrey = FLinearColor::FromSRGBColor(FColor(247, 247, 247));
	const FLinearColor AbbrGrey = FLinearColor::FromSRGBColor(FColor(217, 217, 217));
	const FLinearColor TrackGrey = FLinearColor::FromSRGBColor(FColor(227, 227, 227));
	const FLinearColor Dark = FLinearColor::FromSRGBColor(FColor(32, 34, 36));
	const FLinearColor DarkTrack = FLinearColor::FromSRGBColor(FColor(18, 19, 20));
	const FLinearColor TextGrey = FLinearColor::FromSRGBColor(FColor(87, 87, 87));
	const FLinearColor TextDark = FLinearColor::FromSRGBColor(FColor(42, 42, 42));
	const FLinearColor TextLight = FLinearColor::FromSRGBColor(FColor(230, 230, 230));
	const FLinearColor TextDim = FLinearColor::FromSRGBColor(FColor(154, 160, 166));
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(229, 147, 68));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(192, 57, 43));
	const FLinearColor BrightRed(1.f, 0.01f, 0.005f, 1.f);
	const FLinearColor Blue = FLinearColor::FromSRGBColor(FColor(43, 123, 185));
	const FLinearColor LightBlue = FLinearColor::FromSRGBColor(FColor(111, 195, 242));
	const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(62, 207, 110));

	constexpr int32 NumMachineRows = 6;
	constexpr int32 NumRowSegments = 20;
	constexpr int32 NumExchangeBars = 24;
	constexpr float TankHeight = 250.f;
	constexpr float BarHalfHeight = 60.f;
	constexpr float FlowGraphHeight = 110.f;
	constexpr int32 MaxPortCells = 4;
	/** Piège magnétique : violet de l'antimatière, hauteur de la jauge, largeur de la barre de progression. */
	const FLinearColor TrapViolet = FLinearColor::FromSRGBColor(FColor(186, 104, 255));
	constexpr float TrapGaugeHeight = 220.f;
	constexpr float TrapBarWidth = 490.f;

	FText CubicPerMinute(float Value)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Value < 10.f ? 1 : 0;
		return FText::Format(NSLOCTEXT("ProjetFusion", "M3Fmt", "{0} m³/min"), FText::AsNumber(Value, &Options));
	}

	/** Échelle « ronde » du graphique du débit : 60, 120, 300 ou 600 m³/min. */
	float FlowScale(float Peak)
	{
		for (const float Step : { 60.f, 120.f, 300.f }) { if (Peak <= Step) { return Step; } }
		return FMath::Max(PFBalance::GasVentFlowPerMinute, Peak);
	}

	/** Débit d'un module : objets/min, ou m³/min pour un fluide. */
	FText PerMinute(float Value, bool bFluid)
	{
		if (bFluid) { return CubicPerMinute(Value); }
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = Value < 10.f ? 1 : 0;
		return FText::Format(NSLOCTEXT("ProjetFusion", "PerMinFmt", "{0} /min"), FText::AsNumber(Value, &Options));
	}

	/** Échelle « ronde » d'un graphique : 10, 30, 60, 120, 300, 600, 1200… */
	float RoundScale(float Peak)
	{
		for (const float Step : { 10.f, 30.f, 60.f, 120.f, 300.f, 600.f, 1200.f, 2400.f }) { if (Peak <= Step) { return Step; } }
		return Peak;
	}

	FLinearColor HeatColor(float Alpha)
	{
		return FLinearColor::LerpUsingHSV(Orange, BrightRed, FMath::Clamp(Alpha, 0.f, 1.f));
	}

	/** Chaleur → position de 0 (air ambiant) à 1 (arrêt de sécurité). */
	float HeatAlpha(float Temperature)
	{
		return FMath::Clamp((Temperature - PFBalance::AmbientTemp) / FMath::Max(PFBalance::ShutdownTemp - PFBalance::AmbientTemp, 1.f), 0.f, 1.f);
	}

	FText Degrees(float Value)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		return FText::Format(NSLOCTEXT("ProjetFusion", "DegFmt", "{0} °C"), FText::AsNumber(Value, &Options));
	}

	FText Percent(float Ratio)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		return FText::AsPercent(Ratio, &Options);
	}

	FText Duration(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::RoundToInt(Seconds));
		if (Total >= 3600) { return FText::FromString(FString::Printf(TEXT("%d h %02d min"), Total / 3600, (Total / 60) % 60)); }
		return FText::FromString(FString::Printf(TEXT("%d min %02d s"), Total / 60, Total % 60));
	}

	/** Réservoirs de froid d'un réseau : leur charge est comptée dans Demand, leur débit rendu dans Supply. */
	struct FReservoirTally { int32 Count = 0; float Charge = 0.f; float Release = 0.f; };
	FReservoirTally TallyReservoirs(const UObject* Context, APFHeatSubsystem* Heat, const FPFThermalNetwork* Network)
	{
		FReservoirTally Tally;
		UWorld* World = Context ? Context->GetWorld() : nullptr;
		if (!World || !Heat || !Network) { return Tally; }
		for (TActorIterator<APFColdReservoir> It(World); It; ++It)
		{
			if (Heat->GetNetworkOf(*It) != Network) { continue; }
			++Tally.Count;
			const float Exchange = It->GetLastExchange();
			if (Exchange > 0.f) { Tally.Charge += Exchange; } else { Tally.Release -= Exchange; }
		}
		return Tally;
	}

	/** Câbles en surcharge branchés sur ce réseau (ou sur ce bâtiment) : un câble en surcharge est retiré du réseau
	 *  jusqu'à ce qu'il redescende à 50 % de charge, ce qui coupe les machines par à-coups. */
	struct FCableAlert { int32 Overloaded = 0; float SmallestMax = 0.f; };
	FCableAlert OverloadedCables(const UObject* Context, APFHeatSubsystem* Heat, const FPFThermalNetwork* Network, const AActor* Self)
	{
		FCableAlert Alert;
		UWorld* World = Context ? Context->GetWorld() : nullptr;
		if (!World || !Heat) { return Alert; }
		for (TActorIterator<APFThermalCable> It(World); It; ++It)
		{
			if (!It->IsOverloaded()) { continue; }
			bool bTouches = false;
			for (int32 End = 0; End < 2 && !bTouches; ++End)
			{
				const UPFThermalConnection* Connection = It->GetThermalConnection(End);
				const UFGPipeConnectionComponentBase* Other = Connection ? Connection->GetConnection() : nullptr;
				const AActor* Owner = Other ? Other->GetOwner() : nullptr;
				bTouches = Owner && (Owner == Self || (Network && Heat->GetNetworkOf(Owner) == Network));
			}
			if (!bTouches) { continue; }
			Alert.SmallestMax = Alert.Overloaded == 0 ? It->GetMaxHeatFlow() : FMath::Min(Alert.SmallestMax, It->GetMaxHeatFlow());
			++Alert.Overloaded;
		}
		return Alert;
	}
	FText CableAlertText(const FCableAlert& Alert)
	{
		return FText::Format(NSLOCTEXT("ProjetFusion", "CableOverload", "ATTENTION : {0} câble(s) en surcharge (max {1}) : coupé(s) du réseau jusqu'à refroidissement. Il faut un câble de niveau supérieur."),
			Alert.Overloaded, Degrees(Alert.SmallestMax));
	}

	template <typename T>
	T* SetFill(T* Slot)
	{
		if (Slot) { Slot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
		return Slot;
	}
	template <typename T>
	T* SetAuto(T* Slot)
	{
		if (Slot) { Slot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic)); }
		return Slot;
	}
}

UPFThermalWindow::UPFThermalWindow(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Comme les fenêtres des machines du jeu : souris libre, déplacement bloqué.
	mUseKeyboard = true;
	mUseMouse = true;
	mDesiredHorizontalAlignment = HAlign_Center;
	mDesiredVerticalAlignment = VAlign_Center;
}

AFGBuildableFactory* UPFThermalWindow::GetBuilding() const
{
	return Cast<AFGBuildableFactory>(mInteractObject);
}

bool UPFThermalWindow::IsReservoir() const
{
	return Cast<APFColdReservoir>(GetBuilding()) != nullptr;
}

bool UPFThermalWindow::IsVent() const
{
	return Cast<APFGasVent>(GetBuilding()) != nullptr;
}

bool UPFThermalWindow::IsModule() const
{
	return Cast<APFDrillModule>(GetBuilding()) != nullptr;
}

bool UPFThermalWindow::IsTrap() const
{
	return Cast<APFMagneticTrap>(GetBuilding()) != nullptr;
}

// ------------------------------------------------------------------ Outils de construction
UTextBlock* UPFThermalWindow::Text(const FString& Value, float Size, const TCHAR* Typeface, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Value));
	if (GameFont) { Block->SetFont(FSlateFontInfo(GameFont, Size, FName(Typeface))); }
	else
	{
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
	}
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Block;
}

UBorder* UPFThermalWindow::Panel(const FLinearColor& Color, const FMargin& InPadding, float Radius)
{
	UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	// Les grands panneaux blancs et sombres prennent les cadres « écran » du jeu ; les petites cartes restent arrondies.
	const bool bScreen = Color.Equals(White);
	const bool bFrame = Color.Equals(Dark);
	UTexture2D* Texture = (bScreen || bFrame) ? LoadObject<UTexture2D>(nullptr, bScreen ? ScreenTexturePath : ScreenFrameTexturePath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (Texture)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(64.f, 64.f);
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = FMargin(0.5f);
		Border->SetBrush(Brush);
		Border->SetPadding(FMargin(InPadding.Left + ScreenBezel, InPadding.Top + ScreenBezel, InPadding.Right + ScreenBezel, InPadding.Bottom + ScreenBezel));
	}
	else
	{
		Border->SetBrush(FSlateRoundedBoxBrush(Color, Radius));
		Border->SetPadding(InPadding);
	}
	Border->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	return Border;
}

USizeBox* UPFThermalWindow::Sized(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (Width > 0.f) { Box->SetWidthOverride(Width); }
	if (Height > 0.f) { Box->SetHeightOverride(Height); }
	if (Content) { Box->SetContent(Content); }
	Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	return Box;
}

UWidget* UPFThermalWindow::StatCard(const FString& Label, UTextBlock*& OutValue, UTextBlock** OutSub, const FLinearColor& Background)
{
	UBorder* Card = Panel(Background, FMargin(10.f, 6.f), 6.f);
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Column->AddChildToVerticalBox(Text(Label, 9.f, TEXT("Regular"), TextGrey));
	OutValue = Text(TEXT("-"), 16.f, TEXT("SemiBold"), TextDark);
	Column->AddChildToVerticalBox(OutValue);
	if (OutSub)
	{
		*OutSub = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		(*OutSub)->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(*OutSub);
	}
	Card->SetContent(Column);
	return Card;
}

UHorizontalBox* UPFThermalWindow::SegmentBar(int32 Count, TArray<TObjectPtr<UImage>>& OutSegments)
{
	UHorizontalBox* Bar = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
	OutSegments.Reset();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		UImage* Segment = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Segment->SetColorAndOpacity(TrackGrey);
		SetFill(Bar->AddChildToHorizontalBox(Segment));
		OutSegments.Add(Segment);
	}
	return Bar;
}

// ------------------------------------------------------------------ Mise en page
TSharedRef<SWidget> UPFThermalWindow::RebuildWidget()
{
	BuildLayout();
	return Super::RebuildWidget();
}

void UPFThermalWindow::BuildLayout()
{
	if (!WidgetTree || WidgetTree->RootWidget) { return; }
	GameFont = LoadObject<UObject>(nullptr, FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	bBuiltForReservoir = IsReservoir();
	bBuiltForVent = IsVent();
	bBuiltForModule = IsModule();
	bBuiltForTrap = IsTrap();

	UWidget* Content = bBuiltForTrap ? BuildTrapBody() : bBuiltForModule ? BuildModuleBody()
		: (bBuiltForVent ? BuildVentBody() : (bBuiltForReservoir ? BuildReservoirBody() : BuildCoolerBody()));

	// Fond sombre flouté du jeu derrière le contenu, avec une marge.
	UOverlay* Body = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UWidget* Background = nullptr;
	if (UClass* BackgroundClass = LoadClass<UUserWidget>(nullptr, ContentBackgroundPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Background = WidgetTree->ConstructWidget<UUserWidget>(BackgroundClass, TEXT("PF_ContentBackground"));
	}
	if (!Background)
	{
		UImage* Plain = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Plain->SetColorAndOpacity(FLinearColor(0.004f, 0.004f, 0.004f, 0.89f));
		Background = Plain;
	}
	UOverlaySlot* BackgroundSlot = Body->AddChildToOverlay(Background);
	BackgroundSlot->SetHorizontalAlignment(HAlign_Fill); BackgroundSlot->SetVerticalAlignment(VAlign_Fill);
	Body->AddChildToOverlay(Content)->SetPadding(FMargin(14.f));

	// Cadre des fenêtres du jeu (titre, bouton de fermeture, animation d'ouverture) ; à défaut, un cadre simple.
	UClass* WindowClass = LoadClass<UUserWidget>(nullptr, WindowClassPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (WindowClass)
	{
		GameWindow = WidgetTree->ConstructWidget<UUserWidget>(WindowClass, TEXT("PF_Window"));
	}
	if (GameWindow)
	{
		auto SetBool = [this](const TCHAR* Name, bool bValue)
		{
			if (FBoolProperty* Prop = FindFProperty<FBoolProperty>(GameWindow->GetClass(), Name)) { Prop->SetPropertyValue_InContainer(GameWindow, bValue); }
		};
		SetBool(TEXT("mShowCloseButton"), true);
		SetBool(TEXT("mCanShowInventory"), false);
		SetBool(TEXT("mShowInventory"), false);
		SetBool(TEXT("mCreateInventoryAddonOnConstruction"), false);
		if (AFGBuildableFactory* Building = GetBuilding())
		{
			if (FTextProperty* Prop = FindFProperty<FTextProperty>(GameWindow->GetClass(), TEXT("mTitleText"))) { Prop->SetPropertyValue_InContainer(GameWindow, UPFHeatLibrary::GetMachineDisplayName(Building)); }
		}
		GameWindow->SetContentForSlot(TEXT("WindowBody"), Body);
		if (FMulticastDelegateProperty* OnClose = FindFProperty<FMulticastDelegateProperty>(GameWindow->GetClass(), TEXT("OnClose")))
		{
			FScriptDelegate Delegate;
			Delegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UPFThermalWindow, HandleWindowClose));
			OnClose->AddDelegate(MoveTemp(Delegate), GameWindow);
		}
		WidgetTree->RootWidget = GameWindow;
	}
	else
	{
		UBorder* Frame = Panel(FLinearColor::FromSRGBColor(FColor(46, 48, 51)), FMargin(16.f), 10.f);
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		FallbackTitle = Text(TEXT(""), 16.f, TEXT("SemiBold"), TextLight);
		Column->AddChildToVerticalBox(FallbackTitle)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		Column->AddChildToVerticalBox(Body);
		Frame->SetContent(Column);
		FallbackFrame = Frame;
		WidgetTree->RootWidget = Frame;
	}
}

UWidget* UPFThermalWindow::BuildCoolerBody()
{
	UHorizontalBox* Main = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Main->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// --- Gauche : réseau thermique
	UBorder* Left = Panel(White, FMargin(14.f, 12.f));
	UVerticalBox* LeftCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	LeftCol->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	{
		LeftCol->AddChildToVerticalBox(Text(PF_TR(TEXT("RÉSEAU THERMIQUE"), TEXT("THERMAL NETWORK")), 11.f, TEXT("SemiBold"), TextGrey));
		NetCountText = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		NetCountText->SetAutoWrapText(true);
		LeftCol->AddChildToVerticalBox(NetCountText)->SetPadding(FMargin(0.f, 2.f, 0.f, 8.f));

		UHorizontalBox* Stats = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Value = nullptr;
		SetFill(Stats->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Chaleur"), TEXT("Heat")), Value, nullptr, CardGrey)))->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		NetHeatText = Value; NetHeatText->SetColorAndOpacity(FSlateColor(Red));
		SetFill(Stats->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Froid dispo"), TEXT("Cooling available")), Value, nullptr, CardGrey)))->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		NetCoolingText = Value; NetCoolingText->SetColorAndOpacity(FSlateColor(Blue));
		SetFill(Stats->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Câbles"), TEXT("Cables")), Value, nullptr, CardGrey)));
		NetCablesText = Value; NetCablesText->SetColorAndOpacity(FSlateColor(Orange));
		LeftCol->AddChildToVerticalBox(Stats)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));

		LeftCol->AddChildToVerticalBox(Text(PF_TR(TEXT("Machines reliées"), TEXT("Connected machines")), 9.f, TEXT("Regular"), TextGrey))->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		NoNetworkText = Text(PF_TR(TEXT("Aucun câble thermique branché sur ce bâtiment."), TEXT("No thermal cable connected to this building.")), 10.f, TEXT("Regular"), TextGrey);
		NoNetworkText->SetAutoWrapText(true);
		LeftCol->AddChildToVerticalBox(NoNetworkText);

		MachineRows.Reset();
		for (int32 Index = 0; Index < NumMachineRows; ++Index)
		{
			FPFMachineRow Row;
			UBorder* RowPanel = Panel(RowGrey, FMargin(6.f, 4.f), 5.f);
			UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UBorder* AbbrBox = Panel(AbbrGrey, FMargin(0.f), 5.f);
			Row.Abbr = Text(TEXT(""), 8.f, TEXT("SemiBold"), TextGrey);
			AbbrBox->SetContent(Row.Abbr);
			AbbrBox->SetHorizontalAlignment(HAlign_Center);
			AbbrBox->SetVerticalAlignment(VAlign_Center);
			SetAuto(Line->AddChildToHorizontalBox(Sized(AbbrBox, 28.f, 28.f)))->SetVerticalAlignment(VAlign_Center);

			UVerticalBox* Mid = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UHorizontalBox* NameLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Row.Name = Text(TEXT(""), 10.f, TEXT("SemiBold"), TextDark);
			SetFill(NameLine->AddChildToHorizontalBox(Row.Name));
			Row.Temp = Text(TEXT(""), 10.f, TEXT("SemiBold"), Orange);
			SetAuto(NameLine->AddChildToHorizontalBox(Row.Temp));
			Mid->AddChildToVerticalBox(NameLine);
			Mid->AddChildToVerticalBox(Sized(SegmentBar(NumRowSegments, Row.Segments), 0.f, 5.f))->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
			SetFill(Line->AddChildToHorizontalBox(Mid))->SetPadding(FMargin(8.f, 0.f));

			Row.Efficiency = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
			Row.Efficiency->SetJustification(ETextJustify::Right);
			SetAuto(Line->AddChildToHorizontalBox(Sized(Row.Efficiency, 62.f, 0.f)))->SetVerticalAlignment(VAlign_Center);

			RowPanel->SetContent(Line);
			Row.Root = RowPanel;
			LeftCol->AddChildToVerticalBox(RowPanel)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
			MachineRows.Add(Row);
		}
		MoreMachinesText = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		LeftCol->AddChildToVerticalBox(MoreMachinesText);
	}
	Left->SetContent(LeftCol);
	SetAuto(Main->AddChildToHorizontalBox(Sized(Left, 360.f, 0.f)))->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

	// --- Droite : état, ce radiateur, panneau Overclock du jeu
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Right->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	{
		UHorizontalBox* Top = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		UBorder* Status = Panel(Dark, FMargin(14.f), 8.f);
		UVerticalBox* StatusCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		StatusCol->AddChildToVerticalBox(Text(PF_TR(TEXT("ÉTAT"), TEXT("STATUS")), 11.f, TEXT("SemiBold"), TextDim))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		UHorizontalBox* StateLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		StateDot = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		StateDot->SetColorAndOpacity(Green);
		SetAuto(StateLine->AddChildToHorizontalBox(Sized(StateDot, 10.f, 10.f)))->SetVerticalAlignment(VAlign_Center);
		StateText = Text(TEXT(""), 16.f, TEXT("SemiBold"), TextLight);
		SetFill(StateLine->AddChildToHorizontalBox(StateText))->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		StatusCol->AddChildToVerticalBox(StateLine);
		StateSubText = Text(TEXT(""), 10.f, TEXT("Regular"), TextDim);
		StateSubText->SetAutoWrapText(true);
		StatusCol->AddChildToVerticalBox(StateSubText)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		Status->SetContent(StatusCol);
		SetFill(Top->AddChildToHorizontalBox(Status))->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

		UBorder* This = Panel(White, FMargin(14.f, 12.f));
		UVerticalBox* ThisCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ThisCol->AddChildToVerticalBox(Text(PF_TR(TEXT("CE BÂTIMENT"), TEXT("THIS BUILDING")), 11.f, TEXT("SemiBold"), TextGrey))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		ThisCol->AddChildToVerticalBox(Text(PF_TR(TEXT("Refroidissement donné"), TEXT("Cooling provided")), 9.f, TEXT("Regular"), TextGrey));
		CoolingText = Text(TEXT("-"), 20.f, TEXT("SemiBold"), Blue);
		ThisCol->AddChildToVerticalBox(CoolingText);
		CoolingFormulaText = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		ThisCol->AddChildToVerticalBox(CoolingFormulaText)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		ThisCol->AddChildToVerticalBox(Text(PF_TR(TEXT("Électricité"), TEXT("Power")), 9.f, TEXT("Regular"), TextGrey));
		PowerText = Text(TEXT("-"), 14.f, TEXT("SemiBold"), Orange);
		ThisCol->AddChildToVerticalBox(PowerText)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		ThisCol->AddChildToVerticalBox(Text(PF_TR(TEXT("Part du réseau"), TEXT("Share of the network")), 9.f, TEXT("Regular"), TextGrey));
		{
			UOverlay* Track = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UBorder* TrackBg = Panel(TrackGrey, FMargin(0.f), 4.f);
			UOverlaySlot* BgSlot = Track->AddChildToOverlay(TrackBg);
			BgSlot->SetHorizontalAlignment(HAlign_Fill); BgSlot->SetVerticalAlignment(VAlign_Fill);
			ShareFill = Sized(Panel(Blue, FMargin(0.f), 4.f), 1.f, 8.f);
			UOverlaySlot* FillSlot = Track->AddChildToOverlay(ShareFill);
			FillSlot->SetHorizontalAlignment(HAlign_Left); FillSlot->SetVerticalAlignment(VAlign_Fill);
			ThisCol->AddChildToVerticalBox(Sized(Track, 180.f, 8.f))->SetPadding(FMargin(0.f, 3.f, 0.f, 3.f));
		}
		ShareText = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		ShareText->SetAutoWrapText(true);
		ThisCol->AddChildToVerticalBox(ShareText);
		This->SetContent(ThisCol);
		SetAuto(Top->AddChildToHorizontalBox(Sized(This, 210.f, 0.f)));

		SetAuto(Right->AddChildToVerticalBox(Top))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Panneau Overclock du jeu (avec le panneau 400 % du mod, inséré dedans par le hook).
		if (UClass* OverclockClass = LoadClass<UUserWidget>(nullptr, OverclockClassPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			GameOverclock = WidgetTree->ConstructWidget<UUserWidget>(OverclockClass, TEXT("PF_GameOverclock"));
			if (GameOverclock)
			{
				UVerticalBoxSlot* OcSlot = SetAuto(Right->AddChildToVerticalBox(GameOverclock));
				OcSlot->SetHorizontalAlignment(HAlign_Center);
			}
		}
	}
	SetAuto(Main->AddChildToHorizontalBox(Sized(Right, 560.f, 0.f)));
	return Main;
}

UWidget* UPFThermalWindow::BuildReservoirBody()
{
	UHorizontalBox* Main = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Main->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// --- Gauche : jauge du froid stocké
	UBorder* Left = Panel(Dark, FMargin(16.f), 8.f);
	UVerticalBox* LeftCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	LeftCol->AddChildToVerticalBox(Text(PF_TR(TEXT("FROID STOCKÉ"), TEXT("STORED COOLING")), 11.f, TEXT("SemiBold"), TextDim))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	{
		UOverlay* Tank = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UBorder* Shell = Panel(DarkTrack, FMargin(0.f), 12.f);
		UOverlaySlot* ShellSlot = Tank->AddChildToOverlay(Shell);
		ShellSlot->SetHorizontalAlignment(HAlign_Fill); ShellSlot->SetVerticalAlignment(VAlign_Fill);
		TankFill = Sized(Panel(LightBlue, FMargin(0.f), 10.f), 0.f, 1.f);
		UOverlaySlot* FillSlot = Tank->AddChildToOverlay(TankFill);
		FillSlot->SetHorizontalAlignment(HAlign_Fill); FillSlot->SetVerticalAlignment(VAlign_Bottom);
		FillSlot->SetPadding(FMargin(4.f));
		for (int32 Mark = 1; Mark <= 3; ++Mark)   // repères à 25, 50, 75 %
		{
			UImage* Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Line->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.18f));
			UOverlaySlot* LineSlot = Tank->AddChildToOverlay(Sized(Line, 0.f, 2.f));
			LineSlot->SetHorizontalAlignment(HAlign_Fill); LineSlot->SetVerticalAlignment(VAlign_Top);
			LineSlot->SetPadding(FMargin(8.f, TankHeight * (1.f - Mark * 0.25f), 8.f, 0.f));
		}
		UVerticalBoxSlot* TankSlot = LeftCol->AddChildToVerticalBox(Sized(Tank, 100.f, TankHeight));
		TankSlot->SetHorizontalAlignment(HAlign_Center);
		TankSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}
	TankPercentText = Text(TEXT("-"), 22.f, TEXT("SemiBold"), LightBlue);
	LeftCol->AddChildToVerticalBox(TankPercentText)->SetHorizontalAlignment(HAlign_Center);
	TankStoredText = Text(TEXT(""), 9.f, TEXT("Regular"), TextDim);
	LeftCol->AddChildToVerticalBox(TankStoredText)->SetHorizontalAlignment(HAlign_Center);
	Left->SetContent(LeftCol);
	SetAuto(Main->AddChildToHorizontalBox(Sized(Left, 190.f, 0.f)))->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

	// --- Droite
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	{
		UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Value = nullptr;
		UTextBlock* Sub = nullptr;
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("État"), TEXT("Status")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		ResStateText = Value; ResStateSub = Sub;
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Échange"), TEXT("Exchange")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		ResExchangeText = Value;
		Sub->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ResMaxRate", "max. {0} dans un sens ou l'autre"), Degrees(PFBalance::ColdReservoirMaxRate)));
		UBorder* TimeCard = Panel(White, FMargin(10.f, 6.f), 6.f);
		UVerticalBox* TimeCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ResTimeLabel = Text(PF_TR(TEXT("Plein dans"), TEXT("Full in")), 9.f, TEXT("Regular"), TextGrey);
		TimeCol->AddChildToVerticalBox(ResTimeLabel);
		ResTimeText = Text(TEXT("-"), 16.f, TEXT("SemiBold"), Orange);
		TimeCol->AddChildToVerticalBox(ResTimeText);
		TimeCol->AddChildToVerticalBox(Text(PF_TR(TEXT("au rythme actuel"), TEXT("at the current rate")), 9.f, TEXT("Regular"), TextGrey));
		TimeCard->SetContent(TimeCol);
		SetFill(Cards->AddChildToHorizontalBox(TimeCard));
		Right->AddChildToVerticalBox(Cards)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Graphique des échanges
		UBorder* Graph = Panel(White, FMargin(14.f, 10.f));
		UVerticalBox* GraphCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBox* GraphHead = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		SetFill(GraphHead->AddChildToHorizontalBox(Text(PF_TR(TEXT("ÉCHANGES DES 2 DERNIÈRES MINUTES"), TEXT("EXCHANGES, LAST 2 MINUTES")), 11.f, TEXT("SemiBold"), TextGrey)));
		SetAuto(GraphHead->AddChildToHorizontalBox(Text(PF_TR(TEXT("bleu : charge · orange : rend du froid"), TEXT("blue: charging · orange: giving cooling back")), 9.f, TEXT("Regular"), TextGrey)))->SetVerticalAlignment(VAlign_Center);
		GraphCol->AddChildToVerticalBox(GraphHead)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		UHorizontalBox* Bars = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ExchangeBars.Reset();
		for (int32 Index = 0; Index < NumExchangeBars; ++Index)
		{
			FPFExchangeBar Bar;
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			// moitié haute : charge, collée à la ligne du milieu
			UVerticalBox* UpHalf = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			SetFill(UpHalf->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())));
			Bar.Up = Sized(Panel(Blue, FMargin(0.f), 2.f), 0.f, 0.01f);
			SetAuto(UpHalf->AddChildToVerticalBox(Bar.Up));
			Column->AddChildToVerticalBox(Sized(UpHalf, 0.f, BarHalfHeight));
			UImage* Axis = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Axis->SetColorAndOpacity(AbbrGrey);
			Column->AddChildToVerticalBox(Sized(Axis, 0.f, 1.f));
			// moitié basse : décharge
			UVerticalBox* DownHalf = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Bar.Down = Sized(Panel(Orange, FMargin(0.f), 2.f), 0.f, 0.01f);
			SetAuto(DownHalf->AddChildToVerticalBox(Bar.Down));
			SetFill(DownHalf->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())));
			Column->AddChildToVerticalBox(Sized(DownHalf, 0.f, BarHalfHeight));
			SetFill(Bars->AddChildToHorizontalBox(Column))->SetPadding(FMargin(1.5f, 0.f));
			ExchangeBars.Add(Bar);
		}
		GraphCol->AddChildToVerticalBox(Bars);
		UHorizontalBox* Axis = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		SetFill(Axis->AddChildToHorizontalBox(Text(TEXT("−2 min"), 9.f, TEXT("Regular"), TextGrey)));
		SetAuto(Axis->AddChildToHorizontalBox(Text(PF_TR(TEXT("maintenant"), TEXT("now")), 9.f, TEXT("Regular"), TextGrey)));
		GraphCol->AddChildToVerticalBox(Axis)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		Graph->SetContent(GraphCol);
		Right->AddChildToVerticalBox(Graph)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Résumé du réseau
		UBorder* Summary = Panel(White, FMargin(14.f, 8.f));
		UHorizontalBox* SumRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto SumCell = [&](const TCHAR* Label, TObjectPtr<UTextBlock>& Out, const FLinearColor& Color)
		{
			UVerticalBox* Cell = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Cell->AddChildToVerticalBox(Text(Label, 9.f, TEXT("Regular"), TextGrey));
			Out = Text(TEXT("-"), 14.f, TEXT("SemiBold"), Color);
			Cell->AddChildToVerticalBox(Out);
			SetFill(SumRow->AddChildToHorizontalBox(Cell));
		};
		SumCell(PF_TR(TEXT("Machines reliées"), TEXT("Connected machines")), ResMachinesText, TextDark);
		SumCell(PF_TR(TEXT("Chaleur des machines"), TEXT("Heat from machines")), ResHeatText, Red);
		SumCell(PF_TR(TEXT("Froid des refroidisseurs"), TEXT("Cooling from coolers")), ResCoolingText, Blue);
		SumCell(PF_TR(TEXT("Réservoirs du réseau"), TEXT("Reservoirs on the network")), ResReservoirsText, TextDark);
		Summary->SetContent(SumRow);
		Right->AddChildToVerticalBox(Summary);
	}
	SetAuto(Main->AddChildToHorizontalBox(Sized(Right, 560.f, 0.f)));
	return Main;
}

// ------------------------------------------------------------------ Vie de la fenêtre
void UPFThermalWindow::NativeConstruct()
{
	Super::NativeConstruct();
	AFGBuildableFactory* Building = GetBuilding();
	const FText Title = Building ? UPFHeatLibrary::GetMachineDisplayName(Building) : FText::FromString(TEXT("Projet Fusion"));
	if (GameWindow)
	{
		if (FTextProperty* Prop = FindFProperty<FTextProperty>(GameWindow->GetClass(), TEXT("mTitleText"))) { Prop->SetPropertyValue_InContainer(GameWindow, Title); }
		// Le cadre recopie son titre à sa construction, qui a lieu avant la nôtre : on passe par sa fonction SetTitle.
		if (UFunction* SetTitleFunc = GameWindow->FindFunction(TEXT("SetTitle")))
		{
			if (SetTitleFunc->ParmsSize == sizeof(FText))
			{
				struct { FText NewTitle; } Params{ Title };
				GameWindow->ProcessEvent(SetTitleFunc, &Params);
			}
		}
	}
	if (FallbackTitle) { FallbackTitle->SetText(Title); }

	// Le panneau Overclock du jeu a besoin de sa machine (fonction Blueprint SetBuildableFactory).
	if (GameOverclock && Building)
	{
		if (UFunction* SetFactory = GameOverclock->FindFunction(TEXT("SetBuildableFactory")))
		{
			if (SetFactory->ParmsSize == sizeof(AFGBuildableFactory*))
			{
				struct { AFGBuildableFactory* Factory; } Params{ Building };
				GameOverclock->ProcessEvent(SetFactory, &Params);
			}
		}
		if (!Building->GetCanChangePotential()) { GameOverclock->SetVisibility(ESlateVisibility::Collapsed); }
	}
	ExchangeHistory.Reset();
	RefreshTimer = 0.f;
	SampleTimer = 0.f;
}

void UPFThermalWindow::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer > 0.f) { return; }
	RefreshTimer = 0.25f;
	if (bBuiltForTrap) { RefreshTrap(); }
	else if (bBuiltForModule) { RefreshModule(); }
	else if (bBuiltForVent) { RefreshVent(); }
	else if (bBuiltForReservoir) { RefreshReservoir(); }
	else { RefreshCooler(); }
}

void UPFThermalWindow::HandleWindowClose()
{
	OnEscapePressed();
}

// ------------------------------------------------------------------ Mise à jour : radiateur / refroidisseur
void UPFThermalWindow::RefreshCooler()
{
	AFGBuildableFactory* Building = GetBuilding();
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(this);
	if (!IsValid(Building) || !Heat) { return; }
	const FPFThermalNetwork* Network = Heat->GetNetworkOf(Building);

	// Réseau
	TArray<AFGBuildableFactory*> Machines;
	if (Network)
	{
		for (const TWeakObjectPtr<AFGBuildableFactory>& Machine : Network->Machines) { if (Machine.IsValid()) { Machines.Add(Machine.Get()); } }
		Machines.Sort([Heat](const AFGBuildableFactory& A, const AFGBuildableFactory& B) { return Heat->GetHeat(&A).Temperature > Heat->GetHeat(&B).Temperature; });
		const FReservoirTally Tally = TallyReservoirs(this, Heat, Network);
		FText Count = FText::Format(NSLOCTEXT("ProjetFusion", "NetCount", "{0} machine(s) · {1} refroidisseur(s)"), Machines.Num(), Network->Coolers.Num());
		if (Tally.Count > 0)
		{
			const FText ResState = Tally.Charge > 0.5f ? FText::Format(NSLOCTEXT("ProjetFusion", "NetResCharge", "en charge, +{0}"), Degrees(Tally.Charge))
				: (Tally.Release > 0.5f ? FText::Format(NSLOCTEXT("ProjetFusion", "NetResGive", "rendent {0}"), Degrees(Tally.Release)) : NSLOCTEXT("ProjetFusion", "NetResIdle", "au repos"));
			Count = FText::Format(NSLOCTEXT("ProjetFusion", "NetCountRes", "{0} · {1} réservoir(s) {2}"), Count, Tally.Count, ResState);
		}
		NetCountText->SetText(Count);
		NetHeatText->SetText(Degrees(FMath::Max(0.f, Network->Demand - Tally.Charge)));
		NetCoolingText->SetText(Degrees(FMath::Max(0.f, Network->Supply - Tally.Release)));
		NetCablesText->SetText(FText::AsNumber(Network->CableCount));
	}
	else
	{
		NetCountText->SetText(FText::GetEmpty());
		NetHeatText->SetText(FText::FromString(TEXT("-")));
		NetCoolingText->SetText(FText::FromString(TEXT("-")));
		NetCablesText->SetText(FText::FromString(TEXT("0")));
	}
	const FCableAlert Alert = OverloadedCables(this, Heat, Network, Building);
	NoNetworkText->SetColorAndOpacity(FSlateColor(Alert.Overloaded > 0 ? BrightRed : TextGrey));
	if (Alert.Overloaded > 0)
	{
		NoNetworkText->SetText(CableAlertText(Alert));
		NoNetworkText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else if (!Network)
	{
		NoNetworkText->SetText(NSLOCTEXT("ProjetFusion", "NoCable", "Aucun câble thermique branché sur ce bâtiment."));
		NoNetworkText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else if (Machines.Num() == 0)
	{
		NoNetworkText->SetText(NSLOCTEXT("ProjetFusion", "NoMachine", "Aucune machine reliée à ce réseau."));
		NoNetworkText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		NoNetworkText->SetVisibility(ESlateVisibility::Collapsed);
	}

	for (int32 Index = 0; Index < MachineRows.Num(); ++Index)
	{
		FPFMachineRow& Row = MachineRows[Index];
		if (!Machines.IsValidIndex(Index))
		{
			Row.Root->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		AFGBuildableFactory* Machine = Machines[Index];
		const FPFMachineHeat State = Heat->GetHeat(Machine);
		const FText Name = UPFHeatLibrary::GetMachineDisplayName(Machine);
		Row.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Row.Name->SetText(Name);
		Row.Abbr->SetText(FText::FromString(Name.ToString().Left(3).ToUpper()));
		const float Alpha = HeatAlpha(State.Temperature);
		Row.Temp->SetText(Degrees(State.Temperature));
		Row.Temp->SetColorAndOpacity(FSlateColor(HeatColor(Alpha)));
		const int32 Lit = FMath::RoundToInt(Alpha * NumRowSegments);
		for (int32 Seg = 0; Seg < Row.Segments.Num(); ++Seg)
		{
			Row.Segments[Seg]->SetColorAndOpacity(Seg < Lit ? HeatColor((Seg + 0.5f) / NumRowSegments) : TrackGrey);
		}
		Row.Efficiency->SetText(State.bShutdown ? NSLOCTEXT("ProjetFusion", "RowShutdown", "ARRÊT")
			: (State.SpeedMultiplier >= 0.995f ? FText::FromString(TEXT("100 %"))
			: FText::Format(NSLOCTEXT("ProjetFusion", "RowEff", "rend. {0}"), Percent(State.SpeedMultiplier))));
		Row.Efficiency->SetColorAndOpacity(FSlateColor(State.bShutdown ? BrightRed : TextGrey));
	}
	const int32 Hidden = Machines.Num() - MachineRows.Num();
	MoreMachinesText->SetText(Hidden > 0 ? FText::Format(NSLOCTEXT("ProjetFusion", "MoreRows", "… et {0} autre(s)"), Hidden) : FText::GetEmpty());

	// Ce bâtiment
	const bool bPaused = Building->IsProductionPaused();
	const UFGPowerInfoComponent* Power = Building->GetPowerInfo();
	const bool bPowered = Building->HasPower() && (!Power || (Power->IsConnected() && Power->HasPower()));
	const float Capacity = Heat->GetDisplayedCoolerCapacity(Building);
	if (bPaused)
	{
		StateText->SetText(NSLOCTEXT("ProjetFusion", "StPaused", "En pause"));
		StateDot->SetColorAndOpacity(Orange);
	}
	else if (!bPowered)
	{
		StateText->SetText(NSLOCTEXT("ProjetFusion", "StNoPower", "Sans courant"));
		StateDot->SetColorAndOpacity(Red);
	}
	else
	{
		StateText->SetText(NSLOCTEXT("ProjetFusion", "StRunning", "En marche"));
		StateDot->SetColorAndOpacity(Green);
	}
	if (const APFRadiator* Radiator = Cast<APFRadiator>(Building))
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		StateSubText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "FanSpeed2", "Thermostat : {1} · ventilateur {0}°/s"), FText::AsNumber(Radiator->GetFanSpeed(), &Options), Percent(PFGetThermostat(Building))));
	}
	else
	{
		StateSubText->SetText(Network ? FText::Format(NSLOCTEXT("ProjetFusion", "Thermostat", "Thermostat : {0}"), Percent(PFGetThermostat(Building))) : NSLOCTEXT("ProjetFusion", "StNoNet", "Branchez un câble thermique sur son port."));
	}

	CoolingText->SetText(Degrees(Capacity));
	const float Potential = Building->GetCurrentPotential();
	if (Potential > KINDA_SMALL_NUMBER && Capacity > KINDA_SMALL_NUMBER)
	{
		CoolingFormulaText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "CoolFormula", "{0} × {1}"), Degrees(Capacity / Potential), Percent(Potential)));
	}
	else
	{
		CoolingFormulaText->SetText(bPowered ? FText::GetEmpty() : NSLOCTEXT("ProjetFusion", "CoolNoPower", "rien sans courant"));
	}
	if (Power)
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 1;
		PowerText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "PowerFmt", "{0} MW"), FText::AsNumber(Power->GetActualConsumption(), &Options)));
	}
	else
	{
		PowerText->SetText(NSLOCTEXT("ProjetFusion", "NoPowerNeeded", "aucune"));
	}
	const float CoolersSupply = Network ? FMath::Max(0.f, Network->Supply - TallyReservoirs(this, Heat, Network).Release) : 0.f;
	const float Share = CoolersSupply > KINDA_SMALL_NUMBER ? FMath::Clamp(Capacity / CoolersSupply, 0.f, 1.f) : 0.f;
	ShareFill->SetWidthOverride(FMath::Max(1.f, 180.f * Share));
	ShareText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ShareFmt", "{0} du refroidissement du réseau"), Percent(Share)));
}

// ------------------------------------------------------------------ Mise à jour : réservoir
void UPFThermalWindow::RefreshReservoir()
{
	APFColdReservoir* Reservoir = Cast<APFColdReservoir>(GetBuilding());
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(this);
	if (!IsValid(Reservoir)) { return; }

	const float Fill = FMath::Clamp(Reservoir->GetFillRatio(), 0.f, 1.f);
	const float Stored = Reservoir->GetStoredCold();
	const float Exchange = Reservoir->GetLastExchange();
	TankFill->SetHeightOverride(FMath::Max(1.f, (TankHeight - 8.f) * Fill));
	TankPercentText->SetText(Percent(Fill));
	FNumberFormattingOptions Options;
	Options.MaximumFractionalDigits = 0;
	TankStoredText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "StoredFmt", "{0} / {1} °C·s"), FText::AsNumber(Stored, &Options), FText::AsNumber(PFBalance::ColdReservoirCapacity, &Options)));

	if (Exchange > 0.5f)
	{
		ResStateText->SetText(NSLOCTEXT("ProjetFusion", "ResCharging", "En charge"));
		ResStateText->SetColorAndOpacity(FSlateColor(Blue));
		ResStateSub->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ResChargingSub2", "froid dont les machines n'ont pas besoin (elles restent sous {0})"), Degrees(PFBalance::ColdReservoirMachineTarget)));
		ResExchangeText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ExPlus", "+{0}"), Degrees(Exchange)));
		ResExchangeText->SetColorAndOpacity(FSlateColor(Blue));
		ResTimeLabel->SetText(NSLOCTEXT("ProjetFusion", "FullIn", "Plein dans"));
		ResTimeText->SetText(Duration((PFBalance::ColdReservoirCapacity - Stored) / Exchange));
	}
	else if (Exchange < -0.5f)
	{
		ResStateText->SetText(NSLOCTEXT("ProjetFusion", "ResGiving", "Rend du froid"));
		ResStateText->SetColorAndOpacity(FSlateColor(Orange));
		ResStateSub->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ResGivingSub2", "pour garder les machines sous {0}"), Degrees(PFBalance::ColdReservoirMachineTarget)));
		ResExchangeText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ExMinus", "−{0}"), Degrees(-Exchange)));
		ResExchangeText->SetColorAndOpacity(FSlateColor(Orange));
		ResTimeLabel->SetText(NSLOCTEXT("ProjetFusion", "EmptyIn", "Vide dans"));
		ResTimeText->SetText(Duration(Stored / -Exchange));
	}
	else
	{
		ResStateText->SetText(NSLOCTEXT("ProjetFusion", "ResIdle", "Au repos"));
		ResStateText->SetColorAndOpacity(FSlateColor(TextDark));
		ResStateSub->SetText(Fill >= 0.999f ? NSLOCTEXT("ProjetFusion", "ResFull", "plein") : NSLOCTEXT("ProjetFusion", "ResBalanced", "réseau à l'équilibre"));
		ResExchangeText->SetText(Degrees(0.f));
		ResExchangeText->SetColorAndOpacity(FSlateColor(TextDark));
		ResTimeLabel->SetText(NSLOCTEXT("ProjetFusion", "Stable", "Stable"));
		ResTimeText->SetText(FText::FromString(TEXT("-")));
	}

	// Graphique : historique tenu par le réservoir lui-même (moyennes sur 5 s), + l'échange actuel en dernière barre.
	ExchangeHistory = Reservoir->GetExchangeHistory();
	ExchangeHistory.Add(Exchange);
	if (ExchangeHistory.Num() > NumExchangeBars) { ExchangeHistory.RemoveAt(0, ExchangeHistory.Num() - NumExchangeBars); }
	const int32 Offset = NumExchangeBars - ExchangeHistory.Num();
	for (int32 Index = 0; Index < ExchangeBars.Num(); ++Index)
	{
		const int32 Sample = Index - Offset;
		const float Value = ExchangeHistory.IsValidIndex(Sample) ? ExchangeHistory[Sample] : 0.f;
		const float Ratio = FMath::Clamp(FMath::Abs(Value) / FMath::Max(PFBalance::ColdReservoirMaxRate, 1.f), 0.f, 1.f);
		ExchangeBars[Index].Up->SetHeightOverride(Value > 0.f ? FMath::Max(0.01f, BarHalfHeight * Ratio) : 0.01f);
		ExchangeBars[Index].Down->SetHeightOverride(Value < 0.f ? FMath::Max(0.01f, BarHalfHeight * Ratio) : 0.01f);
	}

	// Réseau
	const FPFThermalNetwork* Network = Heat ? Heat->GetNetworkOf(Reservoir) : nullptr;
	if (Network)
	{
		const FReservoirTally Tally = TallyReservoirs(this, Heat, Network);
		ResMachinesText->SetText(FText::AsNumber(Network->Machines.Num()));
		ResHeatText->SetText(Degrees(FMath::Max(0.f, Network->Demand - Tally.Charge)));
		ResCoolingText->SetText(Degrees(FMath::Max(0.f, Network->Supply - Tally.Release)));
		ResReservoirsText->SetText(FText::AsNumber(FMath::Max(Tally.Count, 1)));
		// Au repos : dire pourquoi. Le réservoir ne se charge qu'avec le froid EN TROP des refroidisseurs (les machines passent d'abord).
		if (FMath::Abs(Exchange) <= 0.5f)
		{
			const float MachineHeat = FMath::Max(0.f, Network->Demand - Tally.Charge);
			if (MachineHeat > 0.5f && Stored <= 1.f)
			{
				ResStateText->SetText(NSLOCTEXT("ProjetFusion", "ResEmpty", "Vide"));
				ResStateSub->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ResEmptySub2", "les machines ont besoin de tout le froid pour rester sous {0}"), Degrees(PFBalance::ColdReservoirMachineTarget)));
				ResTimeLabel->SetText(NSLOCTEXT("ProjetFusion", "FillLabel", "Se remplit quand"));
				ResTimeText->SetText(NSLOCTEXT("ProjetFusion", "FillWhen2", "il y a plus de froid"));
			}
		}
	}
	else
	{
		ResMachinesText->SetText(FText::FromString(TEXT("0")));
		ResHeatText->SetText(FText::FromString(TEXT("-")));
		ResCoolingText->SetText(FText::FromString(TEXT("-")));
		ResReservoirsText->SetText(FText::FromString(TEXT("-")));
		ResStateSub->SetText(NSLOCTEXT("ProjetFusion", "ResNoNet", "aucun câble thermique branché"));
	}
	const FCableAlert Alert = OverloadedCables(this, Heat, Network, Reservoir);
	ResStateSub->SetColorAndOpacity(FSlateColor(Alert.Overloaded > 0 ? BrightRed : TextGrey));
	if (Alert.Overloaded > 0) { ResStateSub->SetText(CableAlertText(Alert)); }
}

// ------------------------------------------------------------------ Cheminée de dégazage
UWidget* UPFThermalWindow::BuildVentBody()
{
	UHorizontalBox* Main = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Main->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// --- Gauche : jauge du débit relâché (part du débit maximal)
	UBorder* Left = Panel(Dark, FMargin(16.f), 8.f);
	UVerticalBox* LeftCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	LeftCol->AddChildToVerticalBox(Text(PF_TR(TEXT("DÉBIT RELÂCHÉ"), TEXT("RELEASED FLOW")), 11.f, TEXT("SemiBold"), TextDim))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	{
		UOverlay* Gauge = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UBorder* Shell = Panel(DarkTrack, FMargin(0.f), 12.f);
		UOverlaySlot* ShellSlot = Gauge->AddChildToOverlay(Shell);
		ShellSlot->SetHorizontalAlignment(HAlign_Fill); ShellSlot->SetVerticalAlignment(VAlign_Fill);
		FlowFill = Sized(Panel(Orange, FMargin(0.f), 10.f), 0.f, 1.f);
		UOverlaySlot* FillSlot = Gauge->AddChildToOverlay(FlowFill);
		FillSlot->SetHorizontalAlignment(HAlign_Fill); FillSlot->SetVerticalAlignment(VAlign_Bottom);
		FillSlot->SetPadding(FMargin(4.f));
		for (int32 Mark = 1; Mark <= 3; ++Mark)   // repères à 25, 50, 75 %
		{
			UImage* Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Line->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.18f));
			UOverlaySlot* LineSlot = Gauge->AddChildToOverlay(Sized(Line, 0.f, 2.f));
			LineSlot->SetHorizontalAlignment(HAlign_Fill); LineSlot->SetVerticalAlignment(VAlign_Top);
			LineSlot->SetPadding(FMargin(8.f, TankHeight * (1.f - Mark * 0.25f), 8.f, 0.f));
		}
		UVerticalBoxSlot* GaugeSlot = LeftCol->AddChildToVerticalBox(Sized(Gauge, 100.f, TankHeight));
		GaugeSlot->SetHorizontalAlignment(HAlign_Center);
		GaugeSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}
	FlowPercentText = Text(TEXT("-"), 22.f, TEXT("SemiBold"), Orange);
	LeftCol->AddChildToVerticalBox(FlowPercentText)->SetHorizontalAlignment(HAlign_Center);
	FlowValueText = Text(TEXT(""), 9.f, TEXT("Regular"), TextDim);
	LeftCol->AddChildToVerticalBox(FlowValueText)->SetHorizontalAlignment(HAlign_Center);
	Left->SetContent(LeftCol);
	SetAuto(Main->AddChildToHorizontalBox(Sized(Left, 190.f, 0.f)))->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

	// --- Droite
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	{
		UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Value = nullptr;
		UTextBlock* Sub = nullptr;
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("État"), TEXT("Status")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		VentStateText = Value; VentStateSub = Sub;
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Gaz relâchés"), TEXT("Released gases")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		VentGasText = Value; VentGasSub = Sub;
		VentGasText->SetAutoWrapText(true);
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Électricité"), TEXT("Power")), Value, &Sub, White)));
		VentPowerText = Value; VentPowerSub = Sub;
		VentPowerText->SetColorAndOpacity(FSlateColor(Orange));
		Right->AddChildToVerticalBox(Cards)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Graphique du débit
		UBorder* Graph = Panel(White, FMargin(14.f, 10.f));
		UVerticalBox* GraphCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBox* GraphHead = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		SetFill(GraphHead->AddChildToHorizontalBox(Text(PF_TR(TEXT("DÉBIT DES 2 DERNIÈRES MINUTES"), TEXT("FLOW, LAST 2 MINUTES")), 11.f, TEXT("SemiBold"), TextGrey)));
		FlowScaleText = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		SetAuto(GraphHead->AddChildToHorizontalBox(FlowScaleText))->SetVerticalAlignment(VAlign_Center);
		GraphCol->AddChildToVerticalBox(GraphHead)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

		UHorizontalBox* Bars = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FlowBars.Reset();
		for (int32 Index = 0; Index < APFGasVent::FlowHistoryLength; ++Index)
		{
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			SetFill(Column->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())));
			USizeBox* Bar = Sized(Panel(Orange, FMargin(0.f), 2.f), 0.f, 0.01f);
			SetAuto(Column->AddChildToVerticalBox(Bar));
			SetFill(Bars->AddChildToHorizontalBox(Sized(Column, 0.f, FlowGraphHeight)))->SetPadding(FMargin(1.5f, 0.f));
			FlowBars.Add(Bar);
		}
		GraphCol->AddChildToVerticalBox(Bars);
		UImage* Base = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Base->SetColorAndOpacity(AbbrGrey);
		GraphCol->AddChildToVerticalBox(Sized(Base, 0.f, 1.f));
		UHorizontalBox* Axis = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		SetFill(Axis->AddChildToHorizontalBox(Text(TEXT("−2 min"), 9.f, TEXT("Regular"), TextGrey)));
		SetAuto(Axis->AddChildToHorizontalBox(Text(PF_TR(TEXT("maintenant"), TEXT("now")), 9.f, TEXT("Regular"), TextGrey)));
		GraphCol->AddChildToVerticalBox(Axis)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		Graph->SetContent(GraphCol);
		Right->AddChildToVerticalBox(Graph)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Ports de tuyau
		UBorder* Ports = Panel(White, FMargin(14.f, 8.f));
		UVerticalBox* PortsCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		PortsCol->AddChildToVerticalBox(Text(PF_TR(TEXT("PORTS DE TUYAU"), TEXT("PIPE PORTS")), 11.f, TEXT("SemiBold"), TextGrey))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		UHorizontalBox* PortRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		PortNames.Reset(); PortStates.Reset(); PortDots.Reset(); PortCells.Reset();
		const APFGasVent* Vent = Cast<APFGasVent>(GetBuilding());
		const int32 NumPorts = FMath::Clamp(Vent ? Vent->GetPipeInputs().Num() : 2, 1, MaxPortCells);
		for (int32 Index = 0; Index < NumPorts; ++Index)
		{
			UBorder* Cell = Panel(RowGrey, FMargin(8.f, 5.f), 5.f);
			UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UImage* Dot = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Dot->SetColorAndOpacity(TrackGrey);
			SetAuto(Line->AddChildToHorizontalBox(Sized(Dot, 10.f, 10.f)))->SetVerticalAlignment(VAlign_Center);
			UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock* Name = Text(FString::Printf(TEXT("Port %d"), Index + 1), 10.f, TEXT("SemiBold"), TextDark);
			Words->AddChildToVerticalBox(Name);
			UTextBlock* State = Text(TEXT("-"), 9.f, TEXT("Regular"), TextGrey);
			State->SetAutoWrapText(true);
			Words->AddChildToVerticalBox(State);
			SetFill(Line->AddChildToHorizontalBox(Words))->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
			Cell->SetContent(Line);
			SetFill(PortRow->AddChildToHorizontalBox(Cell))->SetPadding(FMargin(0.f, 0.f, Index + 1 < NumPorts ? 8.f : 0.f, 0.f));
			PortNames.Add(Name); PortStates.Add(State); PortDots.Add(Dot); PortCells.Add(Cell);
		}
		PortsCol->AddChildToVerticalBox(PortRow);
		Ports->SetContent(PortsCol);
		Right->AddChildToVerticalBox(Ports);
	}
	SetAuto(Main->AddChildToHorizontalBox(Sized(Right, 560.f, 0.f)));
	return Main;
}

void UPFThermalWindow::RefreshVent()
{
	APFGasVent* Vent = Cast<APFGasVent>(GetBuilding());
	if (!IsValid(Vent)) { return; }

	const float MaxFlow = FMath::Max(Vent->GetMaxVentPerMinute(), 1.f);
	const float Flow = FMath::Max(0.f, Vent->GetVentedPerMinute());
	const float Ratio = FMath::Clamp(Flow / MaxFlow, 0.f, 1.f);
	FlowFill->SetHeightOverride(FMath::Max(1.f, (TankHeight - 8.f) * Ratio));
	FlowPercentText->SetText(Percent(Ratio));
	FlowValueText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "VentFlowOf", "{0} / {1}"), CubicPerMinute(Flow), CubicPerMinute(MaxFlow)));

	// Ports : ce qui arrive par chaque tuyau (les liquides sont refusés et restent dans le tuyau).
	int32 Connected = 0, GasPorts = 0, LiquidPorts = 0;
	const TArray<TObjectPtr<UFGPipeConnectionComponent>>& Inputs = Vent->GetPipeInputs();
	for (int32 Index = 0; Index < PortCells.Num(); ++Index)
	{
		const UFGPipeConnectionComponent* Connection = Inputs.IsValidIndex(Index) ? Inputs[Index].Get() : nullptr;
		FText State;
		FLinearColor DotColor = TrackGrey, TextColor = TextGrey;
		if (!Connection || !Connection->IsConnected())
		{
			State = NSLOCTEXT("ProjetFusion", "PortFree", "rien de branché");
		}
		else
		{
			++Connected;
			const TSubclassOf<UFGItemDescriptor> Fluid = Connection->GetFluidDescriptor();
			if (!Fluid)
			{
				State = NSLOCTEXT("ProjetFusion", "PortEmpty", "tuyau branché, vide");
				DotColor = AbbrGrey;
			}
			else if (UFGItemDescriptor::GetForm(Fluid) != EResourceForm::RF_GAS)
			{
				++LiquidPorts;
				State = FText::Format(NSLOCTEXT("ProjetFusion", "PortLiquid", "{0} : liquide refusé, il reste dans le tuyau"), UFGItemDescriptor::GetItemName(Fluid));
				DotColor = BrightRed; TextColor = BrightRed;
			}
			else
			{
				++GasPorts;
				State = UFGItemDescriptor::GetItemName(Fluid);
				DotColor = Flow > 0.01f ? Green : Orange;
				TextColor = TextDark;
			}
		}
		PortStates[Index]->SetText(State);
		PortStates[Index]->SetColorAndOpacity(FSlateColor(TextColor));
		PortDots[Index]->SetColorAndOpacity(DotColor);
	}

	// État
	const bool bPaused = Vent->IsProductionPaused();
	const UFGPowerInfoComponent* Power = Vent->GetPowerInfo();
	const bool bPowered = Vent->HasPower() && (!Power || (Power->IsConnected() && Power->HasPower()));
	if (bPaused)
	{
		VentStateText->SetText(NSLOCTEXT("ProjetFusion", "VentPaused", "En pause"));
		VentStateText->SetColorAndOpacity(FSlateColor(Orange));
		VentStateSub->SetText(NSLOCTEXT("ProjetFusion", "VentPausedSub", "ne relâche rien"));
	}
	else if (!bPowered)
	{
		VentStateText->SetText(NSLOCTEXT("ProjetFusion", "VentNoPower", "Sans courant"));
		VentStateText->SetColorAndOpacity(FSlateColor(Red));
		VentStateSub->SetText(NSLOCTEXT("ProjetFusion", "VentNoPowerSub", "ne relâche rien sans électricité"));
	}
	else if (Flow > 0.01f)
	{
		VentStateText->SetText(NSLOCTEXT("ProjetFusion", "VentRunning", "Relâche du gaz"));
		VentStateText->SetColorAndOpacity(FSlateColor(Green));
		VentStateSub->SetText(Flow >= MaxFlow * 0.98f ? NSLOCTEXT("ProjetFusion", "VentFull", "au maximum : le surplus attend dans le tuyau")
			: NSLOCTEXT("ProjetFusion", "VentRunningSub", "dans l'atmosphère"));
	}
	else
	{
		VentStateText->SetText(NSLOCTEXT("ProjetFusion", "VentIdle", "En attente"));
		VentStateText->SetColorAndOpacity(FSlateColor(TextDark));
		VentStateSub->SetText(Connected == 0 ? NSLOCTEXT("ProjetFusion", "VentNoPipe", "aucun tuyau branché")
			: (LiquidPorts > 0 && GasPorts == 0 ? NSLOCTEXT("ProjetFusion", "VentOnlyLiquid", "seulement du liquide : refusé")
			: NSLOCTEXT("ProjetFusion", "VentNoGas", "aucun gaz n'arrive")));
	}
	VentStateSub->SetColorAndOpacity(FSlateColor(LiquidPorts > 0 && Flow <= 0.01f ? BrightRed : TextGrey));

	// Gaz relâchés
	VentGasText->SetText(Vent->GetVentedGasNames());
	VentGasText->SetColorAndOpacity(FSlateColor(Flow > 0.01f ? TextDark : TextGrey));
	VentGasSub->SetText(LiquidPorts > 0 ? FText::Format(NSLOCTEXT("ProjetFusion", "VentLiquidPorts", "{0} port(s) avec du liquide (refusé)"), LiquidPorts)
		: NSLOCTEXT("ProjetFusion", "VentGasSub", "tout gaz ; les liquides sont refusés"));
	VentGasSub->SetColorAndOpacity(FSlateColor(LiquidPorts > 0 ? BrightRed : TextGrey));

	// Électricité
	FNumberFormattingOptions PowerOptions;
	PowerOptions.MaximumFractionalDigits = 1;
	VentPowerText->SetText(Power ? FText::Format(NSLOCTEXT("ProjetFusion", "PowerFmt", "{0} MW"), FText::AsNumber(Power->GetActualConsumption(), &PowerOptions))
		: NSLOCTEXT("ProjetFusion", "NoPowerNeeded", "aucune"));
	VentPowerSub->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "VentPowerSub", "max. {0}"), CubicPerMinute(MaxFlow)));

	// Graphique : historique tenu par la cheminée (moyennes sur 5 s) ; la dernière barre = débit actuel.
	TArray<float> History = Vent->GetFlowHistory();
	History.Add(Flow);
	if (History.Num() > FlowBars.Num()) { History.RemoveAt(0, History.Num() - FlowBars.Num()); }
	float Peak = 0.f;
	for (const float Sample : History) { Peak = FMath::Max(Peak, Sample); }
	const float Scale = FlowScale(Peak);
	FlowScaleText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "VentScale", "haut du graphique : {0}"), CubicPerMinute(Scale)));
	const int32 Offset = FlowBars.Num() - History.Num();
	for (int32 Index = 0; Index < FlowBars.Num(); ++Index)
	{
		const int32 Sample = Index - Offset;
		const float Value = History.IsValidIndex(Sample) ? History[Sample] : 0.f;
		const float BarRatio = FMath::Clamp(Value / Scale, 0.f, 1.f);
		FlowBars[Index]->SetHeightOverride(Value > 0.01f ? FMath::Max(2.f, FlowGraphHeight * BarRatio) : 0.01f);
	}
}

// ------------------------------------------------------------------ Modules de foreuse / d'extracteur
UWidget* UPFThermalWindow::BuildModuleBody()
{
	const APFDrillModule* Module = Cast<APFDrillModule>(GetBuilding());
	const bool bFluid = Module && Module->IsFluidModule();
	UHorizontalBox* Main = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Main->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// --- Gauche : réserve de sortie du module (si elle est pleine, le surplus est perdu)
	UBorder* Left = Panel(Dark, FMargin(16.f), 8.f);
	UVerticalBox* LeftCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	LeftCol->AddChildToVerticalBox(Text(PF_TR(TEXT("RÉSERVE DE SORTIE"), TEXT("OUTPUT BUFFER")), 11.f, TEXT("SemiBold"), TextDim))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	{
		UOverlay* Gauge = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UBorder* Shell = Panel(DarkTrack, FMargin(0.f), 12.f);
		UOverlaySlot* ShellSlot = Gauge->AddChildToOverlay(Shell);
		ShellSlot->SetHorizontalAlignment(HAlign_Fill); ShellSlot->SetVerticalAlignment(VAlign_Fill);
		ModFill = Sized(Panel(bFluid ? LightBlue : Orange, FMargin(0.f), 10.f), 0.f, 1.f);
		UOverlaySlot* FillSlot = Gauge->AddChildToOverlay(ModFill);
		FillSlot->SetHorizontalAlignment(HAlign_Fill); FillSlot->SetVerticalAlignment(VAlign_Bottom);
		FillSlot->SetPadding(FMargin(4.f));
		for (int32 Mark = 1; Mark <= 3; ++Mark)   // repères à 25, 50, 75 %
		{
			UImage* Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Line->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.18f));
			UOverlaySlot* LineSlot = Gauge->AddChildToOverlay(Sized(Line, 0.f, 2.f));
			LineSlot->SetHorizontalAlignment(HAlign_Fill); LineSlot->SetVerticalAlignment(VAlign_Top);
			LineSlot->SetPadding(FMargin(8.f, TankHeight * (1.f - Mark * 0.25f), 8.f, 0.f));
		}
		UVerticalBoxSlot* GaugeSlot = LeftCol->AddChildToVerticalBox(Sized(Gauge, 100.f, TankHeight));
		GaugeSlot->SetHorizontalAlignment(HAlign_Center);
		GaugeSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	}
	ModFillPercent = Text(TEXT("-"), 22.f, TEXT("SemiBold"), bFluid ? LightBlue : Orange);
	LeftCol->AddChildToVerticalBox(ModFillPercent)->SetHorizontalAlignment(HAlign_Center);
	ModFillValue = Text(TEXT(""), 9.f, TEXT("Regular"), TextDim);
	LeftCol->AddChildToVerticalBox(ModFillValue)->SetHorizontalAlignment(HAlign_Center);
	ModFillSub = Text(TEXT(""), 9.f, TEXT("Regular"), TextDim);
	ModFillSub->SetAutoWrapText(true);
	ModFillSub->SetJustification(ETextJustify::Center);
	LeftCol->AddChildToVerticalBox(ModFillSub)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	Left->SetContent(LeftCol);
	SetAuto(Main->AddChildToHorizontalBox(Sized(Left, 190.f, 0.f)))->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

	// --- Droite
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	{
		UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Value = nullptr;
		UTextBlock* Sub = nullptr;
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("État"), TEXT("Status")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		ModStateText = Value; ModStateSub = Sub;
		SetFill(Cards->AddChildToHorizontalBox(StatCard(bFluid ? PF_TR(TEXT("Extracteur rattaché"), TEXT("Attached extractor")) : PF_TR(TEXT("Foreuse rattachée"), TEXT("Attached miner")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		ModMinerText = Value; ModMinerSub = Sub;
		ModMinerText->SetAutoWrapText(true);
		SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Électricité"), TEXT("Power")), Value, &Sub, White)));
		ModPowerText = Value; ModPowerSub = Sub;
		ModPowerText->SetColorAndOpacity(FSlateColor(Orange));
		Right->AddChildToVerticalBox(Cards)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Production : surplus et sous-produit, barres à l'échelle de l'extraction de la foreuse.
		UBorder* Prod = Panel(White, FMargin(14.f, 10.f));
		UVerticalBox* ProdCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		ProdCol->AddChildToVerticalBox(Text(PF_TR(TEXT("PRODUCTION DU MODULE"), TEXT("MODULE PRODUCTION")), 11.f, TEXT("SemiBold"), TextGrey))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		auto ProdRow = [&](TObjectPtr<UTextBlock>& OutLabel, TObjectPtr<UTextBlock>& OutValue, TObjectPtr<USizeBox>& OutBar, const FLinearColor& Color) -> UWidget*
		{
			UBorder* RowPanel = Panel(RowGrey, FMargin(8.f, 5.f), 5.f);
			UVerticalBox* RowCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			OutLabel = Text(TEXT("-"), 10.f, TEXT("SemiBold"), TextDark);
			SetFill(Line->AddChildToHorizontalBox(OutLabel));
			OutValue = Text(TEXT("-"), 10.f, TEXT("SemiBold"), Color);
			SetAuto(Line->AddChildToHorizontalBox(OutValue));
			RowCol->AddChildToVerticalBox(Line);
			UOverlay* Track = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UBorder* TrackBg = Panel(TrackGrey, FMargin(0.f), 3.f);
			UOverlaySlot* BgSlot = Track->AddChildToOverlay(TrackBg);
			BgSlot->SetHorizontalAlignment(HAlign_Fill); BgSlot->SetVerticalAlignment(VAlign_Fill);
			OutBar = Sized(Panel(Color, FMargin(0.f), 3.f), 1.f, 6.f);
			UOverlaySlot* FillSlot = Track->AddChildToOverlay(OutBar);
			FillSlot->SetHorizontalAlignment(HAlign_Left); FillSlot->SetVerticalAlignment(VAlign_Fill);
			RowCol->AddChildToVerticalBox(Sized(Track, 0.f, 6.f))->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
			RowPanel->SetContent(RowCol);
			return RowPanel;
		};
		ProdCol->AddChildToVerticalBox(ProdRow(ModSurplusLabel, ModSurplusValue, ModSurplusBar, bFluid ? Blue : Orange))->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
		ModByproductRow = ProdRow(ModByproductLabel, ModByproductValue, ModByproductBar, Blue);
		ProdCol->AddChildToVerticalBox(ModByproductRow);
		if (bFluid) { ModByproductRow->SetVisibility(ESlateVisibility::Collapsed); }
		ProdCol->AddChildToVerticalBox(Text(PF_TR(TEXT("barres : part de l'extraction de la foreuse"), TEXT("bars: share of the miner's extraction")), 9.f, TEXT("Regular"), TextGrey))->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		Prod->SetContent(ProdCol);
		Right->AddChildToVerticalBox(Prod)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Graphique du surplus
		UBorder* Graph = Panel(White, FMargin(14.f, 10.f));
		UVerticalBox* GraphCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBox* GraphHead = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		SetFill(GraphHead->AddChildToHorizontalBox(Text(PF_TR(TEXT("SURPLUS DES 2 DERNIÈRES MINUTES"), TEXT("SURPLUS, LAST 2 MINUTES")), 11.f, TEXT("SemiBold"), TextGrey)));
		ModScaleText = Text(TEXT(""), 9.f, TEXT("Regular"), TextGrey);
		SetAuto(GraphHead->AddChildToHorizontalBox(ModScaleText))->SetVerticalAlignment(VAlign_Center);
		GraphCol->AddChildToVerticalBox(GraphHead)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		UHorizontalBox* Bars = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ModBars.Reset();
		for (int32 Index = 0; Index < APFDrillModule::HistoryLength; ++Index)
		{
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			SetFill(Column->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())));
			USizeBox* Bar = Sized(Panel(bFluid ? Blue : Orange, FMargin(0.f), 2.f), 0.f, 0.01f);
			SetAuto(Column->AddChildToVerticalBox(Bar));
			SetFill(Bars->AddChildToHorizontalBox(Sized(Column, 0.f, 80.f)))->SetPadding(FMargin(1.5f, 0.f));
			ModBars.Add(Bar);
		}
		GraphCol->AddChildToVerticalBox(Bars);
		UImage* Base = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Base->SetColorAndOpacity(AbbrGrey);
		GraphCol->AddChildToVerticalBox(Sized(Base, 0.f, 1.f));
		UHorizontalBox* Axis = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		SetFill(Axis->AddChildToHorizontalBox(Text(TEXT("−2 min"), 9.f, TEXT("Regular"), TextGrey)));
		SetAuto(Axis->AddChildToHorizontalBox(Text(PF_TR(TEXT("maintenant"), TEXT("now")), 9.f, TEXT("Regular"), TextGrey)));
		GraphCol->AddChildToVerticalBox(Axis)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		Graph->SetContent(GraphCol);
		Right->AddChildToVerticalBox(Graph)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

		// Sorties : tapis puis tuyaux du module.
		UBorder* Outs = Panel(White, FMargin(14.f, 8.f));
		UVerticalBox* OutsCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		OutsCol->AddChildToVerticalBox(Text(PF_TR(TEXT("SORTIES"), TEXT("OUTPUTS")), 11.f, TEXT("SemiBold"), TextGrey))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		UHorizontalBox* OutRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ModOutStates.Reset(); ModOutDots.Reset();
		TArray<FString> Names;
		if (Module)
		{
			for (int32 Index = 0; Index < Module->GetBeltOutputs().Num(); ++Index) { Names.Add(PF_PRINTF(TEXT("Tapis %d"), TEXT("Belt %d"), Index + 1)); }
			for (int32 Index = 0; Index < Module->GetPipeOutputs().Num(); ++Index) { Names.Add(PF_PRINTF(TEXT("Tuyau %d"), TEXT("Pipe %d"), Index + 1)); }
		}
		if (Names.Num() > MaxPortCells) { Names.SetNum(MaxPortCells); }
		if (Names.Num() == 0) { OutsCol->AddChildToVerticalBox(Text(PF_TR(TEXT("Aucune sortie dans le Blueprint."), TEXT("No output in the Blueprint.")), 10.f, TEXT("Regular"), BrightRed)); }
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			UBorder* Cell = Panel(RowGrey, FMargin(8.f, 5.f), 5.f);
			UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UImage* Dot = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Dot->SetColorAndOpacity(TrackGrey);
			SetAuto(Line->AddChildToHorizontalBox(Sized(Dot, 10.f, 10.f)))->SetVerticalAlignment(VAlign_Center);
			UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Words->AddChildToVerticalBox(Text(Names[Index], 10.f, TEXT("SemiBold"), TextDark));
			UTextBlock* State = Text(TEXT("-"), 9.f, TEXT("Regular"), TextGrey);
			State->SetAutoWrapText(true);
			Words->AddChildToVerticalBox(State);
			SetFill(Line->AddChildToHorizontalBox(Words))->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
			Cell->SetContent(Line);
			SetFill(OutRow->AddChildToHorizontalBox(Cell))->SetPadding(FMargin(0.f, 0.f, Index + 1 < Names.Num() ? 8.f : 0.f, 0.f));
			ModOutStates.Add(State); ModOutDots.Add(Dot);
		}
		OutsCol->AddChildToVerticalBox(OutRow);
		Outs->SetContent(OutsCol);
		Right->AddChildToVerticalBox(Outs);
	}
	SetAuto(Main->AddChildToHorizontalBox(Sized(Right, 560.f, 0.f)));
	return Main;
}

void UPFThermalWindow::RefreshModule()
{
	APFDrillModule* Module = Cast<APFDrillModule>(GetBuilding());
	if (!IsValid(Module)) { return; }
	const bool bFluid = Module->IsFluidModule();
	AFGBuildableResourceExtractor* Miner = Module->GetLinkedMiner();
	const bool bLaser = Miner && (APFDrillModule::IsLaserDrill(Miner) || APFDrillModule::IsLaserPump(Miner));
	const float MinerRate = Module->GetMinerPerMinute();
	const float Overflow = Module->GetOverflowPerMinute();
	const float Byproduct = Module->GetByproductPerMinute();
	const TSubclassOf<UFGItemDescriptor> ByproductItem = Module->GetCurrentByproduct();
	const bool bByproductGas = ByproductItem && UFGItemDescriptor::GetForm(ByproductItem) == EResourceForm::RF_GAS;

	// Ressource extraite par la foreuse
	TSubclassOf<UFGResourceDescriptor> Resource = nullptr;
	if (Miner)
	{
		const TScriptInterface<IFGExtractableResourceInterface> Extractable = Miner->GetExtractableResource();
		if (Extractable.GetInterface()) { Resource = Extractable->GetResourceClass(); }
	}
	const FText ResourceName = Resource ? UFGItemDescriptor::GetItemName(Resource) : NSLOCTEXT("ProjetFusion", "ModOre", "minerai");

	// Réserve
	const float Fill = FMath::Clamp(Module->GetBufferFill(), 0.f, 1.f);
	ModFill->SetHeightOverride(FMath::Max(1.f, (TankHeight - 8.f) * Fill));
	ModFillPercent->SetText(Percent(Fill));
	FNumberFormattingOptions Options;
	Options.MaximumFractionalDigits = 0;
	ModFillValue->SetText(Module->GetBufferCapacity() > 0.f
		? FText::Format(bFluid ? NSLOCTEXT("ProjetFusion", "ModBufM3", "{0} / {1} m³") : NSLOCTEXT("ProjetFusion", "ModBufItems", "{0} / {1} objets"),
			FText::AsNumber(Module->GetBufferAmount(), &Options), FText::AsNumber(Module->GetBufferCapacity(), &Options))
		: NSLOCTEXT("ProjetFusion", "ModBufEmpty", "vide"));
	const bool bFull = Fill >= 0.95f;
	ModFillSub->SetText(bFull ? NSLOCTEXT("ProjetFusion", "ModBufFull", "pleine : branchez ou videz les sorties, le surplus est perdu")
		: NSLOCTEXT("ProjetFusion", "ModBufOk", "se vide par les sorties"));
	ModFillSub->SetColorAndOpacity(FSlateColor(bFull ? BrightRed : TextDim));

	// État
	if (!Miner)
	{
		ModStateText->SetText(NSLOCTEXT("ProjetFusion", "ModNotLinked", "Pas rattaché"));
		ModStateText->SetColorAndOpacity(FSlateColor(Red));
		ModStateSub->SetText(Module->GetLinkHint());
	}
	else if (!Module->IsMinerProducing())
	{
		ModStateText->SetText(bFluid ? NSLOCTEXT("ProjetFusion", "ModPumpIdle", "Extracteur arrêté") : NSLOCTEXT("ProjetFusion", "ModMinerIdle", "Foreuse arrêtée"));
		ModStateText->SetColorAndOpacity(FSlateColor(Orange));
		ModStateSub->SetText(NSLOCTEXT("ProjetFusion", "ModIdleSub", "le module attend qu'elle produise"));
	}
	else
	{
		ModStateText->SetText(NSLOCTEXT("ProjetFusion", "ModRunning", "En marche"));
		ModStateText->SetColorAndOpacity(FSlateColor(Green));
		ModStateSub->SetText(Overflow > 0.01f ? NSLOCTEXT("ProjetFusion", "ModRunOverflow", "la foreuse sature : son surplus passe ici")
			: (bLaser ? NSLOCTEXT("ProjetFusion", "ModRunLaser", "sorties en plus pour la foreuse laser") : NSLOCTEXT("ProjetFusion", "ModRunSub", "suit la foreuse")));
	}
	ModStateSub->SetColorAndOpacity(FSlateColor(TextGrey));

	// Foreuse rattachée
	if (Miner)
	{
		ModMinerText->SetText(UPFHeatLibrary::GetMachineDisplayName(Miner));
		ModMinerText->SetColorAndOpacity(FSlateColor(TextDark));
		FText Sub = FText::Format(NSLOCTEXT("ProjetFusion", "ModMinerSub", "{0} · {1}"), ResourceName, PerMinute(MinerRate, bFluid));
		if (bLaser)
		{
			FPFLaserInfo Info;
			if (APFSpaceSubsystem::GetLaserInfo(Miner, Info))
			{
				Sub = FText::Format(NSLOCTEXT("ProjetFusion", "ModMinerLaser", "{0}\n{1} sortie(s) dont {2} par ce module"), Sub, Info.Outputs, Module->GetExtraOutputs());
			}
			else
			{
				Sub = FText::Format(NSLOCTEXT("ProjetFusion", "ModMinerLaser2", "{0}\n+{1} sortie(s) par ce module"), Sub, Module->GetExtraOutputs());
			}
		}
		ModMinerSub->SetText(Sub);
	}
	else
	{
		ModMinerText->SetText(NSLOCTEXT("ProjetFusion", "ModNoMiner", "aucune"));
		ModMinerText->SetColorAndOpacity(FSlateColor(TextGrey));
		ModMinerSub->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ModRadius", "cherche à moins de {0} m"), FText::AsNumber(FMath::RoundToInt(PFBalance::DrillModuleLinkRadius / 100.f))));
	}

	// Électricité : le module n'a pas de prise, elle s'ajoute à la foreuse.
	FNumberFormattingOptions PowerOptions;
	PowerOptions.MaximumFractionalDigits = 0;
	ModPowerText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ModPower", "+{0} MW"), FText::AsNumber(Module->GetModulePowerMW(), &PowerOptions)));
	ModPowerText->SetColorAndOpacity(FSlateColor(Miner ? Orange : TextGrey));
	ModPowerSub->SetText(Miner ? NSLOCTEXT("ProjetFusion", "ModPowerSub", "pris sur le câble de la foreuse (pas de prise)")
		: NSLOCTEXT("ProjetFusion", "ModPowerNone", "rien tant qu'il n'est pas rattaché"));

	// Production
	ModSurplusLabel->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ModSurplus", "Surplus de {0}"), ResourceName));
	ModSurplusValue->SetText(PerMinute(Overflow, bFluid));
	ModSurplusBar->SetWidthOverride(FMath::Max(1.f, 520.f * FMath::Clamp(MinerRate > 0.01f ? Overflow / MinerRate : 0.f, 0.f, 1.f)));
	if (!bFluid)
	{
		ModByproductLabel->SetText(ByproductItem ? FText::Format(NSLOCTEXT("ProjetFusion", "ModByp", "Sous-produit : {0} ({1})"), UFGItemDescriptor::GetItemName(ByproductItem),
				bByproductGas ? NSLOCTEXT("ProjetFusion", "ModByPipe", "par le tuyau") : NSLOCTEXT("ProjetFusion", "ModByBelt", "par le tapis"))
			: NSLOCTEXT("ProjetFusion", "ModNoByp", "Sous-produit : aucun pour cette ressource"));
		ModByproductValue->SetText(ByproductItem ? PerMinute(Byproduct, bByproductGas) : FText::FromString(TEXT("-")));
		ModByproductBar->SetWidthOverride(FMath::Max(1.f, 520.f * FMath::Clamp(MinerRate > 0.01f ? Byproduct / MinerRate : 0.f, 0.f, 1.f)));
	}

	// Graphique du surplus ; la dernière barre = débit actuel.
	TArray<float> History = Module->GetOverflowHistory();
	History.Add(Overflow);
	if (History.Num() > ModBars.Num()) { History.RemoveAt(0, History.Num() - ModBars.Num()); }
	float Peak = 0.f;
	for (const float Sample : History) { Peak = FMath::Max(Peak, Sample); }
	const float Scale = RoundScale(FMath::Max(Peak, 1.f));
	ModScaleText->SetText(FText::Format(NSLOCTEXT("ProjetFusion", "ModScale", "haut du graphique : {0}"), PerMinute(Scale, bFluid)));
	const int32 Offset = ModBars.Num() - History.Num();
	for (int32 Index = 0; Index < ModBars.Num(); ++Index)
	{
		const int32 Sample = Index - Offset;
		const float Value = History.IsValidIndex(Sample) ? History[Sample] : 0.f;
		ModBars[Index]->SetHeightOverride(Value > 0.01f ? FMath::Max(2.f, 80.f * FMath::Clamp(Value / Scale, 0.f, 1.f)) : 0.01f);
	}

	// Sorties (dans l'ordre de la construction : tapis puis tuyaux)
	int32 Cell = 0;
	for (const UFGFactoryConnectionComponent* Belt : Module->GetBeltOutputs())
	{
		if (!ModOutStates.IsValidIndex(Cell)) { break; }
		const bool bConnected = Belt && Belt->IsConnected();
		ModOutStates[Cell]->SetText(bConnected ? NSLOCTEXT("ProjetFusion", "OutBelt", "tapis branché") : NSLOCTEXT("ProjetFusion", "OutFree", "rien de branché"));
		ModOutStates[Cell]->SetColorAndOpacity(FSlateColor(bConnected ? TextDark : (bFull ? BrightRed : TextGrey)));
		ModOutDots[Cell]->SetColorAndOpacity(bConnected ? Green : (bFull ? BrightRed : TrackGrey));
		++Cell;
	}
	for (const UFGPipeConnectionComponent* Pipe : Module->GetPipeOutputs())
	{
		if (!ModOutStates.IsValidIndex(Cell)) { break; }
		FText State;
		FLinearColor DotColor = TrackGrey, TextColor = TextGrey;
		if (!Pipe || !Pipe->IsConnected())
		{
			State = NSLOCTEXT("ProjetFusion", "OutFree", "rien de branché");
			if (bFull || (bByproductGas && Byproduct > 0.01f)) { DotColor = BrightRed; TextColor = BrightRed; }
		}
		else if (const TSubclassOf<UFGItemDescriptor> Fluid = Pipe->GetFluidDescriptor())
		{
			State = UFGItemDescriptor::GetItemName(Fluid);
			DotColor = Green; TextColor = TextDark;
		}
		else
		{
			State = NSLOCTEXT("ProjetFusion", "OutPipeEmpty", "tuyau branché, vide");
			DotColor = AbbrGrey;
		}
		ModOutStates[Cell]->SetText(State);
		ModOutStates[Cell]->SetColorAndOpacity(FSlateColor(TextColor));
		ModOutDots[Cell]->SetColorAndOpacity(DotColor);
		++Cell;
	}
}

// ------------------------------------------------------------------ Piège magnétique (25/12)
UWidget* UPFThermalWindow::BuildTrapBody()
{
	UHorizontalBox* Main = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Main->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// --- Gauche : antimatière stockée
	UBorder* Left = Panel(Dark, FMargin(16.f), 8.f);
	UVerticalBox* LeftCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	LeftCol->AddChildToVerticalBox(Text(PF_TR(TEXT("ANTIMATIÈRE"), TEXT("ANTIMATTER")), 11.f, TEXT("SemiBold"), TextDim))->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	UOverlay* Gauge = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UOverlaySlot* ShellSlot = Gauge->AddChildToOverlay(Panel(DarkTrack, FMargin(0.f), 12.f));
	ShellSlot->SetHorizontalAlignment(HAlign_Fill); ShellSlot->SetVerticalAlignment(VAlign_Fill);
	TrapFill = Sized(Panel(TrapViolet, FMargin(0.f), 10.f), 0.f, 1.f);
	UOverlaySlot* FillSlot = Gauge->AddChildToOverlay(TrapFill);
	FillSlot->SetHorizontalAlignment(HAlign_Fill); FillSlot->SetVerticalAlignment(VAlign_Bottom);
	FillSlot->SetPadding(FMargin(4.f));
	for (int32 Mark = 1; Mark <= 4; ++Mark)   // un repère toutes les 10 antimatières
	{
		UImage* Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Line->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.18f));
		UOverlaySlot* LineSlot = Gauge->AddChildToOverlay(Sized(Line, 0.f, 2.f));
		LineSlot->SetHorizontalAlignment(HAlign_Fill); LineSlot->SetVerticalAlignment(VAlign_Top);
		LineSlot->SetPadding(FMargin(8.f, TrapGaugeHeight * (1.f - Mark * 0.2f), 8.f, 0.f));
	}
	UVerticalBoxSlot* GaugeSlot = LeftCol->AddChildToVerticalBox(Sized(Gauge, 90.f, TrapGaugeHeight));
	GaugeSlot->SetHorizontalAlignment(HAlign_Center);
	GaugeSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
	TrapCount = Text(TEXT("-"), 22.f, TEXT("SemiBold"), TrapViolet);
	LeftCol->AddChildToVerticalBox(TrapCount)->SetHorizontalAlignment(HAlign_Center);
	TrapCountSub = Text(TEXT(""), 9.f, TEXT("Regular"), TextDim);
	TrapCountSub->SetAutoWrapText(true);
	TrapCountSub->SetJustification(ETextJustify::Center);
	LeftCol->AddChildToVerticalBox(TrapCountSub)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	Left->SetContent(LeftCol);
	SetAuto(Main->AddChildToHorizontalBox(Sized(Left, 170.f, 0.f)))->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));

	// --- Droite : état, accumulateur, électricité
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* Value = nullptr;
	UTextBlock* Sub = nullptr;
	SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Confinement"), TEXT("Containment")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	TrapStateText = Value; TrapStateSub = Sub;
	SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Accumulateur"), TEXT("Accumulator")), Value, &Sub, White)))->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	TrapAccuText = Value; TrapAccuSub = Sub;
	SetFill(Cards->AddChildToHorizontalBox(StatCard(PF_TR(TEXT("Électricité"), TEXT("Power")), Value, &Sub, White)));
	TrapPowerText = Value; TrapPowerSub = Sub;
	Right->AddChildToVerticalBox(Cards)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

	// Prochaine antimatière : progression de l'accumulateur
	UBorder* Next = Panel(White, FMargin(14.f, 10.f));
	UVerticalBox* NextCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* NextHead = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	SetFill(NextHead->AddChildToHorizontalBox(Text(PF_TR(TEXT("PROCHAINE ANTIMATIÈRE"), TEXT("NEXT ANTIMATTER")), 11.f, TEXT("SemiBold"), TextGrey)));
	TrapNextText = Text(TEXT("-"), 10.f, TEXT("SemiBold"), TextDark);
	SetAuto(NextHead->AddChildToHorizontalBox(TrapNextText));
	NextCol->AddChildToVerticalBox(NextHead)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	UOverlay* Track = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	UOverlaySlot* TrackSlot = Track->AddChildToOverlay(Panel(TrackGrey, FMargin(0.f), 3.f));
	TrackSlot->SetHorizontalAlignment(HAlign_Fill); TrackSlot->SetVerticalAlignment(VAlign_Fill);
	TrapNextBar = Sized(Panel(TrapViolet, FMargin(0.f), 3.f), 1.f, 8.f);
	UOverlaySlot* BarSlot = Track->AddChildToOverlay(TrapNextBar);
	BarSlot->SetHorizontalAlignment(HAlign_Left); BarSlot->SetVerticalAlignment(VAlign_Fill);
	NextCol->AddChildToVerticalBox(Sized(Track, TrapBarWidth, 8.f));
	Next->SetContent(NextCol);
	Right->AddChildToVerticalBox(Next)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));

	// Sortie
	UBorder* Out = Panel(White, FMargin(14.f, 10.f));
	UVerticalBox* OutCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	OutCol->AddChildToVerticalBox(Text(PF_TR(TEXT("SORTIE DU PIÈGE"), TEXT("TRAP OUTPUT")), 11.f, TEXT("SemiBold"), TextGrey))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	UHorizontalBox* OutLine = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TrapOutDot = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	SetAuto(OutLine->AddChildToHorizontalBox(Sized(TrapOutDot, 10.f, 10.f)))->SetVerticalAlignment(VAlign_Center);
	TrapOutText = Text(TEXT("-"), 10.f, TEXT("SemiBold"), TextDark);
	TrapOutText->SetAutoWrapText(true);
	SetFill(OutLine->AddChildToHorizontalBox(TrapOutText))->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	OutCol->AddChildToVerticalBox(OutLine);
	UTextBlock* Note = Text(PF_TR(TEXT("L'antimatière ne sort que par ici, sur un convoyeur magnétique. Les tapis de l'accumulateur lui sont fermés."),
		TEXT("Antimatter only leaves through here, on a magnetic conveyor. The accumulator's own belts are closed to it.")), 9.f, TEXT("Regular"), TextGrey);
	Note->SetAutoWrapText(true);
	OutCol->AddChildToVerticalBox(Note)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	Out->SetContent(OutCol);
	Right->AddChildToVerticalBox(Out);
	SetAuto(Main->AddChildToHorizontalBox(Sized(Right, 540.f, 0.f)));
	return Main;
}

void UPFThermalWindow::RefreshTrap()
{
	const APFMagneticTrap* Trap = Cast<APFMagneticTrap>(GetBuilding());
	if (!IsValid(Trap) || !TrapFill) { return; }
	auto Set = [](UTextBlock* Block, const FString& Value, const FLinearColor& Color)
	{
		Block->SetText(FText::FromString(Value));
		Block->SetColorAndOpacity(FSlateColor(Color));
	};

	// Contenu
	const int32 Stored = Trap->GetStoredAntimatter();
	const int32 Capacity = FMath::Max(1, Trap->GetTrapCapacity());
	const bool bFull = Stored >= Capacity;
	const bool bPowered = Trap->IsTrapPowered();
	TrapFill->SetHeightOverride(FMath::Max(1.f, (TrapGaugeHeight - 8.f) * FMath::Clamp(static_cast<float>(Stored) / Capacity, 0.f, 1.f)));
	Set(TrapCount, FString::Printf(TEXT("%d / %d"), Stored, Capacity), TrapViolet);
	Set(TrapCountSub, bFull ? PF_TR(TEXT("plein : l'accumulateur garde la suite"), TEXT("full: the accumulator keeps the rest"))
		: (Stored > 0 ? PF_TR(TEXT("stockée dans le piège"), TEXT("held in the trap")) : PF_TR(TEXT("vide"), TEXT("empty"))), bFull ? Orange : TextDim);

	// Confinement
	if (bPowered)
	{
		Set(TrapStateText, PF_TR(TEXT("Stable"), TEXT("Stable")), Green);
		Set(TrapStateSub, Stored > 0 ? PF_TR(TEXT("une coupure de courant = explosion"), TEXT("a power cut = explosion")) : PF_TR(TEXT("prêt à recevoir"), TEXT("ready to receive")), Stored > 0 ? Red : TextGrey);
	}
	else
	{
		Set(TrapStateText, PF_TR(TEXT("Coupé"), TEXT("Off")), BrightRed);
		Set(TrapStateSub, Stored > 0 ? PF_TR(TEXT("EXPLOSION IMMINENTE"), TEXT("EXPLOSION IMMINENT")) : PF_TR(TEXT("n'aspire rien sans courant"), TEXT("draws nothing without power")), Stored > 0 ? BrightRed : TextGrey);
	}

	// Accumulateur
	const AFGBuildableManufacturer* Accumulator = Trap->GetLinkedAccumulator();
	const bool bMakes = APFMagneticTrap::MakesAntimatter(Accumulator);
	const bool bProducing = Accumulator && bMakes && Accumulator->IsProducing();
	if (!Accumulator)
	{
		Set(TrapAccuText, PF_TR(TEXT("Aucun"), TEXT("None")), BrightRed);
		Set(TrapAccuSub, PF_TR(TEXT("à poser contre un accumulateur"), TEXT("must stand against an accumulator")), TextGrey);
	}
	else if (!bMakes)
	{
		Set(TrapAccuText, PF_TR(TEXT("Rattaché"), TEXT("Attached")), TextDark);
		Set(TrapAccuSub, PF_TR(TEXT("réglé sur une autre recette"), TEXT("set to another recipe")), TextGrey);
	}
	else
	{
		Set(TrapAccuText, bProducing ? PF_TR(TEXT("En marche"), TEXT("Running")) : PF_TR(TEXT("À l'arrêt"), TEXT("Idle")), bProducing ? Green : Orange);
		Set(TrapAccuSub, bProducing ? PF_TR(TEXT("fabrique de l'antimatière"), TEXT("making antimatter")) : PF_TR(TEXT("ingrédients ou courant manquants, ou plein"), TEXT("missing inputs or power, or full")), TextGrey);
	}

	// Électricité
	const UFGPowerInfoComponent* Info = Trap->GetPowerInfo();
	Set(TrapPowerText, FString::Printf(TEXT("%d MW"), Info ? FMath::RoundToInt(Info->GetTargetConsumption()) : 0), bPowered ? Orange : BrightRed);
	Set(TrapPowerSub, bPowered ? PF_TR(TEXT("en permanence, par le câble de l'accumulateur"), TEXT("at all times, through the accumulator's cable"))
		: PF_TR(TEXT("câble de l'accumulateur sans courant"), TEXT("no power on the accumulator's cable")), bPowered ? TextGrey : Red);

	// Prochaine antimatière
	const float Progress = bMakes ? FMath::Clamp(Accumulator->GetProductionProgress(), 0.f, 1.f) : 0.f;
	TrapNextBar->SetWidthOverride(FMath::Max(1.f, TrapBarWidth * Progress));
	if (bProducing)
	{
		TrapNextText->SetText(FText::Format(FText::FromString(PF_TR(TEXT("dans {0}"), TEXT("in {0}"))), Duration((1.f - Progress) * Accumulator->GetProductionCycleTime())));
	}
	else { TrapNextText->SetText(FText::FromString(bMakes ? PF_TR(TEXT("en attente"), TEXT("waiting")) : TEXT("-"))); }

	// Sortie : le pire cas l'emporte s'il y en a plusieurs.
	TInlineComponentArray<UFGFactoryConnectionComponent*> Belts(Trap);
	int32 Connected = 0;
	bool bUnsafe = false;
	for (const UFGFactoryConnectionComponent* Belt : Belts)
	{
		if (!Belt || Belt->GetDirection() != EFactoryConnectionDirection::FCD_OUTPUT || !Belt->IsConnected()) { continue; }
		++Connected;
		const UFGFactoryConnectionComponent* Other = Belt->GetConnection();
		if (Other && !APFSpaceSubsystem::CanReceiveAntimatter(Other->GetOwner())) { bUnsafe = true; }
	}
	if (bUnsafe) { Set(TrapOutText, PF_TR(TEXT("DANGER : tapis normal branché, l'antimatière va exploser"), TEXT("DANGER: normal belt connected, the antimatter will explode")), BrightRed); }
	else if (Connected > 0) { Set(TrapOutText, PF_TR(TEXT("convoyeur magnétique branché"), TEXT("magnetic conveyor connected")), TextDark); }
	else { Set(TrapOutText, PF_TR(TEXT("rien de branché : l'antimatière reste dans le piège"), TEXT("nothing connected: the antimatter stays in the trap")), TextGrey); }
	TrapOutDot->SetColorAndOpacity(bUnsafe ? BrightRed : (Connected > 0 ? Green : TrackGrey));
}
