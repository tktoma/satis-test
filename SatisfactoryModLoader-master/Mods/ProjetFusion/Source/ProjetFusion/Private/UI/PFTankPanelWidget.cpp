#include "UI/PFTankPanelWidget.h"
#include "Core/PFText.h"
#include "Machines/PFRadioactivePipes.h"
#include "Trains/PFFluidTanks.h"
#include "UI/PFRemoteCallObject.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FGFluidIntegrantInterface.h"
#include "FGFreightWagon.h"
#include "FGInventoryComponent.h"
#include "FGPlayerController.h"
#include "Resources/FGItemDescriptor.h"
#include "TimerManager.h"
#include "UI/FGInteractWidget.h"
#include "UObject/UnrealType.h"

namespace PFTankUi
{
	const TCHAR* const FontPath = TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText");
	const FLinearColor Ground = FLinearColor::FromSRGBColor(FColor(22, 23, 25, 235));
	const FLinearColor Card = FLinearColor::FromSRGBColor(FColor(46, 48, 51));
	const FLinearColor Button = FLinearColor::FromSRGBColor(FColor(70, 74, 79));
	const FLinearColor ButtonOver = FLinearColor::FromSRGBColor(FColor(95, 100, 106));
	const FLinearColor Groove = FLinearColor::FromSRGBColor(FColor(20, 21, 23));
	const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(236, 236, 236));
	const FLinearColor Dim = FLinearColor::FromSRGBColor(FColor(160, 166, 172));
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(229, 147, 68));
	constexpr float ConfirmSeconds = 3.f;

	/** Wagon, quai, tuyau ou réservoir dont s'occupe la fenêtre qui nous contient. */
	AActor* FindHolder(const UUserWidget* From)
	{
		auto Usable = [](UObject* Object) -> AActor*
		{
			AActor* Actor = Cast<AActor>(Object);
			return Actor && (Actor->IsA<AFGFreightWagon>() || Actor->IsA<AFGBuildableTrainPlatformCargo>() || Cast<IFGFluidIntegrantInterface>(Actor)) ? Actor : nullptr;
		};
		const UUserWidget* Current = From->GetTypedOuter<UUserWidget>();
		for (int32 Depth = 0; Current && Depth < 8; ++Depth)
		{
			if (const UFGInteractWidget* Interact = Cast<UFGInteractWidget>(Current))
			{
				if (AActor* Found = Usable(Interact->mInteractObject)) { return Found; }
			}
			for (TFieldIterator<FObjectPropertyBase> It(Current->GetClass()); It; ++It)
			{
				if (!It->PropertyClass || !(It->PropertyClass->IsChildOf(AActor::StaticClass()))) { continue; }
				if (AActor* Found = Usable(It->GetObjectPropertyValue_InContainer(Current))) { return Found; }
			}
			Current = Current->GetTypedOuter<UUserWidget>();
		}
		return nullptr;
	}

	/** Raccords de chaque cuve, vus du quai : les 2 premières ont ceux du jeu, les plus proches du milieu. */
	const TCHAR* PipePlace(int32 Tank)
	{
		static const TCHAR* const French[4] = { TEXT("en bas, vers le milieu"), TEXT("en haut, vers le milieu"), TEXT("en bas, au bord"), TEXT("en haut, au bord") };
		static const TCHAR* const English[4] = { TEXT("bottom, near the middle"), TEXT("top, near the middle"), TEXT("bottom, at the edge"), TEXT("top, at the edge") };
		return PFText::IsFrench() ? French[Tank] : English[Tank];
	}

	bool IsHot(UClass* Fluid) { return Fluid && UFGItemDescriptor::GetRadioactiveDecay(TSubclassOf<UFGItemDescriptor>(Fluid)) > 0.f; }
}

// ---------------------------------------------------------------- Panneau des cuves
UTextBlock* UPFTankPanelWidget::Text(const FString& Value, float Size, const TCHAR* Typeface, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Value));
	if (GameFont) { Block->SetFont(FSlateFontInfo(GameFont, Size, FName(Typeface))); }
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Block;
}

TSharedRef<SWidget> UPFTankPanelWidget::RebuildWidget()
{
	BuildLayout();
	return Super::RebuildWidget();
}

void UPFTankPanelWidget::BuildLayout()
{
	if (!WidgetTree || WidgetTree->RootWidget) { return; }
	GameFont = LoadObject<UObject>(nullptr, PFTankUi::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet);

	USizeBox* Root = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Root->SetWidthOverride(330.f);
	Root->SetHeightOverride(486.f);
	UBorder* Ground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Ground->SetBrush(FSlateRoundedBoxBrush(PFTankUi::Ground, 6.f));
	Ground->SetPadding(FMargin(14.f, 12.f));
	Root->SetContent(Ground);
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Ground->SetContent(Column);
	Column->AddChildToVerticalBox(Text(PF_TR(TEXT("LES 4 CUVES"), TEXT("THE 4 TANKS")), 13.f, TEXT("SemiBold"), PFTankUi::Orange));
	Help = Text(TEXT(" "), 9.f, TEXT("Regular"), PFTankUi::Dim);
	Help->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(Help)->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));

	Cards.Reset();
	Cards.SetNum(FPFFluidTanks::Num);
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		FPFTankCard& Card = Cards[i];
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrush(FSlateRoundedBoxBrush(PFTankUi::Card, 5.f));
		Frame->SetPadding(FMargin(8.f, 5.f));
		UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Frame->SetContent(Content);

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconBox->SetWidthOverride(34.f);
		IconBox->SetHeightOverride(34.f);
		Card.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Card.Icon->SetVisibility(ESlateVisibility::Hidden);
		IconBox->SetContent(Card.Icon);
		Line->AddChildToHorizontalBox(IconBox)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Card.Name = Text(TEXT(" "), 10.f, TEXT("SemiBold"), PFTankUi::Light);
		Card.Amount = Text(TEXT(" "), 9.f, TEXT("Regular"), PFTankUi::Dim);
		Words->AddChildToVerticalBox(Card.Name);
		Words->AddChildToVerticalBox(Card.Amount);
		UHorizontalBoxSlot* WordSlot = Line->AddChildToHorizontalBox(Words);
		WordSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		WordSlot->SetVerticalAlignment(VAlign_Center);

		Card.Flush = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(PFTankUi::Button, 4.f));
		Style.SetHovered(FSlateRoundedBoxBrush(PFTankUi::ButtonOver, 4.f));
		Style.SetPressed(FSlateRoundedBoxBrush(PFTankUi::Orange, 4.f));
		Style.SetDisabled(FSlateRoundedBoxBrush(PFTankUi::Groove, 4.f));
		Style.SetNormalPadding(FMargin(8.f, 4.f));
		Style.SetPressedPadding(FMargin(8.f, 4.f));
		Card.Flush->SetStyle(Style);
		Card.FlushText = Text(PF_TR(TEXT("Vider"), TEXT("Flush")), 9.f, TEXT("Regular"), PFTankUi::Light);
		Card.Flush->SetContent(Card.FlushText);
		Line->AddChildToHorizontalBox(Card.Flush)->SetVerticalAlignment(VAlign_Center);
		Content->AddChildToVerticalBox(Line);

		USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarBox->SetHeightOverride(8.f);
		Card.Level = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		FProgressBarStyle Bar;
		Bar.SetBackgroundImage(FSlateRoundedBoxBrush(PFTankUi::Groove, 3.f));
		Bar.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		Card.Level->SetWidgetStyle(Bar);
		BarBox->SetContent(Card.Level);
		Content->AddChildToVerticalBox(BarBox)->SetPadding(FMargin(0.f, 4.f, 0.f, 2.f));
		Card.Pipes = Text(TEXT(" "), 8.5f, TEXT("Regular"), PFTankUi::Dim);
		Card.Pipes->SetAutoWrapText(true);
		Content->AddChildToVerticalBox(Card.Pipes);
		Column->AddChildToVerticalBox(Frame)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
	}
	Cards[0].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank0);
	Cards[1].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank1);
	Cards[2].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank2);
	Cards[3].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank3);
	Body = Root;
	WidgetTree->RootWidget = Root;
}

void UPFTankPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Holder = PFTankUi::FindHolder(this);
	Refresh();
}

void UPFTankPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Armed != INDEX_NONE)
	{
		ArmedTime -= InDeltaTime;
		if (ArmedTime <= 0.f) { Armed = INDEX_NONE; }
	}
	Timer -= InDeltaTime;
	if (Timer > 0.f) { return; }
	Timer = 0.2f;
	Refresh();
}

void UPFTankPanelWidget::Refresh()
{
	const AActor* Actor = Holder.Get();
	const bool bShow = FPFFluidTanks::HasTanks(Actor);
	if (Body) { Body->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); }
	if (!bShow) { return; }
	const AFGBuildableTrainPlatformCargo* Platform = Cast<AFGBuildableTrainPlatformCargo>(Actor);
	Help->SetText(FText::FromString(Platform
		? PF_TR(TEXT("Chaque entrée remplit sa cuve, chaque cuve a sa sortie. Une cuve sans tuyau est partagée entre les tuyaux branchés."), TEXT("Each input fills its own tank, each tank has its own output. A tank without a pipe is shared between the connected pipes."))
		: PF_TR(TEXT("Chaque cuve se charge et se vide avec la cuve du même numéro du quai à fluide Mk2."), TEXT("Each tank loads and unloads with the tank of the same number on the Fluid Freight Platform Mk.2."))));

	const FPFFluidTanks::FView View = FPFFluidTanks::Read(Actor);
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		FPFTankCard& Card = Cards[i];
		if (!Card.Name) { continue; }
		const FPFFluidTanks::FTank& Tank = View.Tanks[i];
		const bool bFilled = Tank.Amount > 0 && Tank.Fluid;
		const TSubclassOf<UFGItemDescriptor> Fluid(bFilled ? Tank.Fluid : nullptr);
		const bool bHot = PFTankUi::IsHot(Fluid.Get());
		const FString Label = bFilled ? UFGItemDescriptor::GetItemName(Fluid).ToString() : FString(PF_TR(TEXT("vide"), TEXT("empty")));
		Card.Name->SetText(FText::FromString(PF_PRINTF(TEXT("Cuve %d : %s"), TEXT("Tank %d: %s"), i + 1, *Label)));
		Card.Amount->SetText(FText::FromString(FString::Printf(TEXT("%d / %d m³"), FMath::RoundToInt(Tank.Amount / 1000.f), FMath::RoundToInt(View.Capacity / 1000.f))));
		UTexture2D* Icon = bFilled ? UFGItemDescriptor::GetSmallIcon(Fluid) : nullptr;
		if (Icon) { Card.Icon->SetBrushFromTexture(Icon); }
		Card.Icon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		Card.Level->SetPercent(View.Capacity > 0 ? static_cast<float>(Tank.Amount) / View.Capacity : 0.f);
		if (bFilled)
		{
			FLinearColor Tint = FLinearColor(UFGItemDescriptor::GetForm(Fluid) == EResourceForm::RF_GAS ? UFGItemDescriptor::GetGasColor(Fluid) : UFGItemDescriptor::GetFluidColor(Fluid));
			Tint.A = 1.f;
			Card.Level->SetFillColorAndOpacity(Tint);
		}

		FString Pipes;
		if (Platform)
		{
			const bool bIn = FPFFluidTanks::IsPiped(Platform, i, true);
			const bool bOut = FPFFluidTanks::IsPiped(Platform, i, false);
			const TCHAR* State = bIn && bOut ? PF_TR(TEXT("entrée et sortie branchées"), TEXT("input and output connected"))
				: bIn ? PF_TR(TEXT("entrée branchée"), TEXT("input connected"))
				: bOut ? PF_TR(TEXT("sortie branchée"), TEXT("output connected"))
				: PF_TR(TEXT("aucun tuyau"), TEXT("no pipe"));
			Pipes = PF_PRINTF(TEXT("Raccords %s : %s"), TEXT("Connections %s: %s"), PFTankUi::PipePlace(i), State);
		}
		if (bHot) { Pipes += FString(Pipes.IsEmpty() ? TEXT("") : TEXT(" · ")) + PF_TR(TEXT("radioactif"), TEXT("radioactive")); }
		Card.Pipes->SetText(FText::FromString(Pipes));
		Card.Pipes->SetVisibility(Pipes.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		Card.Pipes->SetColorAndOpacity(FSlateColor(bHot ? PFTankUi::Orange : PFTankUi::Dim));

		Card.Flush->SetIsEnabled(bFilled && !bHot);
		Card.Flush->SetToolTipText(bHot ? FText::FromString(PF_TR(TEXT("Contenu radioactif : purge interdite"), TEXT("Radioactive contents: flushing is not allowed"))) : FText::GetEmpty());
		Card.FlushText->SetText(FText::FromString(Armed == i ? PF_TR(TEXT("Confirmer"), TEXT("Confirm")) : PF_TR(TEXT("Vider"), TEXT("Flush"))));
	}
}

void UPFTankPanelWidget::ClickFlush(int32 Tank)
{
	AActor* Actor = Holder.Get();
	if (!Actor) { return; }
	if (Armed != Tank)
	{
		Armed = Tank;
		ArmedTime = PFTankUi::ConfirmSeconds;
		Refresh();
		return;
	}
	Armed = INDEX_NONE;
	if (Actor->HasAuthority()) { FPFFluidTanks::Flush(Actor, Tank); }
	else if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_FlushTank(Actor, Tank); }
	}
	Refresh();
}

// ---------------------------------------------------------------- Poignée de purge
TSharedRef<SWidget> UPFFlushGuard::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Cover = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Cover->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.02f, 0.02f, 0.88f), 6.f));
		Cover->SetPadding(FMargin(8.f));
		Cover->SetHorizontalAlignment(HAlign_Center);
		Cover->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Words = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Words->SetText(FText::FromString(PF_TR(TEXT("Radioactif :\npurge interdite"), TEXT("Radioactive:\nno flushing"))));
		if (UObject* Font = LoadObject<UObject>(nullptr, PFTankUi::FontPath, nullptr, LOAD_NoWarn | LOAD_Quiet)) { Words->SetFont(FSlateFontInfo(Font, 10.f, FName(TEXT("SemiBold")))); }
		Words->SetColorAndOpacity(FSlateColor(PFTankUi::Orange));
		Words->SetJustification(ETextJustify::Center);
		Cover->SetContent(Words);
		Cover->SetVisibility(ESlateVisibility::Collapsed);
		WidgetTree->RootWidget = Cover;
	}
	return Super::RebuildWidget();
}

void UPFFlushGuard::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	// Un minuteur plutôt que NativeTick : la poignée du jeu est dans une boîte d'invalidation, redessinée seulement quand elle change.
	if (UWorld* World = GetWorld()) { World->GetTimerManager().SetTimer(CheckTimer, this, &UPFFlushGuard::Check, 0.15f, true, 0.f); }
	Check();
}

void UPFFlushGuard::NativeDestruct()
{
	if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(CheckTimer); }
	Super::NativeDestruct();
}

bool UPFFlushGuard::IsRadioactive() const
{
	const UUserWidget* Handle = GetTypedOuter<UUserWidget>();
	if (!Handle) { return false; }
	// Tuyau, réservoir : le contenu réel, réseau compris (le joueur peut choisir de purger tout le réseau).
	if (const AActor* Actor = PFTankUi::FindHolder(this))
	{
		const AFGFreightWagon* Wagon = Cast<AFGFreightWagon>(Actor);
		const AFGBuildableTrainPlatformCargo* Platform = Cast<AFGBuildableTrainPlatformCargo>(Actor);
		const UFGInventoryComponent* Inventory = Wagon ? Wagon->GetFreightInventory() : (Platform ? Platform->GetInventory() : nullptr);
		if (Inventory)
		{
			FInventoryStack Stack;
			return Inventory->GetSizeLinear() > 0 && Inventory->GetStackFromIndex(0, Stack) && Stack.HasItems() && PFTankUi::IsHot(Stack.Item.GetItemClass().Get());
		}
		if (Actor->HasAuthority()) { return PFRadioactivePipes::IsFlushLocked(Actor, true); }
	}
	// Sinon le fluide que la fenêtre du jeu a donné à la poignée.
	const FClassProperty* Fluid = FindFProperty<FClassProperty>(Handle->GetClass(), TEXT("mFluidDescriptor"));
	return Fluid && PFTankUi::IsHot(Cast<UClass>(Fluid->GetObjectPropertyValue_InContainer(Handle)));
}

void UPFFlushGuard::Check()
{
	UUserWidget* Handle = GetTypedOuter<UUserWidget>();
	if (!Handle || !Cover) { return; }
	const bool bNow = IsRadioactive();
	// Touche de purge (clavier, manette) : elle ne passe pas par la souris.
	const FBoolProperty* KeyBlocked = FindFProperty<FBoolProperty>(Handle->GetClass(), TEXT("mFlushKeyBlocked"));
	if (KeyBlocked && (bNow || bLocked)) { KeyBlocked->SetPropertyValue_InContainer(Handle, bNow); }
	if (bNow == bLocked) { return; }
	bLocked = bNow;
	Cover->SetVisibility(bNow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (USlider* Slider = Handle->WidgetTree ? Cast<USlider>(Handle->WidgetTree->FindWidget(FName(TEXT("mSlider")))) : nullptr) { Slider->SetIsEnabled(!bNow); }
}
