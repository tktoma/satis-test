#include "PFGameInstanceModule.h"
#include "PFBalance.h"
#include "Content/PFContent.h"
#include "UI/PFRemoteCallObject.h"
#include "UI/PFOverclockWidget.h"
#include "Patching/WidgetBlueprintHookManager.h"

namespace
{
	/** Panneau d'overclock du jeu, dans lequel on insère le nôtre. */
	const TCHAR* const GameOverclockWidget = TEXT("/Game/FactoryGame/Interface/UI/InGame/-Shared/Widget_Overclock.Widget_Overclock_C");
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
