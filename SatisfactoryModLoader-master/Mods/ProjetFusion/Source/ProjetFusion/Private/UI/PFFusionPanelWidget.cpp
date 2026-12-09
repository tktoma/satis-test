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
#include "PFBalance.h"
#include "Blueprint/WidgetTree.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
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
	if (InfoText)
	{
		InfoText->SetAutoWrapText(false);
		FSlateFontInfo Font = InfoText->GetFont();
		Font.Size = 14;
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
	if (InfoText)
	{
		FNumberFormattingOptions OneDecimal;
		OneDecimal.MinimumFractionalDigits = 1;
		OneDecimal.MaximumFractionalDigits = 1;
		FNumberFormattingOptions NoDecimal;
		NoDecimal.MaximumFractionalDigits = 0;

		const FText Plasma = bLit
			? LOCTEXT("FusionLit", "Plasma : allumé")
			: FText::Format(LOCTEXT("FusionIgniting", "Plasma : allumage {0} % (1 500 MW pendant 60 s)"),
				FText::AsNumber(Reactor->GetIgnitionProgress() * 100.f, &NoDecimal));
		FFormatNamedArguments Args;
		Args.Add(TEXT("Plasma"), Plasma);
		Args.Add(TEXT("He"), FText::AsNumber(Reactor->GetHeliumInBuilding(), &OneDecimal));
		Args.Add(TEXT("HeMax"), FText::AsNumber(Reactor->GetHeliumCapacity(), &NoDecimal));
		Args.Add(TEXT("Pellets"), FText::AsNumber(Reactor->GetPelletCount()));
		Args.Add(TEXT("Magnets"), FText::AsNumber(Reactor->GetMagnetCount()));
		Args.Add(TEXT("MagnetsMax"), FText::AsNumber(PFBalance::FusionMagnetStock));
		Args.Add(TEXT("Life"), FText::AsNumber(Reactor->GetMagnetLife() * 100.f, &NoDecimal));
		Args.Add(TEXT("Temp"), FText::AsNumber(Reactor->GetMagnetTemperature(), &NoDecimal));
		Args.Add(TEXT("Cool"), FText::AsNumber(Reactor->GetFreeCooling(), &NoDecimal));
		Args.Add(TEXT("CoolNeed"), FText::AsNumber(Reactor->GetRequiredCooling(), &NoDecimal));
		Args.Add(TEXT("Power"), FText::AsNumber(Reactor->GetCurrentPowerMW(), &NoDecimal));
		Args.Add(TEXT("PowerMax"), FText::AsNumber(Reactor->GetMaxPowerMW(), &NoDecimal));
		InfoText->SetText(FText::Format(
			LOCTEXT("FusionInfoC", "{Plasma}\nHélium : {He} / {HeMax} m³\nPastilles : {Pellets}\nAimants : {Magnets} / {MagnetsMax} (vie {Life} %)\nAimants : {Temp} °C (arrêt à 150 °C)\nRefroidissement : {Cool} / {CoolNeed} °C requis\nProduction : {Power} / {PowerMax} MW"),
			Args));
	}
	if (IgnitionBar)
	{
		IgnitionBar->SetPercent(bLit ? 1.f : Reactor->GetIgnitionProgress());
	}
}

#undef LOCTEXT_NAMESPACE
