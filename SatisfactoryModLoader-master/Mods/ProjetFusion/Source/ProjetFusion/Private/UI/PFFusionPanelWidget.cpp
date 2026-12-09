#include "UI/PFFusionPanelWidget.h"
#include "Buildables/PFFusionReactor.h"
#include "UI/FGInteractWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "PFBalance.h"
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

	/**
	 * Bloc « aimants » (demande de tktoma, 2026-12-09) : à la place de l'étiquette « Power information » sous le panneau,
	 * en bas de la colonne de gauche. Créé une seule fois par écran (retrouvé ensuite par son nom).
	 * L'étiquette est cherchée par position : la plus haute image sous le panneau, dans la même colonne.
	 * À défaut, le bloc se met juste sous le panneau.
	 */
	UTextBlock* EnsureMagnetText(UUserWidget* Panel, const UTextBlock* StyleFrom, float Dt)
	{
		UUserWidget* Screen = FindScreen(Panel);
		if (!Screen || !Screen->WidgetTree) { return nullptr; }
		if (UTextBlock* Existing = Cast<UTextBlock>(Screen->WidgetTree->FindWidget(MagnetTextName))) { return Existing; }

		// Attendre que le panneau soit à sa place et mesuré (géométrie de l'image précédente).
		if (!Panel->GetParent() || Panel->GetParent()->GetFName() == FName(TEXT("mSmokeContainers"))) { return nullptr; }
		// Attente par panneau, sans membre dans l'en-tête (pas de recompilation Visual Studio).
		static TMap<TWeakObjectPtr<UUserWidget>, float> Waits;
		for (auto It = Waits.CreateIterator(); It; ++It) { if (!It->Key.IsValid()) { It.RemoveCurrent(); } }
		float& WaitTime = Waits.FindOrAdd(Panel, 0.f);
		WaitTime += Dt;
		const FGeometry& PanelGeo = Panel->GetCachedGeometry();
		const FVector2D PanelPos = PanelGeo.GetAbsolutePosition();
		const FVector2D PanelSize = PanelGeo.GetAbsoluteSize();
		if (WaitTime < 0.3f || PanelSize.X < 10.f) { return nullptr; }

		UImage* Sticker = nullptr;
		float BestTop = TNumericLimits<float>::Max();
		Screen->WidgetTree->ForEachWidget([&](UWidget* Widget)
		{
			UImage* Image = Cast<UImage>(Widget);
			if (!Image || !Image->IsVisible()) { return; }
			const FGeometry& Geo = Image->GetCachedGeometry();
			const FVector2D Pos = Geo.GetAbsolutePosition();
			const FVector2D Size = Geo.GetAbsoluteSize();
			if (Size.X < 40.f || Size.Y < 20.f) { return; }
			const float Overlap = FMath::Min(Pos.X + Size.X, PanelPos.X + PanelSize.X) - FMath::Max(Pos.X, PanelPos.X);
			const bool bBelow = Pos.Y >= PanelPos.Y + PanelSize.Y - 4.f;
			UE_LOG(LogProjetFusion, Verbose, TEXT("[Panneau] image %s (%s) pos %s taille %s, sous le panneau %d, recouvrement %.0f"),
				*Image->GetName(), Image->GetParent() ? *Image->GetParent()->GetName() : TEXT("-"), *Pos.ToString(), *Size.ToString(), bBelow ? 1 : 0, Overlap);
			if (bBelow && Overlap > Size.X * 0.5f && Pos.Y < BestTop) { BestTop = Pos.Y; Sticker = Image; }
		});

		UTextBlock* Text = Screen->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), MagnetTextName);
		if (StyleFrom) { Text->SetFont(StyleFrom->GetFont()); Text->SetColorAndOpacity(StyleFrom->GetColorAndOpacity()); }
		Text->SetAutoWrapText(true);
		Text->SetClipping(EWidgetClipping::ClipToBounds);

		UPanelWidget* Parent = Sticker ? Sticker->GetParent() : nullptr;
		if (Parent)
		{
			Sticker->SetVisibility(ESlateVisibility::Collapsed);
			CopySlot(Parent->AddChild(Text), Sticker->Slot);
			UE_LOG(LogProjetFusion, Display, TEXT("[Panneau] bloc des aimants à la place de l'image %s (dans %s, %s)"),
				*Sticker->GetName(), *Parent->GetName(), *Parent->GetClass()->GetName());
		}
		else if (UPanelWidget* Below = Panel->GetParent())
		{
			CopySlot(Below->AddChild(Text), Panel->Slot);
			UE_LOG(LogProjetFusion, Display, TEXT("[Panneau] étiquette introuvable : bloc des aimants sous le panneau (%s)"), *Below->GetName());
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
	// Lignes courtes, taille 13, et rien ne dépasse de la colonne de gauche (2026-12-09 : le texte débordait sur l'overclock).
	if (InfoText)
	{
		InfoText->SetAutoWrapText(true);
		FSlateFontInfo Font = InfoText->GetFont();
		Font.Size = 13;
		InfoText->SetFont(Font);
	}
	SetClipping(EWidgetClipping::ClipToBounds);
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
	SetClipping(EWidgetClipping::ClipToBounds);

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
		const float WearFactor = FMath::Lerp(1.f, PFBalance::FusionOverheatWearFactor, Alpha);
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
			LOCTEXT("FusionMagnets", "AIMANTS SUPRACONDUCTEURS\nEn réserve : {Count} / {Max}\nVie de l'aimant : {Life} %\nConso : {PerHour} / h (normale {Nominal} / h)\nAutonomie : {Minutes} min"),
			Args));
	}

	if (IgnitionBar)
	{
		IgnitionBar->SetPercent(bLit ? 1.f : Reactor->GetIgnitionProgress());
	}
}

#undef LOCTEXT_NAMESPACE
