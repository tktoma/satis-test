#include "PFGameInstanceModule.h"
#include "PFBalance.h"
#include "UI/PFRemoteCallObject.h"
#include "Patching/WidgetBlueprintHookManager.h"

namespace
{
	const TCHAR* const OverclockHookObject = TEXT("/ProjetFusion/UI/WBH_Overclock.WBH_Overclock");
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
	}
	Super::DispatchLifecycleEvent(Phase);
}
