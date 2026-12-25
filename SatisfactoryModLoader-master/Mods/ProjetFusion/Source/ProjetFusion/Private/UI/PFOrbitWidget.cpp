#include "UI/PFOrbitWidget.h"
#include "UI/PFOverclockWidget.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "Core/PFBalance.h"
#include "Core/PFText.h"
#include "Space/PFSpaceBuildables.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/RichTextBlock.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGRecipe.h"
#include "Rendering/DrawElements.h"
#include "Resources/FGItemDescriptor.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace
{
	constexpr float ScreenW = 158.f;
	constexpr float ScreenH = 300.f;
	const FVector2f PlanetCenter(79.f, 322.f);
	constexpr float PlanetRadius = 120.f;
	constexpr float OrbitRadius = 172.f;
	const FVector2f Site(79.f, 200.f);                 // la catapulte, sur le sol
	const FVector2f Goal(79.f, 34.f);                  // ce que la mission va chercher

	const FLinearColor ScreenBlack(0.008f, 0.010f, 0.014f, 1.f);
	const FLinearColor Ground(0.020f, 0.055f, 0.062f, 1.f);
	const FLinearColor Air(0.10f, 0.42f, 0.55f, 0.22f);
	const FLinearColor SpaceOrange(0.783538f, 0.291771f, 0.057806f, 1.f);
	const FLinearColor SpaceDim(0.32f, 0.36f, 0.42f, 1.f);
	const FLinearColor SpaceWhite(0.86f, 0.88f, 0.90f, 1.f);
	const FLinearColor SpaceRed(0.85f, 0.10f, 0.03f, 1.f);

	/** Aller par la gauche (0 à 0,5), retour par la droite (0,5 à 1). */
	FVector2f PathPoint(float Share)
	{
		const bool bBack = Share > 0.5f;
		const float T = bBack ? (1.f - Share) * 2.f : Share * 2.f;
		const float Side = bBack ? 1.f : -1.f;
		const FVector2f A(Site.X, Site.Y), B(79.f + Side * 66.f, 168.f), C(79.f + Side * 62.f, 60.f), D(Goal.X + Side * 32.f, Goal.Y + 4.f);
		const float U = 1.f - T;
		return A * (U * U * U) + B * (3.f * U * U * T) + C * (3.f * U * T * T) + D * (T * T * T);
	}

	/** Capsule orbitale : montée, un grand tour d'horizon, puis chute à droite de l'écran. */
	FVector2f OrbitPoint(float Share)
	{
		if (Share > 0.9f)
		{
			const float Fall = (Share - 0.9f) / 0.1f;
			const FVector2f From = OrbitPoint(0.9f);
			return FVector2f(From.X + 5.f * Fall, FMath::Lerp(From.Y, PlanetCenter.Y - 105.f, Fall * Fall));
		}
		const float Angle = FMath::DegreesToRadians(FMath::Lerp(-25.f, 24.f, Share / 0.9f));
		return PlanetCenter + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * OrbitRadius;
	}

	FString Clocked(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), Total / 60, Total % 60);
	}

	TSubclassOf<UFGItemDescriptor> AlienItem(const TCHAR* Path)
	{
		return LoadClass<UFGItemDescriptor>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	const TCHAR* const SomersloopPath = TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT1.Desc_WAT1_C");
	const TCHAR* const MercerPath = TEXT("/Game/FactoryGame/Prototype/WAT/Desc_WAT2.Desc_WAT2_C");

	/** Recette gardée dans une variable de classe d'un widget du jeu. */
	const UObject* ReadClass(const UUserWidget* Widget, const TCHAR* Variable)
	{
		const FClassProperty* Property = FindFProperty<FClassProperty>(Widget->GetClass(), Variable);
		return Property ? Property->GetObjectPropertyValue_InContainer(Widget) : nullptr;
	}

	UWidget* Inside(const UUserWidget* Widget, const TCHAR* Name)
	{
		return Widget && Widget->WidgetTree ? Widget->WidgetTree->FindWidget(FName(Name)) : nullptr;
	}

	/** Boutons de recette sous ce widget : ceux du tir orbital reçoivent les images de ce que la capsule rapporte. */
	void DressButtons(UWidget* Widget, int32 Depth)
	{
		if (!Widget || Depth > 24) { return; }
		if (UUserWidget* User = Cast<UUserWidget>(Widget))
		{
			if (!FindFProperty<FClassProperty>(User->GetClass(), TEXT("mRecipeClass")))
			{
				DressButtons(User->WidgetTree ? User->WidgetTree->RootWidget.Get() : nullptr, Depth + 1);
				return;
			}
			if (ReadClass(User, TEXT("mRecipeClass")) != UPFRecipe_LancementCapsule::StaticClass()) { return; }
			UUserWidget* Icon = Cast<UUserWidget>(Inside(User, TEXT("BPW_RecipeIcon")));
			const UWidget* First = Inside(Icon, TEXT("mIcon_0"));
			if (!First || First->GetVisibility() != ESlateVisibility::Collapsed) { return; }      // déjà fait
			struct FParameters { TArray<FItemAmount> Products; };
			FParameters Parameters;
			Parameters.Products = { FItemAmount(AlienItem(SomersloopPath), 1), FItemAmount(AlienItem(MercerPath), 1), FItemAmount(UPFDesc_CapsuleCassee::StaticClass(), 1) };
			UFunction* Function = Icon->FindFunction(FName(TEXT("UpdateRecipeIcon")));
			if (Function && Function->ParmsSize == sizeof(FParameters)) { Icon->ProcessEvent(Function, &Parameters); }
			return;
		}
		if (const UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) { DressButtons(Panel->GetChildAt(Index), Depth + 1); }
		}
	}

	void Say(UTextBlock* Block, const FString& Value, const FLinearColor& Color)
	{
		if (!Block) { return; }
		Block->SetText(FText::FromString(Value));
		Block->SetColorAndOpacity(FSlateColor(Color));
	}
}

// ------------------------------------------------------------------ Construction
UTextBlock* UPFOrbitWidget::NewText(float Size, float Y, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	if (GameFont) { Block->SetFont(FSlateFontInfo(GameFont, Size, FName(TEXT("SemiBold")))); }
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(ETextJustify::Center);
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* Canvas = Root->AddChildToCanvas(Block);
	Canvas->SetAutoSize(true);
	Canvas->SetAlignment(FVector2D(0.5f, 0.f));
	Canvas->SetPosition(FVector2D(0.5f * ScreenW, Y));
	Canvas->SetZOrder(1);
	return Block;
}

TSharedRef<SWidget> UPFOrbitWidget::RebuildWidget()
{
	if (WidgetTree && !Root)
	{
		GameFont = LoadObject<UObject>(nullptr, TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PF_OrbitRoot"));
		Root->SetVisibility(ESlateVisibility::Collapsed);
		WidgetTree->RootWidget = Root;
		// Le dessin d'un widget passe devant ses enfants : l'écran est donc un enfant à part, posé en premier.
		Screen = WidgetTree->ConstructWidget<UPFOrbitScreen>(UPFOrbitScreen::StaticClass(), TEXT("PF_OrbitScreen"));
		Screen->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* ScreenSlot = Root->AddChildToCanvas(Screen);
		ScreenSlot->SetSize(FVector2D(ScreenW, ScreenH));
		auto Picture = [this](float Size)
		{
			UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Image->SetVisibility(ESlateVisibility::Collapsed);
			UCanvasPanelSlot* Canvas = Root->AddChildToCanvas(Image);
			Canvas->SetAlignment(FVector2D(0.5f, 0.5f));
			Canvas->SetSize(FVector2D(Size, Size));
			Canvas->SetZOrder(1);
			return Image;
		};
		TargetIcon = Picture(34.f);
		CapsuleIcon = Picture(26.f);
		StepText = NewText(8.f, 213.f, SpaceDim);
		TimeText = NewText(15.f, 225.f, SpaceOrange);
		NoteText = NewText(7.5f, 252.f, SpaceWhite);
		StatText = NewText(7.5f, 278.f, SpaceDim);
	}
	return Super::RebuildWidget();
}

void UPFOrbitWidget::PlaceImage(UImage* Image, const FVector2D& Center) const
{
	if (UCanvasPanelSlot* Canvas = Image ? Cast<UCanvasPanelSlot>(Image->Slot) : nullptr) { Canvas->SetPosition(Center); }
}

// ------------------------------------------------------------------ Cycle de vie
void UPFOrbitWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	RefreshTimer = 0.f;
	if (UWorld* World = GetWorld()) { World->GetTimerManager().SetTimer(DressTimer, this, &UPFOrbitWidget::DressLaunch, 0.05f, true); }
}

void UPFOrbitWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(DressTimer); }
	Super::NativeDestruct();
}

void UPFOrbitWidget::DressLaunch()
{
	const UUserWidget* Window = GetTypedOuter<UUserWidget>();
	const AFGBuildableFactory* Machine = PFWidgetTools::FindFactory(nullptr, this);
	if (!Window || !Machine) { return; }
	if (!Machine->IsA<APFOrbitalCatapult>())
	{
		if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(DressTimer); }
		return;
	}
	DressButtons(Inside(Window, TEXT("mVertBox")), 0);
	DressButtons(Inside(Window, TEXT("mSearchResultsVBox")), 0);

	// Panneau de droite, quand la souris est sur le tir orbital : le jeu y chercherait un premier produit.
	if (ReadClass(Window, TEXT("mHoveredRecipe")) != UPFRecipe_LancementCapsule::StaticClass()) { return; }
	const UUserWidget* Info = Cast<UUserWidget>(Inside(Window, TEXT("Widget_BuildMenu_InfoBox")));
	if (UTextBlock* Title = Cast<UTextBlock>(Inside(Info, TEXT("mItemName")))) { Title->SetText(UFGRecipe::GetRecipeName(UPFRecipe_LancementCapsule::StaticClass())); }
	if (URichTextBlock* Text = Cast<URichTextBlock>(Inside(Info, TEXT("mRichTextBlock"))))
	{
		Text->SetText(FText::FromString(PF_TR(TEXT("La capsule ne revient pas : après 10 minutes en orbite, elle retombe au hasard sur la carte avec 1 à 2 Somersloops, 2 à 5 sphères de Mercer et la capsule cassée. Son point de chute est sur la carte dès le tir."),
			TEXT("The capsule does not come back: after 10 minutes in orbit it lands at random on the map with 1 to 2 Somersloops, 2 to 5 Mercer Spheres and the broken capsule. Its landing point is on the map as soon as it is launched."))));
	}
	if (UImage* Preview = Cast<UImage>(Inside(Info, TEXT("mPreviewIcon"))))
	{
		if (UTexture2D* Texture = UFGItemDescriptor::GetBigIcon(AlienItem(SomersloopPath))) { Preview->SetBrushFromTexture(Texture); }
	}
}

void UPFOrbitWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Screen) { Screen->Clock = FMath::Fmod(Screen->Clock + InDeltaTime, 1000.f); }
	RefreshTimer -= InDeltaTime;
	if (RefreshTimer <= 0.f)
	{
		RefreshTimer = 0.1f;
		Catapult = Cast<APFOrbitalCatapult>(PFWidgetTools::FindFactory(nullptr, this));
		SetTakesOver(Catapult.IsValid());
		if (bShown) { Refresh(); }
	}
}

void UPFOrbitWidget::SetTakesOver(bool bCatapult)
{
	if (!Root) { return; }
	const UUserWidget* Window = GetTypedOuter<UUserWidget>();
	UWidget* GameDisplay = Window && Window->WidgetTree ? Window->WidgetTree->FindWidget(FName(TEXT("BPW_ProductionDisplay"))) : nullptr;
	if (GameDisplay)
	{
		if (bCatapult) { if (GameDisplay->GetVisibility() != ESlateVisibility::Hidden) { GameDisplay->SetVisibility(ESlateVisibility::Hidden); } }
		else if (bShown) { GameDisplay->SetVisibility(ESlateVisibility::SelfHitTestInvisible); }
	}
	bShown = bCatapult;
	Root->SetVisibility(bCatapult ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

// ------------------------------------------------------------------ État du vol
void UPFOrbitWidget::Refresh()
{
	const APFOrbitalCatapult* Machine = Catapult.Get();
	if (!IsValid(Machine) || !Screen) { return; }
	const TSubclassOf<UFGRecipe> Recipe = Machine->GetCurrentRecipe();
	const TArray<FItemAmount> Products = Recipe ? UFGRecipe::GetProducts(Recipe) : TArray<FItemAmount>();
	const TArray<FItemAmount> Inputs = Recipe ? UFGRecipe::GetIngredients(Machine, Recipe) : TArray<FItemAmount>();
	const bool bMission = Products.Num() > 0;
	const bool bRunning = Machine->IsProducing();
	const float Cycle = FMath::Max(Machine->GetProductionCycleTime(), 1.f);
	const float Progress = FMath::Clamp(Machine->GetProductionProgress(), 0.f, 1.f);
	const float Now = Progress * Cycle;
	const bool bStarted = Progress > 0.001f;

	// Images : la capsule chargée, et ce qu'elle va chercher.
	auto Show = [](UImage* Image, TSubclassOf<UFGItemDescriptor> Item)
	{
		UTexture2D* Texture = Item ? UFGItemDescriptor::GetSmallIcon(Item) : nullptr;
		if (Texture) { Image->SetBrushFromTexture(Texture); }
		Image->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	};
	const TSubclassOf<UFGItemDescriptor> Somersloop = AlienItem(SomersloopPath);
	Show(TargetIcon, bMission ? Products[0].ItemClass : (Recipe ? Somersloop : TSubclassOf<UFGItemDescriptor>()));
	Show(CapsuleIcon, Inputs.Num() > 0 ? Inputs[0].ItemClass : TSubclassOf<UFGItemDescriptor>());
	PlaceImage(TargetIcon, FVector2D(Goal.X, bMission ? Goal.Y : Goal.Y + 14.f));

	const APFOrbitalCatapult::FFlightPlan Plan = APFOrbitalCatapult::PlanFlight(Cycle, bMission);
	float Travel = 0.f;
	FString Step;
	FString Time;
	FLinearColor StepColor = SpaceWhite;
	if (!Recipe) { Step = PF_TR(TEXT("Choisissez une mission"), TEXT("Choose a mission")); StepColor = SpaceDim; }
	else if (!Machine->HasPower()) { Step = PF_TR(TEXT("Pas de courant"), TEXT("No power")); StepColor = SpaceRed; }
	else if (Machine->IsProductionPaused()) { Step = PF_TR(TEXT("En veille"), TEXT("On standby")); StepColor = SpaceDim; }
	else if (!bRunning && !bStarted) { Step = PF_TR(TEXT("En attente d'une capsule"), TEXT("Waiting for a capsule")); StepColor = SpaceDim; }
	else if (!bRunning) { Step = PF_TR(TEXT("Interrompu"), TEXT("Interrupted")); StepColor = SpaceRed; }
	else if (Now < Plan.Launch)
	{
		Step = PF_TR(TEXT("Charge des bobines"), TEXT("Charging the coils"));
		Time = Clocked(Plan.Launch - Now);
	}
	else if (!bMission) { Step = PF_TR(TEXT("Mise en orbite"), TEXT("Reaching orbit")); Time = Clocked(Cycle - Now); }
	else { Time = Clocked(Cycle - Now); }

	if (bMission && Now >= Plan.Launch)
	{
		// Aller 35 %, récolte 30 %, retour : jusqu'à la pose sur la bouche de la catapulte.
		const float Share = FMath::Clamp((Now - Plan.Launch) / FMath::Max(Plan.Return + Plan.Descent - Plan.Launch, 1.f), 0.f, 1.f);
		Travel = Share < 0.35f ? 0.5f * Share / 0.35f : (Share < 0.65f ? 0.5f : 0.5f + 0.5f * (Share - 0.65f) / 0.35f);
		if (bRunning)
		{
			Step = Share < 0.35f ? PF_TR(TEXT("En route"), TEXT("Outbound"))
				: Share < 0.65f ? PF_TR(TEXT("Récolte en cours"), TEXT("Harvesting"))
				: Now < Plan.Return ? PF_TR(TEXT("Retour"), TEXT("Returning"))
				: Now < Plan.Return + Plan.Descent ? PF_TR(TEXT("Sous parachute"), TEXT("Under parachute")) : PF_TR(TEXT("Déchargement"), TEXT("Unloading"));
		}
	}
	Say(StepText, Step, StepColor);
	Say(TimeText, Time, SpaceOrange);

	// Capsules orbitales en l'air (la catapulte peut en suivre plusieurs, et lancer une mission pendant ce temps).
	Screen->bMission = bMission;
	Screen->Travel = Travel;
	Screen->Orbiting.Reset();
	float Next = 0.f;
	for (const float Left : Machine->GetFlights())
	{
		Screen->Orbiting.Add(1.f - FMath::Clamp(Left / PFBalance::CapsuleFlightSeconds, 0.f, 1.f));
		Next = Next > 0.f ? FMath::Min(Next, Left) : Left;
	}
	if (Screen->Orbiting.Num() > 0) { Say(NoteText, PF_PRINTF(TEXT("%d en orbite, chute dans %s"), TEXT("%d in orbit, landing in %s"), Screen->Orbiting.Num(), *Clocked(Next)), SpaceWhite); }
	else if (bMission)
	{
		const bool bSolid = UFGItemDescriptor::GetForm(Products[0].ItemClass) == EResourceForm::RF_SOLID;
		const int32 Count = bSolid ? Products[0].Amount : Products[0].Amount / 1000;
		const TCHAR* Unit = bSolid ? TEXT("") : TEXT(" m³");
		Say(NoteText, PF_PRINTF(TEXT("rapporte %d%s"), TEXT("brings back %d%s"), Count, Unit), SpaceDim);
	}
	else { Say(NoteText, Recipe ? PF_TR(TEXT("retombe loin d'ici"), TEXT("lands far from here")) : TEXT(""), SpaceDim); }
	Say(StatText, PF_PRINTF(TEXT("%d MW · %d %%"), TEXT("%d MW · %d%%"), bRunning ? FMath::RoundToInt(Machine->GetProducingPowerConsumption()) : 0, FMath::RoundToInt(100.f * Machine->GetProductivity())), SpaceDim);

	// La capsule : dans le tube pendant la charge, sur sa trajectoire ensuite. Une capsule orbitale partie n'est plus là.
	FVector2f Spot = PathPoint(Travel);
	if (!bMission && Now >= Plan.Launch)
	{
		const float Climb = FMath::Clamp((Now - Plan.Launch) / FMath::Max(Cycle - Plan.Launch, 0.1f), 0.f, 1.f);
		const FVector2f Entry = OrbitPoint(0.f);
		Spot = FVector2f(FMath::Lerp(Site.X, Entry.X, Climb * Climb), FMath::Lerp(Site.Y, Entry.Y, Climb));
	}
	if (Travel <= 0.f && Spot.Y > 199.f) { Spot.Y -= 11.f; }
	PlaceImage(CapsuleIcon, FVector2D(Spot));
	CapsuleIcon->SetOpacity(bRunning || !bStarted ? 1.f : 0.45f);
}

// ------------------------------------------------------------------ Dessin
TSharedRef<SWidget> UPFOrbitScreen::RebuildWidget()
{
	ScreenBrush = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
	PlanetBrush = FSlateRoundedBoxBrush(FLinearColor::White, PlanetRadius);
	AirBrush = FSlateRoundedBoxBrush(FLinearColor::White, PlanetRadius + 9.f);
	DotBrush = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Empty = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		Empty->SetVisibility(ESlateVisibility::HitTestInvisible);
		WidgetTree->RootWidget = Empty;
	}
	return Super::RebuildWidget();
}

int32 UPFOrbitScreen::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	OutDrawElements.PushClip(FSlateClippingZone(AllottedGeometry));

	auto Box = [&](int32 Layer, const FVector2f& At, const FVector2f& Size, const FSlateBrush& Brush, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)), &Brush, ESlateDrawEffect::None, Tint);
	};
	auto Line = [&](int32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Tint, float Thickness)
	{
		if (Points.Num() > 1) { FSlateDrawElement::MakeLines(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Tint, true, Thickness); }
	};
	auto Disc = [&](int32 Layer, float Radius, const FSlateBrush& Brush, const FLinearColor& Tint)
	{
		Box(Layer, PlanetCenter - FVector2f(Radius, Radius), FVector2f(2.f * Radius, 2.f * Radius), Brush, Tint);
	};

	Box(LayerId, FVector2f(0.f, 0.f), FVector2f(ScreenW, ScreenH), ScreenBrush, ScreenBlack);
	for (int32 Index = 0; Index < 26; ++Index)      // étoiles, toujours aux mêmes places
	{
		const float X = FMath::Frac(FMath::Sin(Index * 12.9898f + 1.7f) * 437.585f) * (ScreenW - 8.f) + 4.f;
		const float Y = FMath::Frac(FMath::Sin(Index * 78.233f + 4.1f) * 437.585f) * 175.f + 5.f;
		const float Twinkle = 0.35f + 0.25f * FMath::Sin(Clock * (0.7f + 0.13f * (Index % 5)) + Index);
		const float Size = Index % 6 == 0 ? 2.f : 1.2f;
		Box(LayerId + 1, FVector2f(X, Y), FVector2f(Size, Size), DotBrush, FLinearColor(0.8f, 0.87f, 1.f, Twinkle));
	}
	Disc(LayerId + 1, PlanetRadius + 9.f, AirBrush, Air);
	Disc(LayerId + 2, PlanetRadius, PlanetBrush, Ground);

	// Trajectoire : ce qui est fait en orange, le reste en pointillés.
	if (bMission)
	{
		constexpr int32 Steps = 60;
		TArray<FVector2f> Done;
		for (int32 Index = 0; Index <= Steps; ++Index)
		{
			const float Share = static_cast<float>(Index) / Steps;
			if (Index * 2 == Steps) { Line(LayerId + 3, Done, SpaceOrange, 2.f); Done.Reset(); }      // l'aller et le retour ne se touchent pas
			if (Share <= Travel && Travel > 0.f) { Done.Add(PathPoint(Share == 0.5f ? 0.5001f : Share)); }
			else if (Index % 2 == 0 && Index < Steps) { Line(LayerId + 3, { PathPoint(Share == 0.5f ? 0.5001f : Share), PathPoint(Share + 1.f / Steps) }, FLinearColor(0.32f, 0.36f, 0.42f, 0.8f), 1.2f); }
		}
		Line(LayerId + 3, Done, SpaceOrange, 2.f);
	}
	else
	{
		for (int32 Index = 0; Index < 24; Index += 2) { Line(LayerId + 3, { OrbitPoint(0.9f * Index / 24.f), OrbitPoint(0.9f * (Index + 1) / 24.f) }, FLinearColor(0.32f, 0.36f, 0.42f, 0.8f), 1.2f); }
	}
	// Capsules en orbite : un point qui clignote comme leur balise.
	for (int32 Index = 0; Index < Orbiting.Num(); ++Index)
	{
		const FVector2f At = OrbitPoint(Orbiting[Index]);
		const bool bFlash = FMath::Frac(Clock * 0.5f + 0.21f * Index) < 0.2f;
		if (bFlash) { Box(LayerId + 3, At - FVector2f(5.f, 5.f), FVector2f(10.f, 10.f), DotBrush, FLinearColor(1.f, 0.3f, 0.04f, 0.35f)); }
		Box(LayerId + 4, At - FVector2f(2.5f, 2.5f), FVector2f(5.f, 5.f), DotBrush, bFlash ? FLinearColor(1.f, 0.62f, 0.3f, 1.f) : SpaceOrange);
	}
	// La catapulte : un trait sur l'horizon.
	Line(LayerId + 4, { FVector2f(Site.X, Site.Y + 5.f), FVector2f(Site.X, Site.Y - 5.f) }, SpaceWhite, 2.5f);

	OutDrawElements.PopClip();
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 5, InWidgetStyle, bParentEnabled);
}
