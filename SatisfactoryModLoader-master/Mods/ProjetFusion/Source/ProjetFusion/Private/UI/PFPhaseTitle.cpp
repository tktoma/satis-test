#include "UI/PFPhaseTitle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Content/PFArche.h"
#include "Engine/Texture2D.h"
#include "FGGamePhase.h"
#include "FGGamePhaseManager.h"
#include "Materials/MaterialInstanceDynamic.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

TSharedRef<SWidget> UPFPhaseTitle::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		USpacer* Nothing = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
		Nothing->SetSize(FVector2D(1.0, 1.0));
		WidgetTree->RootWidget = Nothing;
	}
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UPFPhaseTitle::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Timer -= InDeltaTime;
	if (Timer > 0.f) { return; }
	Timer = 0.2f;
	Fix();
}

void UPFPhaseTitle::Fix()
{
	const UUserWidget* Screen = GetTypedOuter<UUserWidget>();        // l'écran du jeu qui nous contient
	const AFGGamePhaseManager* Manager = AFGGamePhaseManager::Get(GetWorld());
	const UFGGamePhase* Copy = PFArche::GetOrCreatePhase();
	if (!Screen || !Screen->WidgetTree || !Manager || !Copy) { return; }
	const UFGGamePhase* Current = Manager->GetCurrentGamePhase();
	const UFGGamePhase* Target = Manager->GetTargetGamePhase();

	// Liste des objectifs : le jeu choisit sa phrase d'après le numéro de la phase livrée, sans connaître la phase 6.
	if (UTextBlock* Goal = Cast<UTextBlock>(Screen->WidgetTree->FindWidget(FName(TEXT("mCurrentPhaseName")))))
	{
		if (Current == Copy)
		{
			const FText Wanted = LOCTEXT("Goal_Phase6", "Terminez la phase 6 : L'Arche");
			if (!Goal->GetText().EqualTo(Wanted)) { Goal->SetText(Wanted); }
		}
	}
	// Écran de l'ascenseur : le jeu n'a pas d'image pour la phase du mod. C'est sa phase 5 : même plan.
	if (Target == Copy)
	{
		if (UImage* Preview = Cast<UImage>(Screen->WidgetTree->FindWidget(FName(TEXT("mPhasePreview")))))
		{
			static const FName ImageName(TEXT("PhaseImage"));
			UMaterialInstanceDynamic* Material = Preview->GetDynamicMaterial();
			UTexture* Shown = nullptr;
			if (Material && (!Material->GetTextureParameterValue(FHashedMaterialParameterInfo(ImageName), Shown) || !Shown || !Shown->GetName().Contains(TEXT("PhaseBlueprint_4"))))
			{
				if (UTexture2D* Plan = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/SpaceElevator/UI/TXUI_PhaseBlueprint_4.TXUI_PhaseBlueprint_4"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					Material->SetTextureParameterValue(ImageName, Plan);
				}
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
