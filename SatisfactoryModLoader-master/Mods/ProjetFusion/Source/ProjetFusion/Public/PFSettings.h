#pragma once

#include "CoreMinimal.h"
#include "Settings/FGUserSettingCategory.h"
#include "PFSettings.generated.h"

class USMLSessionSetting;

/** Rubrique du mod dans les réglages de partie du jeu. */
UCLASS()
class PROJETFUSION_API UPFSettingCategory : public UFGUserSettingCategory
{
	GENERATED_BODY()
public:
	UPFSettingCategory();
};

UCLASS()
class PROJETFUSION_API UPFSettingSubCategory : public UFGUserSettingCategory
{
	GENERATED_BODY()
public:
	UPFSettingSubCategory();
};

/**
 * Réglages d'une partie (2026-12-24, demande de tktoma : « menu d'option pour choisir la difficulté, seulement avant de créer la save »).
 * SML les affiche dans l'écran de création de partie et les envoie aux autres joueurs. La difficulté est ensuite gardée dans la
 * sauvegarde par APFHeatSubsystem : la changer dans le menu ne touche pas une partie existante.
 */
namespace PFSettings
{
	/** Crée les réglages (à donner à SML avant son enregistrement, phase INITIALIZATION). */
	TArray<TObjectPtr<USMLSessionSetting>> Create(UObject* Outer);
	/** Difficulté choisie pour une partie neuve (valeur de EPFHeatDifficulty). */
	int32 GetNewGameDifficulty(const UWorld* World);
	/** Commandes de test (/pf_donner…) permises dans cette partie. */
	bool AreTestCommandsAllowed(const UWorld* World);
	/** Vrai si le monde vient d'une sauvegarde. */
	bool IsLoadedGame(const UWorld* World);
}
