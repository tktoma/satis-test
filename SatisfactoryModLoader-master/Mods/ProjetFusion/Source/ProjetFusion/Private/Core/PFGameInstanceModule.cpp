#include "Core/PFGameInstanceModule.h"
#include "Core/PFBalance.h"
#include "Content/PFContent.h"
#include "Core/PFSettings.h"
#include "SessionSettings/SessionSetting.h"
#include "UI/PFRemoteCallObject.h"
#include "UI/PFOverclockWidget.h"
#include "UI/PFLaserPanelWidget.h"
#include "UI/PFOrbitWidget.h"
#include "UI/PFPortFilterWidget.h"
#include "UI/PFBatteryWidgets.h"
#include "UI/PFPhaseTitle.h"
#include "UI/PFTankPanelWidget.h"
#include "Patching/WidgetBlueprintHookManager.h"

namespace
{
	/** Fenêtre des machines à recettes. */
	const TCHAR* const GameManufacturingWidget = TEXT("/Game/FactoryGame/Buildable/-Shared/Widgets/Widget_Manufacturing.Widget_Manufacturing_C");
	/** Panneau d'overclock du jeu, dans lequel on insère le nôtre. */
	const TCHAR* const GameOverclockWidget = TEXT("/Game/FactoryGame/Interface/UI/InGame/-Shared/Widget_Overclock.Widget_Overclock_C");
	/** Poignée de purge des tuyaux, réservoirs, quais et wagons. */
	const TCHAR* const GameFlushWidget = TEXT("/Game/FactoryGame/Buildable/Factory/Pipeline/UI/BPW_FlushHandle.BPW_FlushHandle_C");
	/** Fenêtres du quai à fluide et du wagon, et place du panneau des cuves (juste après la fenêtre du jeu). */
	struct FTankScreen { const TCHAR* Widget; float Left; };
	const FTankScreen TankScreens[] = {
		{ TEXT("/Game/FactoryGame/Buildable/-Shared/Widgets/BPW_Train_DockingStation_Fluid.BPW_Train_DockingStation_Fluid_C"), 763.f },
		{ TEXT("/Game/FactoryGame/Buildable/Vehicle/Train/Wagon/Widget_FreightWagon.Widget_FreightWagon_C"), 619.f },
	};
	/** Fenêtre des quais de fret du jeu (le quai Mk2 a la même). */
	const TCHAR* const GamePlatformWidget = TEXT("/Game/FactoryGame/Buildable/-Shared/Widgets/Widget_Train_DockingStation.Widget_Train_DockingStation_C");
	/** Page d'équipement de l'inventaire du joueur. */
	const TCHAR* const GameEquipmentWidget = TEXT("/Game/FactoryGame/Character/Player/Widget_PlayerEquipmentInventory.Widget_PlayerEquipmentInventory_C");
	/** Écran de l'ascenseur spatial et liste des objectifs : les deux endroits où le jeu ne connaît que cinq phases (widget, panneau qui nous reçoit). */
	const TCHAR* const GamePhaseScreens[][2] = {
		{ TEXT("/Game/FactoryGame/Buildable/Factory/SpaceElevator/UI/BPW_SpaceEleavtorPhaseScreen.BPW_SpaceEleavtorPhaseScreen_C"), TEXT("VerticalBox_0") },
		{ TEXT("/Game/FactoryGame/Interface/UI/InGame/ShoppingList/BPW_GamePhaseInfo.BPW_GamePhaseInfo_C"), TEXT("CurrentVBox") } };
	/** Panneau de la centrale à fusion dans l'écran de générateur du jeu (facultatif). */
	const TCHAR* const FusionHookObject = TEXT("/ProjetFusion/UI/WBH_Fusion.WBH_Fusion");
}

UPFGameInstanceModule::UPFGameInstanceModule()
{
	bRootModule = true;
	RemoteCallObjects.Add(UPFRemoteCallObject::StaticClass());
}

void UPFGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// Le hook doit être dans la liste avant que SML l'enregistre (phase INITIALIZATION, dans Super).
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		// Données du mod (recettes, machines qui les fabriquent, objets) appliquées dès le démarrage du jeu.
		// Avant : au module monde (phase CONSTRUCTION), donc APRÈS la lecture de la sauvegarde. Le jeu
		// voyait alors nos recettes sans machine et les effaçait (« Clearing the recipe » sur le refroidisseur
		// et la raffinerie à chaque chargement). Rien ici ne dépend du monde.
		FPFContent::Apply();

		// Réglages de partie (difficulté de la chaleur, commandes de test) : enregistrés par SML juste après.
		if (SessionSettings.Num() == 0) { SessionSettings.Append(PFSettings::Create(this)); }

		// Panneau d'overclock 400 % : hook créé ici (plus besoin de WBH_Overclock ni de BPW_Overclock).
		// Inséré dans l'Overlay « mOverClockPanel » du jeu, à l'index 3 : au-dessus du fond, mais SOUS le
		// CanvasPanel du jeu, pour que les emplacements de shards du jeu restent devant et cliquables.
		// Même marge que ce CanvasPanel (16, 10, 16, 33) : nos positions sont celles du jeu.
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : panneau d'overclock jusqu'à 400 %");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GameOverclockWidget));
			Hook->NewWidgetClass = UPFOverclockWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_Overclock");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("mOverClockPanel");
			Hook->ParentSlotIndex = 3;
			UWidgetBlueprintHookSlot_Generic* HookSlot = NewObject<UWidgetBlueprintHookSlot_Generic>(Hook);
			HookSlot->Padding = FMargin(16.f, 10.f, 16.f, 33.f);
			HookSlot->HorizontalAlignment = HAlign_Fill;
			HookSlot->VerticalAlignment = VAlign_Fill;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
			UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : panneau d'overclock ajouté au jeu (C++)"));
		}

		// Foreuse et extracteur laser (2026-12-25) : curseur de débit à la place des shards, par-dessus le reste. Se cache sur les autres machines.
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : débit de la foreuse et de l'extracteur laser");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GameOverclockWidget));
			Hook->NewWidgetClass = UPFLaserPanelWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_LaserPanel");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("mOverClockPanel");
			UWidgetBlueprintHookSlot_Generic* HookSlot = NewObject<UWidgetBlueprintHookSlot_Generic>(Hook);
			HookSlot->Padding = FMargin(16.f, 10.f, 16.f, 33.f);
			HookSlot->HorizontalAlignment = HAlign_Fill;
			HookSlot->VerticalAlignment = VAlign_Fill;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Catapulte orbitale (2026-12-25) : suivi du vol, à la place de l'affichage de production du jeu. Se cache sur les autres machines.
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : suivi du vol des capsules de la catapulte");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GameManufacturingWidget));
			Hook->NewWidgetClass = UPFOrbitWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_Orbit");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("CanvasPanel_0");
			UWidgetBlueprintHookSlot_Canvas* HookSlot = NewObject<UWidgetBlueprintHookSlot_Canvas>(Hook);
			HookSlot->LayoutData.Offsets = FMargin(346.f, 120.f, 158.f, 300.f);
			HookSlot->LayoutData.Anchors = FAnchors(0.f, 0.f, 0.f, 0.f);
			HookSlot->LayoutData.Alignment = FVector2D::ZeroVector;
			HookSlot->bAutoSize = false;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Quai de fret Mk2 : choix de la ressource de chaque sortie, à droite de la fenêtre du jeu (large de 436). Le panneau se cache
		// tout seul sur les autres quais.
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : ressource de chaque sortie du quai de fret Mk2");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GamePlatformWidget));
			Hook->NewWidgetClass = UPFPortFilterWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_PortFilter");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("CanvasPanel_149");
			UWidgetBlueprintHookSlot_Canvas* HookSlot = NewObject<UWidgetBlueprintHookSlot_Canvas>(Hook);
			HookSlot->LayoutData.Offsets = FMargin(444.f, 0.f, 380.f, 661.f);
			HookSlot->LayoutData.Anchors = FAnchors(0.f, 0.f, 0.f, 0.f);
			HookSlot->LayoutData.Alignment = FVector2D::ZeroVector;
			HookSlot->bAutoSize = true;
			HookSlot->ZOrder = 5;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Quatre cuves (2026-12-25) : à droite de la fenêtre du quai à fluide et de celle du wagon. Le panneau se cache sur ceux du jeu.
		for (const FTankScreen& Screen : TankScreens)
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : les quatre cuves du quai à fluide et du wagon Mk2");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(Screen.Widget));
			Hook->NewWidgetClass = UPFTankPanelWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_TankPanel");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("CanvasPanel_0");
			UWidgetBlueprintHookSlot_Canvas* HookSlot = NewObject<UWidgetBlueprintHookSlot_Canvas>(Hook);
			HookSlot->LayoutData.Offsets = FMargin(Screen.Left, 0.f, 330.f, 486.f);
			HookSlot->LayoutData.Anchors = FAnchors(0.f, 0.f, 0.f, 0.f);
			HookSlot->LayoutData.Alignment = FVector2D::ZeroVector;
			HookSlot->bAutoSize = true;
			HookSlot->ZOrder = 5;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Poignée de purge : bloquée quand le contenu est radioactif (2026-12-25).
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : pas de purge des fluides radioactifs");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GameFlushWidget));
			Hook->NewWidgetClass = UPFFlushGuard::StaticClass();
			Hook->NewWidgetName = TEXT("PF_FlushGuard");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("Overlay_1");
			UWidgetBlueprintHookSlot_Generic* HookSlot = NewObject<UWidgetBlueprintHookSlot_Generic>(Hook);
			HookSlot->HorizontalAlignment = HAlign_Fill;
			HookSlot->VerticalAlignment = VAlign_Fill;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Emplacement de batterie dans la page d'équipement du joueur (2026-12-24) : la case libre, en bas à droite, face aux jambes.
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : emplacement de batterie du joueur");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GameEquipmentWidget));
			Hook->NewWidgetClass = UPFBatterySlotWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_BatterySlot");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("CanvasPanel_1");
			UWidgetBlueprintHookSlot_Canvas* HookSlot = NewObject<UWidgetBlueprintHookSlot_Canvas>(Hook);
			HookSlot->LayoutData.Offsets = FMargin(160.f, 160.f, 170.f, 70.f);
			HookSlot->LayoutData.Anchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f);
			HookSlot->LayoutData.Alignment = FVector2D(1.0, 0.5);
			HookSlot->bAutoSize = true;
			HookSlot->ZOrder = 5;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Blade Runners Mk2 (2026-12-25) : double saut ou sac à dos d'abord, au milieu, sous les emplacements des jambes et de la batterie.
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : priorité du double saut");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(GameEquipmentWidget));
			Hook->NewWidgetClass = UPFJumpChoiceWidget::StaticClass();
			Hook->NewWidgetName = TEXT("PF_JumpChoice");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = TEXT("CanvasPanel_1");
			UWidgetBlueprintHookSlot_Canvas* HookSlot = NewObject<UWidgetBlueprintHookSlot_Canvas>(Hook);
			HookSlot->LayoutData.Offsets = FMargin(0.f, 228.f, 260.f, 44.f);
			HookSlot->LayoutData.Anchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f);
			HookSlot->LayoutData.Alignment = FVector2D(0.5, 0.5);
			HookSlot->bAutoSize = true;
			HookSlot->ZOrder = 6;
			Hook->SlotConfiguration = HookSlot;
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		// Phases 5 et 6 : objectif et image de l'écran de l'ascenseur (2026-12-24).
		for (const TCHAR* const (&Screen)[2] : GamePhaseScreens)
		{
			UWidgetBlueprintHookData* Hook = NewObject<UWidgetBlueprintHookData>(this);
			Hook->DeveloperComment = TEXT("Projet Fusion : phase 6 dans les écrans du jeu");
			Hook->WidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(Screen[0]));
			Hook->NewWidgetClass = UPFPhaseTitle::StaticClass();
			Hook->NewWidgetName = TEXT("PF_PhaseTitle");
			Hook->ParentWidgetType = EWidgetBlueprintHookParentType::Direct;
			Hook->ParentWidgetName = Screen[1];
			WidgetBlueprintHooks.AddUnique(Hook);
		}

		UObject* FusionLoaded = StaticLoadObject(UObject::StaticClass(), nullptr, FusionHookObject, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (UWidgetBlueprintHookData* Hook = Cast<UWidgetBlueprintHookData>(FusionLoaded))
		{
			WidgetBlueprintHooks.AddUnique(Hook);
			UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : panneau de la centrale à fusion ajouté à l'écran des générateurs"));
		}
		else
		{
			UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : %s introuvable ou invalide, pas de panneau de centrale"), FusionHookObject);
		}
	}
	Super::DispatchLifecycleEvent(Phase);
}
