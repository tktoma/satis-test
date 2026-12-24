#include "UI/PFFusionPanelWidget.h"
#include "Machines/PFFusionReactor.h"
#include "UI/FGInteractWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Core/PFBalance.h"
#include "Blueprint/WidgetTree.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	const FName MagnetTextName(TEXT("PFMagnetText"));

	/** Écran du jeu (FGInteractWidget) qui contient le widget. */
	UUserWidget* FindScreen(const UWidget* Widget)
	{
		for (UObject* Outer = Widget ? Widget->GetOuter() : nullptr; Outer; Outer = Outer->GetOuter())
		{
			if (UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Outer)) { return Interact; }
		}
		return nullptr;
	}

	/** Reprend les réglages de case (taille, marges, alignement, ou position dans un Canvas) d'un widget du jeu. */
	void CopySlot(UPanelSlot* NewSlot, const UPanelSlot* OldSlot)
	{
		if (UVerticalBoxSlot* V = Cast<UVerticalBoxSlot>(NewSlot))
		{
			if (const UVerticalBoxSlot* O = Cast<UVerticalBoxSlot>(OldSlot))
			{
				V->SetSize(O->GetSize()); V->SetPadding(O->GetPadding()); V->SetVerticalAlignment(O->GetVerticalAlignment());
			}
			V->SetHorizontalAlignment(HAlign_Fill);
		}
		else if (UHorizontalBoxSlot* H = Cast<UHorizontalBoxSlot>(NewSlot))
		{
			if (const UHorizontalBoxSlot* O = Cast<UHorizontalBoxSlot>(OldSlot))
			{
				H->SetSize(O->GetSize()); H->SetPadding(O->GetPadding());
				H->SetHorizontalAlignment(O->GetHorizontalAlignment()); H->SetVerticalAlignment(O->GetVerticalAlignment());
			}
		}
		else if (UOverlaySlot* Ov = Cast<UOverlaySlot>(NewSlot))
		{
			if (const UOverlaySlot* O = Cast<UOverlaySlot>(OldSlot))
			{
				Ov->SetPadding(O->GetPadding()); Ov->SetVerticalAlignment(O->GetVerticalAlignment());
			}
			Ov->SetHorizontalAlignment(HAlign_Fill);
		}
		else if (UCanvasPanelSlot* C = Cast<UCanvasPanelSlot>(NewSlot))
		{
			if (const UCanvasPanelSlot* O = Cast<UCanvasPanelSlot>(OldSlot))
			{
				C->SetLayout(O->GetLayout()); C->SetAutoSize(O->GetAutoSize()); C->SetZOrder(O->GetZOrder() + 1);
			}
		}
	}

	/** Relevé de l'écran du jeu, une fois par partie : nom, classe, parent, position et taille de chaque widget.
	 *  Sert à placer le bloc des aimants dans le cadre du bas (étiquette « Power information »). */
	void DumpScreen(UUserWidget* Screen)
	{
		static bool bDone = false;
		if (bDone || !Screen || !Screen->WidgetTree) { return; }
		bDone = true;
		Screen->WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			if (!Widget) { return; }
			const FGeometry& Geo = Widget->GetCachedGeometry();
			FString Extra;
			if (const UImage* Image = Cast<UImage>(Widget)) { Extra = FString::Printf(TEXT(" image=%s"), *GetNameSafe(Image->GetBrush().GetResourceObject())); }
			UE_LOG(LogProjetFusion, Verbose, TEXT("[Ecran] %s (%s) parent %s (%s) pos %s taille %s %s%s"),
				*Widget->GetName(), *Widget->GetClass()->GetName(),
				Widget->GetParent() ? *Widget->GetParent()->GetName() : TEXT("-"), Widget->GetParent() ? *Widget->GetParent()->GetClass()->GetName() : TEXT("-"),
				*Geo.GetAbsolutePosition().ToString(), *Geo.GetAbsoluteSize().ToString(),
				Widget->IsVisible() ? TEXT("visible") : TEXT("masqué"), *Extra);
		});
	}

	/**
	 * Bloc « aimants » (demande de tktoma, 2026-12-09), créé une fois par écran et retrouvé ensuite par son nom.
	 * Provisoire : juste sous le panneau, dans la même boîte. Sa place définitive (cadre du bas) sera choisie
	 * d'après le relevé [Ecran] du log.
	 */
	UTextBlock* EnsureMagnetText(UUserWidget* Panel, const UTextBlock* StyleFrom, float Dt)
	{
		UUserWidget* Screen = FindScreen(Panel);
		if (!Screen || !Screen->WidgetTree) { return nullptr; }
		if (UTextBlock* Existing = Cast<UTextBlock>(Screen->WidgetTree->FindWidget(MagnetTextName))) { return Existing; }

		// Attendre que le panneau soit à sa place et que l'écran soit mesuré.
		UPanelWidget* Box = Panel->GetParent();
		if (!Box || Box->GetFName() == FName(TEXT("mSmokeContainers"))) { return nullptr; }
		static TMap<TWeakObjectPtr<UUserWidget>, float> Waits;
		for (auto It = Waits.CreateIterator(); It; ++It) { if (!It->Key.IsValid()) { It.RemoveCurrent(); } }
		float& WaitTime = Waits.FindOrAdd(Panel, 0.f);
		WaitTime += Dt;
		if (WaitTime < 0.5f) { return nullptr; }
		DumpScreen(Screen);

		UTextBlock* Text = Screen->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), MagnetTextName);
		if (StyleFrom) { Text->SetFont(StyleFrom->GetFont()); Text->SetColorAndOpacity(StyleFrom->GetColorAndOpacity()); }
		Text->SetAutoWrapText(false);

		// Écran du générateur = CanvasPanel (relevé [Ecran] du 2026-12-09) ; l'étiquette « Power information » est
		// peinte dans le fond (MI_UI_GeneratorBG), dans le bas de la zone de l'ancien bloc FLUID STORAGE.
		// Le bloc des aimants se pose donc dans le Canvas, à 61 % de la hauteur de cette zone, sur un fond sombre
		// qui cache l'étiquette.
		UWidget* FluidModule = nullptr;
		Screen->WidgetTree->ForEachWidget([&FluidModule](UWidget* Widget)
		{
			if (!FluidModule && Widget && Widget->GetClass()->GetName().StartsWith(TEXT("BPW_FluidModule"))) { FluidModule = Widget; }
		});
		const UCanvasPanelSlot* FluidSlot = FluidModule ? Cast<UCanvasPanelSlot>(FluidModule->Slot) : nullptr;
		UCanvasPanel* Canvas = FluidModule ? Cast<UCanvasPanel>(FluidModule->GetParent()) : nullptr;
		const FAnchorData FluidLayout = FluidSlot ? FluidSlot->GetLayout() : FAnchorData();
		const bool bPointAnchors = FluidSlot && FMath::IsNearlyEqual(FluidLayout.Anchors.Minimum.Y, FluidLayout.Anchors.Maximum.Y)
			&& FMath::IsNearlyEqual(FluidLayout.Anchors.Minimum.X, FluidLayout.Anchors.Maximum.X);
		if (Canvas && bPointAnchors)
		{
			UBorder* MagnetBox = Screen->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("PFMagnetBox"));
			MagnetBox->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
			MagnetBox->SetPadding(FMargin(10.f, 6.f));
			MagnetBox->SetVerticalAlignment(VAlign_Center);
			MagnetBox->SetContent(Text);
			UCanvasPanelSlot* BoxSlot = Canvas->AddChildToCanvas(MagnetBox);
			FAnchorData Layout = FluidLayout;
			const float Height = FluidLayout.Offsets.Bottom;
			Layout.Alignment = FVector2D::ZeroVector;
			Layout.Offsets.Left += 6.f - FluidLayout.Alignment.X * FluidLayout.Offsets.Right;
			Layout.Offsets.Right -= 12.f;
			Layout.Offsets.Top += Height * 0.61f - FluidLayout.Alignment.Y * Height;
			Layout.Offsets.Bottom = Height * 0.30f;
			BoxSlot->SetLayout(Layout);
			BoxSlot->SetAutoSize(false);
			BoxSlot->SetZOrder(FluidSlot->GetZOrder() + 2);
			UE_LOG(LogProjetFusion, Display, TEXT("[Panneau] bloc des aimants dans le cadre du bas (zone %.0f, %.0f, %.0f x %.0f)"),
				FluidLayout.Offsets.Left, FluidLayout.Offsets.Top, FluidLayout.Offsets.Right, Height);
		}
		else
		{
			UPanelSlot* NewSlot = Box->AddChild(Text);
			CopySlot(NewSlot, Panel->Slot);
			UE_LOG(LogProjetFusion, Display, TEXT("[Panneau] bloc des aimants : zone du bas introuvable, ajouté à %s"), *Box->GetName());
		}
		return Text;
	}

	/**
	 * Le hook de SML ne peut insérer le panneau que dans mSmokeContainers (seul conteneur variable de Widget_Generator),
	 * en haut à gauche, par-dessus la case des pastilles. Le panneau se range donc lui-même dans la boîte du graphique
	 * (variable mPowerCircuitGraph de l'écran), dans le coin haut gauche, là où la courbe laisse de la place.
	 */
	void MoveNextToGraph(UUserWidget* Panel)
	{
		// Une seule fois : tant que le panneau est encore dans mSmokeContainers (point d'entrée du hook).
		if (!Panel->GetParent() || Panel->GetParent()->GetFName() != FName(TEXT("mSmokeContainers"))) { return; }

		// Écran du jeu qui contient le panneau.
		UUserWidget* Screen = nullptr;
		for (UObject* Outer = Panel->GetOuter(); Outer && !Screen; Outer = Outer->GetOuter())
		{
			if (UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Outer)) { Screen = Interact; }
		}
		if (!Screen) { return; }

		// 1er choix (demande de tktoma) : remplacer le bloc « FLUID STORAGE » du jeu (BPW_FluidModule), qui affiche
		// 0/50 m³ pour l'hélium du mod. Le panneau prend sa case (même place, même taille).
		UWidget* FluidModule = nullptr;
		if (Screen->WidgetTree)
		{
			Screen->WidgetTree->ForEachWidget([&FluidModule](UWidget* Widget)
			{
				if (!FluidModule && Widget && Widget->GetClass()->GetName().StartsWith(TEXT("BPW_FluidModule"))) { FluidModule = Widget; }
			});
		}
		if (UPanelWidget* FluidBox = FluidModule ? FluidModule->GetParent() : nullptr)
		{
			// ReplaceChildAt n'existe pas dans cette version d'Unreal : on masque le bloc du jeu, on s'ajoute dans la même
			// boîte et on reprend les réglages de sa case (taille, marges, alignement, ou position dans un Canvas).
			Panel->RemoveFromParent();
			FluidModule->SetVisibility(ESlateVisibility::Collapsed);
			UPanelSlot* NewSlot = FluidBox->AddChild(Panel);
			const UPanelSlot* OldSlot = FluidModule->Slot;
			if (UVerticalBoxSlot* V = Cast<UVerticalBoxSlot>(NewSlot))
			{
				if (const UVerticalBoxSlot* O = Cast<UVerticalBoxSlot>(OldSlot))
				{
					V->SetSize(O->GetSize()); V->SetPadding(O->GetPadding());
					V->SetHorizontalAlignment(O->GetHorizontalAlignment()); V->SetVerticalAlignment(O->GetVerticalAlignment());
				}
				V->SetHorizontalAlignment(HAlign_Fill);
			}
			else if (UHorizontalBoxSlot* H = Cast<UHorizontalBoxSlot>(NewSlot))
			{
				if (const UHorizontalBoxSlot* O = Cast<UHorizontalBoxSlot>(OldSlot))
				{
					H->SetSize(O->GetSize()); H->SetPadding(O->GetPadding());
					H->SetHorizontalAlignment(O->GetHorizontalAlignment()); H->SetVerticalAlignment(O->GetVerticalAlignment());
				}
			}
			else if (UOverlaySlot* Ov = Cast<UOverlaySlot>(NewSlot))
			{
				if (const UOverlaySlot* O = Cast<UOverlaySlot>(OldSlot))
				{
					Ov->SetPadding(O->GetPadding());
					Ov->SetHorizontalAlignment(O->GetHorizontalAlignment()); Ov->SetVerticalAlignment(O->GetVerticalAlignment());
				}
				Ov->SetHorizontalAlignment(HAlign_Fill);
			}
			else if (UCanvasPanelSlot* C = Cast<UCanvasPanelSlot>(NewSlot))
			{
				if (const UCanvasPanelSlot* O = Cast<UCanvasPanelSlot>(OldSlot))
				{
					C->SetLayout(O->GetLayout()); C->SetAutoSize(O->GetAutoSize()); C->SetZOrder(O->GetZOrder() + 1);
				}
			}
			UE_LOG(LogProjetFusion, Display, TEXT("Panneau de la centrale à la place du bloc FLUID STORAGE (%s)"), *FluidBox->GetClass()->GetName());
			return;
		}

		const FObjectPropertyBase* GraphProp = FindFProperty<FObjectPropertyBase>(Screen->GetClass(), TEXT("mPowerCircuitGraph"));
		const UWidget* Graph = GraphProp ? Cast<UWidget>(GraphProp->GetObjectPropertyValue_InContainer(Screen)) : nullptr;
		UPanelWidget* Box = Graph ? Graph->GetParent() : nullptr;
		if (!Box || Panel->GetParent() == Box) { return; }

		Panel->RemoveFromParent();
		UPanelSlot* Slot = Box->AddChild(Panel);
		if (UOverlaySlot* Overlay = Cast<UOverlaySlot>(Slot))
		{
			Overlay->SetHorizontalAlignment(HAlign_Left);
			Overlay->SetVerticalAlignment(VAlign_Top);
			Overlay->SetPadding(FMargin(12.f, 12.f, 0.f, 0.f));
		}
		else if (UVerticalBoxSlot* Vertical = Cast<UVerticalBoxSlot>(Slot))
		{
			Vertical->SetHorizontalAlignment(HAlign_Left);
			Vertical->SetPadding(FMargin(8.f, 4.f, 0.f, 0.f));
		}
		else if (UHorizontalBoxSlot* Horizontal = Cast<UHorizontalBoxSlot>(Slot))
		{
			Horizontal->SetVerticalAlignment(VAlign_Top);
			Horizontal->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
		}
		else if (UCanvasPanelSlot* Canvas = Cast<UCanvasPanelSlot>(Slot))
		{
			const UCanvasPanelSlot* GraphSlot = Cast<UCanvasPanelSlot>(Graph->Slot);
			Canvas->SetAutoSize(true);
			Canvas->SetPosition((GraphSlot ? GraphSlot->GetPosition() : FVector2D::ZeroVector) + FVector2D(12.f, 12.f));
			Canvas->SetZOrder(100);
		}
		UE_LOG(LogProjetFusion, Display, TEXT("Panneau de la centrale rangé près du graphique (%s, case %s)"),
			*Box->GetClass()->GetName(), Slot ? *Slot->GetClass()->GetName() : TEXT("aucune"));
	}
}

APFFusionReactor* UPFFusionPanelWidget::GetReactor() const
{
	return Cast<APFFusionReactor>(Shown.Get());
}

void UPFFusionPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Shown = FindInteractActor();

	// Mise en page imposée (2026-12-09) : une information par ligne, sans coupure au milieu, taille lisible.
	// Lignes courtes (≤ 26 caractères), taille 13, sans retour à la ligne automatique : tiennent dans la colonne de gauche.
	if (InfoText)
	{
		InfoText->SetAutoWrapText(false);
		FSlateFontInfo Font = InfoText->GetFont();
		Font.Size = 13;
		InfoText->SetFont(Font);
	}
	SetVisibility(GetReactor() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

AActor* UPFFusionPanelWidget::FindInteractActor() const
{
	// Remonte les widgets parents jusqu'à l'écran du jeu (FGInteractWidget) et lit l'objet affiché.
	const UWidget* Current = this;
	for (int32 Guard = 0; Current && Guard < 64; ++Guard)
	{
		if (const UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Current))
		{
			if (AActor* Found = Cast<AActor>(Interact->mInteractObject)) { return Found; }
		}
		if (const UWidget* Parent = Current->GetParent())
		{
			Current = Parent;
			continue;
		}
		const UUserWidget* Owner = Current->GetTypedOuter<UUserWidget>();
		if (!Owner || Owner == Current) { break; }
		Current = Owner;
	}
	return nullptr;
}

void UPFFusionPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// L'objet affiché peut arriver après la construction du widget : nouvelle recherche toutes les 0,5 s.
	if (!Shown.IsValid())
	{
		SearchTimer -= InDeltaTime;
		if (SearchTimer <= 0.f) { SearchTimer = 0.5f; Shown = FindInteractActor(); }
	}

	const APFFusionReactor* Reactor = GetReactor();
	const ESlateVisibility Wanted = Reactor ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	if (GetVisibility() != Wanted) { SetVisibility(Wanted); }
	if (!Reactor) { return; }
	MoveNextToGraph(this);

	const bool bLit = Reactor->IsPlasmaLit();
	FNumberFormattingOptions OneDecimal;
	OneDecimal.MinimumFractionalDigits = 1;
	OneDecimal.MaximumFractionalDigits = 1;
	FNumberFormattingOptions NoDecimal;
	NoDecimal.MaximumFractionalDigits = 0;

	if (InfoText)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("Plasma"), bLit ? LOCTEXT("FusionLitS", "Plasma : allumé")
			: FText::Format(LOCTEXT("FusionIgnitingS", "Plasma : allumage {0} %"), FText::AsNumber(Reactor->GetIgnitionProgress() * 100.f, &NoDecimal)));
		Args.Add(TEXT("He"), FText::AsNumber(Reactor->GetHeliumInBuilding(), &OneDecimal));
		Args.Add(TEXT("HeMax"), FText::AsNumber(Reactor->GetHeliumCapacity(), &NoDecimal));
		Args.Add(TEXT("Pellets"), FText::AsNumber(Reactor->GetPelletCount()));
		Args.Add(TEXT("Temp"), FText::AsNumber(Reactor->GetMagnetTemperature(), &NoDecimal));
		Args.Add(TEXT("Cool"), FText::AsNumber(Reactor->GetFreeCooling(), &NoDecimal));
		Args.Add(TEXT("CoolNeed"), FText::AsNumber(Reactor->GetRequiredCooling(), &NoDecimal));
		Args.Add(TEXT("Power"), FText::AsNumber(Reactor->GetCurrentPowerMW(), &NoDecimal));
		Args.Add(TEXT("PowerMax"), FText::AsNumber(Reactor->GetMaxPowerMW(), &NoDecimal));
		InfoText->SetText(FText::Format(
			LOCTEXT("FusionInfoS", "{Plasma}\nHélium : {He} / {HeMax} m³\nPastilles : {Pellets}\nAimants : {Temp} °C (max 150)\nFroid : {Cool} / {CoolNeed} °C\nProduction : {Power} / {PowerMax} MW"),
			Args));
	}

	// Bloc des aimants, en bas de la colonne de gauche.
	if (UTextBlock* MagnetText = EnsureMagnetText(this, InfoText, InDeltaTime))
	{
		// Consommation actuelle : 60 / durée de vie par heure, plus rapide entre 100 et 150 °C.
		const float Alpha = FMath::Clamp((Reactor->GetMagnetTemperature() - PFBalance::PenaltyStartTemp) / (PFBalance::ShutdownTemp - PFBalance::PenaltyStartTemp), 0.f, 1.f);
		const float WearFactor = bLit ? FMath::Lerp(1.f, PFBalance::FusionOverheatWearFactor, Alpha) : 1.f;
		const float PerHour = bLit ? 60.f / PFBalance::FusionMagnetLifeMinutes * WearFactor : 0.f;
		const int32 Count = Reactor->GetMagnetCount();
		const float Minutes = Count > 0 ? (Count - 1 + Reactor->GetMagnetLife()) * PFBalance::FusionMagnetLifeMinutes / WearFactor : 0.f;

		FFormatNamedArguments Args;
		Args.Add(TEXT("Count"), FText::AsNumber(Count));
		Args.Add(TEXT("Max"), FText::AsNumber(PFBalance::FusionMagnetStock));
		Args.Add(TEXT("Life"), FText::AsNumber(Reactor->GetMagnetLife() * 100.f, &NoDecimal));
		Args.Add(TEXT("PerHour"), FText::AsNumber(PerHour, &OneDecimal));
		Args.Add(TEXT("Nominal"), FText::AsNumber(60.f / PFBalance::FusionMagnetLifeMinutes, &NoDecimal));
		Args.Add(TEXT("Minutes"), FText::AsNumber(Minutes, &NoDecimal));
		MagnetText->SetText(FText::Format(
			LOCTEXT("FusionMagnets", "AIMANTS SUPRA\nRéserve : {Count} / {Max}\nVie : {Life} %\nConso : {PerHour} / h ({Nominal} / h)\nAutonomie : {Minutes} min"),
			Args));
	}

	if (IgnitionBar)
	{
		IgnitionBar->SetPercent(bLit ? 1.f : Reactor->GetIgnitionProgress());
	}
}

#undef LOCTEXT_NAMESPACE
