#include "PFGameInstanceModule.h"
#include "PFBalance.h"
#include "UI/PFRemoteCallObject.h"
#include "Patching/WidgetBlueprintHookManager.h"
#include "Misc/PackageName.h"

namespace
{
	const TCHAR* const OverclockHookPackage = TEXT("/ProjetFusion/UI/WBH_Overclock");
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
		if (FPackageName::DoesPackageExist(OverclockHookPackage))
		{
			if (UWidgetBlueprintHookData* Hook = LoadObject<UWidgetBlueprintHookData>(nullptr, OverclockHookObject))
			{
				WidgetBlueprintHooks.AddUnique(Hook);
				UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : panneau d'overclock ajouté au jeu"));
			}
			else
			{
				UE_LOG(LogProjetFusion, Warning, TEXT("Projet Fusion : %s n'est pas un Widget Blueprint Hook Data"), OverclockHookObject);
			}
		}
		else
		{
			UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : %s absent, panneau d'overclock du jeu conservé"), OverclockHookPackage);
		}
	}
	Super::DispatchLifecycleEvent(Phase);
}
