#include "PFGameInstanceModule.h"
#include "PFBalance.h"
#include "Content/PFContent.h"
#include "UI/PFRemoteCallObject.h"
#include "Patching/WidgetBlueprintHookManager.h"

namespace
{
	const TCHAR* const OverclockHookObject = TEXT("/ProjetFusion/UI/WBH_Overclock.WBH_Overclock");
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

		// Chargement direct (DoesPackageExist ne voit pas toujours les paks de mods à ce moment-là).
		UObject* Loaded = StaticLoadObject(UObject::StaticClass(), nullptr, OverclockHookObject, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (UWidgetBlueprintHookData* Hook = Cast<UWidgetBlueprintHookData>(Loaded))
		{
			WidgetBlueprintHooks.AddUnique(Hook);
			UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : panneau d'overclock ajouté au jeu"));
		}
		else if (Loaded)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Projet Fusion : %s n'est pas un Widget Blueprint Hook Data (%s)"), OverclockHookObject, *Loaded->GetClass()->GetName());
		}
		else
		{
			UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : %s introuvable, panneau d'overclock du jeu conservé"), OverclockHookObject);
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
