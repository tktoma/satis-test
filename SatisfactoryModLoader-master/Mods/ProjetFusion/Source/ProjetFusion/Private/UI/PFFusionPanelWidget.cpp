#include "UI/PFFusionPanelWidget.h"
#include "Buildables/PFFusionReactor.h"
#include "UI/FGInteractWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/PanelWidget.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

APFFusionReactor* UPFFusionPanelWidget::GetReactor() const
{
	return Cast<APFFusionReactor>(Shown.Get());
}

void UPFFusionPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Shown = FindInteractActor();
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
		InfoText->SetText(FText::Format(
			LOCTEXT("FusionInfo", "{0}\nHélium : {1} / {2} m³\nPastilles : {3}\nProduction : {4} / {5} MW"),
			Plasma,
			FText::AsNumber(Reactor->GetHeliumInBuilding(), &OneDecimal),
			FText::AsNumber(Reactor->GetHeliumCapacity(), &NoDecimal),
			FText::AsNumber(Reactor->GetPelletCount()),
			FText::AsNumber(Reactor->GetCurrentPowerMW(), &NoDecimal),
			FText::AsNumber(Reactor->GetMaxPowerMW(), &NoDecimal)));
	}
	if (IgnitionBar)
	{
		IgnitionBar->SetPercent(bLit ? 1.f : Reactor->GetIgnitionProgress());
	}
}

#undef LOCTEXT_NAMESPACE
