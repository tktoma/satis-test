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
#include "Components/ButtonSlot.h"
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
#include "Core/PFBalance.h"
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

	/** Cuve montrée par la fenêtre ouverte (une seule à la fois par joueur) : la poignée de purge doit savoir laquelle. */
	TWeakObjectPtr<const AActor> ShownHolder;
	int32 ShownTank = 0;
	int32 TankShownFor(const AActor* Actor) { return Actor && ShownHolder.Get() == Actor ? ShownTank : 0; }

	FButtonStyle CardStyle(bool bSelected)
	{
		const FLinearColor Edge = bSelected ? Orange : FLinearColor::Transparent;
		const float Width = bSelected ? 2.f : 0.f;
		const FLinearColor Over = FMath::Lerp(Card, Button, 0.6f);
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Card, 5.f, Edge, Width));
		Style.SetHovered(FSlateRoundedBoxBrush(Over, 5.f, Edge, Width));
		Style.SetPressed(FSlateRoundedBoxBrush(Button, 5.f, Orange, 2.f));
		Style.SetNormalPadding(FMargin(8.f, 5.f));
		Style.SetPressedPadding(FMargin(8.f, 5.f));
		return Style;
	}

	/** Appelle une fonction Blueprint du jeu dont les paramètres sont exactement cette structure ; faux si elle a changé. */
	template <typename ParamsType>
	bool Call(UObject* Target, const TCHAR* Name, ParamsType Params)
	{
		UFunction* Function = Target ? Target->FindFunction(FName(Name)) : nullptr;
		if (!Function || Function->ParmsSize != sizeof(ParamsType)) { return false; }
		Target->ProcessEvent(Function, &Params);
		return true;
	}
	struct FValues { double Current; double Max; double In; double Out; double MaxRate; };

	void SetBool(UObject* Target, const TCHAR* Name, bool bValue)
	{
		const FBoolProperty* Property = Target ? FindFProperty<FBoolProperty>(Target->GetClass(), Name) : nullptr;
		if (Property) { Property->SetPropertyValue_InContainer(Target, bValue); }
	}
	void SetDouble(UObject* Target, const TCHAR* Name, double Value)
	{
		const FDoubleProperty* Property = Target ? FindFProperty<FDoubleProperty>(Target->GetClass(), Name) : nullptr;
		if (Property) { Property->SetPropertyValue_InContainer(Target, Value); }
	}
	/** Branche une de nos fonctions sur un événement Blueprint ; bAlone : à la place de ce qui y était. */
	bool Listen(UObject* Source, const TCHAR* Event, UObject* Listener, FName Function, bool bAlone)
	{
		const FMulticastDelegateProperty* Property = Source ? FindFProperty<FMulticastDelegateProperty>(Source->GetClass(), Event) : nullptr;
		const UFunction* Mine = Listener->FindFunction(Function);
		if (!Property || !Property->SignatureFunction || !Mine || Property->SignatureFunction->ParmsSize != Mine->ParmsSize) { return false; }
		if (bAlone) { Property->ClearDelegate(Source); }
		FScriptDelegate Delegate;
		Delegate.BindUFunction(Listener, Function);
		Property->AddDelegate(MoveTemp(Delegate), Source);
		return true;
	}

	FLinearColor TintOf(TSubclassOf<UFGItemDescriptor> Fluid)
	{
		FLinearColor Tint = FLinearColor(UFGItemDescriptor::GetForm(Fluid) == EResourceForm::RF_GAS ? UFGItemDescriptor::GetGasColor(Fluid) : UFGItemDescriptor::GetFluidColor(Fluid));
		Tint.A = 1.f;
		return Tint;
	}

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
		Card.Choose = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Card.Choose->SetStyle(PFTankUi::CardStyle(i == 0));
		UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UButtonSlot* CardSlot = Cast<UButtonSlot>(Card.Choose->SetContent(Content)))
		{
			CardSlot->SetPadding(FMargin(0.f));
			CardSlot->SetHorizontalAlignment(HAlign_Fill);
			CardSlot->SetVerticalAlignment(VAlign_Fill);
		}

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
		Column->AddChildToVerticalBox(Card.Choose)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
	}
	Cards[0].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank0);
	Cards[1].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank1);
	Cards[2].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank2);
	Cards[3].Flush->OnClicked.AddDynamic(this, &UPFTankPanelWidget::FlushTank3);
	Cards[0].Choose->OnClicked.AddDynamic(this, &UPFTankPanelWidget::ChooseTank0);
	Cards[1].Choose->OnClicked.AddDynamic(this, &UPFTankPanelWidget::ChooseTank1);
	Cards[2].Choose->OnClicked.AddDynamic(this, &UPFTankPanelWidget::ChooseTank2);
	Cards[3].Choose->OnClicked.AddDynamic(this, &UPFTankPanelWidget::ChooseTank3);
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
	if (Timer <= 0.f)
	{
		Timer = 0.2f;
		Refresh();
	}
	ShowInGameWindow();     // après le Tick de la fenêtre du jeu, qui passe avant ses enfants
}

void UPFTankPanelWidget::Refresh()
{
	const AActor* Actor = Holder.Get();
	const bool bShow = FPFFluidTanks::HasTanks(Actor);
	if (Body) { Body->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); }
	if (!bShow) { return; }
	const AFGBuildableTrainPlatformCargo* Platform = Cast<AFGBuildableTrainPlatformCargo>(Actor);
	Help->SetText(FText::FromString(Platform
		? PF_TR(TEXT("Cliquez sur une cuve pour l'afficher. Chaque cuve a son entrée et sa sortie ; sans tuyau, elle est partagée entre les tuyaux branchés."), TEXT("Click a tank to display it. Each tank has its own input and output; without a pipe, it is shared between the connected pipes."))
		: PF_TR(TEXT("Cliquez sur une cuve pour l'afficher. Elle se charge et se vide avec la cuve du même numéro du quai à fluide Mk2."), TEXT("Click a tank to display it. It loads and unloads with the tank of the same number on the Fluid Freight Platform Mk.2."))));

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
			Card.Level->SetFillColorAndOpacity(PFTankUi::TintOf(Fluid));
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
	AskFlush(Tank);
	Refresh();
}

void UPFTankPanelWidget::AskFlush(int32 Tank)
{
	AActor* Actor = Holder.Get();
	if (!Actor) { return; }
	if (Actor->HasAuthority()) { FPFFluidTanks::Flush(Actor, Tank); }
	else if (AFGPlayerController* Controller = Cast<AFGPlayerController>(GetOwningPlayer()))
	{
		if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_FlushTank(Actor, Tank); }
	}
}

// ---------------------------------------------------------------- Cuve montrée dans la fenêtre du jeu
void UPFTankPanelWidget::Choose(int32 Tank)
{
	if (bDraining || !Cards.IsValidIndex(Tank)) { return; }     // la poignée du jeu finit d'abord son animation
	bChosen = true;
	Shown = Tank;
	bRefreshFluid = true;
	for (int32 i = 0; i < Cards.Num(); ++i) { if (Cards[i].Choose) { Cards[i].Choose->SetStyle(PFTankUi::CardStyle(i == Tank)); } }
	PFTankUi::ShownHolder = Holder.Get();
	PFTankUi::ShownTank = Tank;
	ShowInGameWindow();
}

bool UPFTankPanelWidget::TakeOver()
{
	if (bTakenOver || bGaveUp) { return bTakenOver; }
	UUserWidget* Parent = GetTypedOuter<UUserWidget>();
	if (!Parent || !Parent->WidgetTree) { return false; }
	const bool bPlatform = Holder.IsValid() && Holder->IsA<AFGBuildableTrainPlatformCargo>();
	UUserWidget* Module = Cast<UUserWidget>(Parent->WidgetTree->FindWidget(FName(bPlatform ? TEXT("BPW_PipeModule") : TEXT("BPW_FlushHandle"))));
	// La purge du jeu vide toujours la première case : la nôtre prend sa place.
	const bool bOk = Module && PFTankUi::Listen(Module, TEXT("OnFlush"), this, bPlatform ? FName(TEXT("OnPlatformFlush")) : FName(TEXT("OnWagonFlush")), true)
		&& PFTankUi::Listen(Module, TEXT("OnDrainCompleted"), this, FName(TEXT("OnDrained")), false);
	if (!bOk)
	{
		bGaveUp = true;
		UE_LOG(LogProjetFusion, Warning, TEXT("[Cuves] fenêtre du jeu changée (%s) : elle ne montrera que la première cuve"), *Parent->GetClass()->GetName());
		return false;
	}
	Window = Parent;
	Display = bPlatform ? Module : Parent;
	bTakenOver = true;
	return true;
}

void UPFTankPanelWidget::ShowInGameWindow()
{
	const AActor* Actor = Holder.Get();
	if (!FPFFluidTanks::HasTanks(Actor) || !TakeOver() || !Window.IsValid() || !Display.IsValid()) { return; }
	const FPFFluidTanks::FView View = FPFFluidTanks::Read(Actor);
	if (!bChosen)
	{
		// À l'ouverture : la première cuve qui contient quelque chose.
		int32 First = 0;
		while (First < View.Count && View.Tanks[First].Amount <= 0) { ++First; }
		Choose(First < View.Count ? First : 0);
		return;
	}
	PFTankUi::SetBool(Window.Get(), TEXT("mFlushing"), true);     // la fenêtre du jeu n'écrit plus la première cuve par-dessus
	if (bDraining) { return; }

	const FPFFluidTanks::FTank& Tank = View.Tanks[FMath::Clamp(Shown, 0, FPFFluidTanks::Num - 1)];
	UClass* Fluid = Tank.Amount > 0 ? Tank.Fluid : nullptr;
	const double Amount = Tank.Amount / 1000.0;
	const double Capacity = FMath::Max(1.0, View.Capacity / 1000.0);
	const bool bNewFluid = bRefreshFluid || ShownFluid.Get() != Fluid;
	bRefreshFluid = false;
	ShownFluid = Fluid;
	if (const AFGBuildableTrainPlatformCargo* Platform = Cast<AFGBuildableTrainPlatformCargo>(Actor))
	{
		if (bNewFluid) { PFTankUi::Call<UClass*>(Display.Get(), TEXT("SetFluidType"), Fluid); }
		// Débits : ceux du quai entier, pour les cuves qui ont un tuyau.
		const double In = FPFFluidTanks::IsPiped(Platform, Shown, true) ? Platform->GetInflowRate() : 0.0;
		const double Out = FPFFluidTanks::IsPiped(Platform, Shown, false) ? Platform->GetOutflowRate() : 0.0;
		PFTankUi::Call(Display.Get(), TEXT("UpdateValues"), PFTankUi::FValues{ Amount, Capacity, In, Out, 0.0 });
		return;
	}
	PFTankUi::SetDouble(Window.Get(), TEXT("mMaxLiquidStorage"), Capacity);
	if (bNewFluid)
	{
		UUserWidget* Glass = Cast<UUserWidget>(Window->WidgetTree->FindWidget(FName(TEXT("BPW_FluidTank"))));
		if (Fluid) { PFTankUi::Call<FLinearColor>(Glass, TEXT("SetTint"), PFTankUi::TintOf(TSubclassOf<UFGItemDescriptor>(Fluid))); }
		PFTankUi::Call<UClass*>(Display.Get(), TEXT("SetFluidInfo"), Fluid);
	}
	PFTankUi::Call<double>(Display.Get(), TEXT("SetFluidAmount"), Amount);
}

void UPFTankPanelWidget::OnPlatformFlush(bool bNetwork, double DrainDuration)
{
	bDraining = true;
	AskFlush(Shown);
}

void UPFTankPanelWidget::OnWagonFlush(double DrainDuration)
{
	// La fenêtre du wagon anime elle-même la baisse, à partir de cette valeur.
	PFTankUi::SetDouble(Window.Get(), TEXT("mLastStorage"), FPFFluidTanks::Read(Holder.Get()).Tanks[FMath::Clamp(Shown, 0, FPFFluidTanks::Num - 1)].Amount / 1000.0);
	bDraining = true;
	AskFlush(Shown);
}

void UPFTankPanelWidget::OnDrained()
{
	bDraining = false;
	bRefreshFluid = true;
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
			const int32 TankIndex = FPFFluidTanks::HasTanks(Actor) ? PFTankUi::TankShownFor(Actor) : 0;      // la purge vide la cuve montrée
			return Inventory->GetSizeLinear() > TankIndex && Inventory->GetStackFromIndex(TankIndex, Stack) && Stack.HasItems() && PFTankUi::IsHot(Stack.Item.GetItemClass().Get());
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
