#include "Core/PFSettings.h"
#include "Core/PFBalance.h"
#include "Content/PFContentBase.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "Thermal/PFHeatSubsystem.h"
#include "IncludeInBuild.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Variant.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "Settings/FGUserSetting.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace PFSettings
{
	const TCHAR* const DifficultyId = TEXT("ProjetFusion.HeatDifficulty");
	const TCHAR* const TestCommandsId = TEXT("ProjetFusion.TestCommands");

	USMLSessionSetting* NewSetting(UObject* Outer, const TCHAR* Name, const TCHAR* Id, const FText& Title, const FText& Tip, float Priority)
	{
		USMLSessionSetting* Setting = NewObject<USMLSessionSetting>(Outer, Name);
		PFKeepAlive(Setting);
		Setting->StrId = Id;
		Setting->DisplayName = Title;
		Setting->ToolTip = Tip;
		Setting->IsSettingSessionWide = true;
		Setting->WidgetsToCreate.Add(FSettingsWidgetLocationDescriptor(UPFSettingCategory::StaticClass(), UPFSettingSubCategory::StaticClass(), nullptr, Priority));
		// Champ protégé : sans lui, le réglage n'apparaîtrait que dans les versions de développement du jeu.
		if (const FProperty* Builds = UFGUserSetting::StaticClass()->FindPropertyByName(TEXT("ShowInBuilds")))
		{
			*Builds->ContainerPtrToValuePtr<uint8>(Setting) = static_cast<uint8>(EIncludeInBuilds::IIB_PublicBuilds);
		}
		return Setting;
	}

	TArray<TObjectPtr<USMLSessionSetting>> Create(UObject* Outer)
	{
		TArray<TObjectPtr<USMLSessionSetting>> Out;
		{
			USMLSessionSetting* Setting = NewSetting(Outer, TEXT("PFSetting_Difficulty"), DifficultyId, LOCTEXT("Set_Difficulty", "Chaleur des machines"),
				LOCTEXT("Set_Difficulty_D", "Se choisit avant de créer la partie, puis ne change plus.\nDésactivée : aucune machine ne chauffe.\nFacile : seul l'overclock chauffe.\nDifficile : toute la charge chauffe, même à 100 %.\nExtrême : comme Difficile, mais 50 % plus chaud. Sans refroidissement, une machine ne dépasse pas 118 %."), 0.f);
			UFGUserSetting_IntSelector* Choice = NewObject<UFGUserSetting_IntSelector>(Setting);
			PFKeepAlive(Choice);
			Choice->IntegerSelectionValues.Reset(); // le jeu le crée déjà rempli avec ses 4 niveaux de qualité graphique
			auto Add = [Choice](const FText& Name, EPFHeatDifficulty Level)
			{
				FIntegerSelection Entry;
				Entry.Name = Name;
				Entry.Value = static_cast<int32>(Level);
				Choice->IntegerSelectionValues.Add(Entry);
			};
			Add(LOCTEXT("Diff_Off", "Désactivée"), EPFHeatDifficulty::Off);
			Add(LOCTEXT("Diff_Easy", "Facile"), EPFHeatDifficulty::Easy);
			Add(LOCTEXT("Diff_Hard", "Difficile"), EPFHeatDifficulty::Realistic);
			Add(LOCTEXT("Diff_Extreme", "Extrême"), EPFHeatDifficulty::Extreme);
			Choice->DefaultValue = static_cast<int32>(EPFHeatDifficulty::Realistic);
			Setting->ValueSelector = Choice;
			// Menu principal seulement : jamais en jeu.
			Setting->VisibilityDisqualifiers = static_cast<int64>(ESettingVisiblityDisqualifier::USAD_NotInGame);
			Out.Add(Setting);
		}
		{
			USMLSessionSetting* Setting = NewSetting(Outer, TEXT("PFSetting_TestCommands"), TestCommandsId, LOCTEXT("Set_Test", "Commandes de test"),
				LOCTEXT("Set_Test_D", "Autorise les commandes de test du mod dans le tchat (/pf_donner, /pf_jalon, /pf_aide…), pour l'hôte et les administrateurs du serveur seulement."), 1.f);
			UFGUserSetting_CheckBox* Box = NewObject<UFGUserSetting_CheckBox>(Setting);
			PFKeepAlive(Box);
			Box->DefaultCheckBoxValue = !PFBalance::bPublicVersion;
			Setting->ValueSelector = Box;
			Out.Add(Setting);
		}
		return Out;
	}

	FVariant Read(const UWorld* World, const TCHAR* Id)
	{
		const USessionSettingsManager* Manager = World ? World->GetSubsystem<USessionSettingsManager>() : nullptr;
		return Manager ? Manager->GetOptionValue(Id, FVariant()) : FVariant();
	}

	int32 GetNewGameDifficulty(const UWorld* World)
	{
		const FVariant Value = Read(World, DifficultyId);
		return Value.GetType() == EVariantTypes::Int32 ? Value.GetValue<int32>() : static_cast<int32>(EPFHeatDifficulty::Realistic);
	}

	bool AreTestCommandsAllowed(const UWorld* World)
	{
		const FVariant Value = Read(World, TestCommandsId);
		return Value.GetType() == EVariantTypes::Bool ? Value.GetValue<bool>() : !PFBalance::bPublicVersion;
	}

	bool IsLoadedGame(const UWorld* World)
	{
		const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
		return Mode && UGameplayStatics::HasOption(Mode->OptionsString, TEXT("loadgame"));
	}
}

UPFSettingCategory::UPFSettingCategory()
{
	mDisplayName = LOCTEXT("Cat_PF", "Projet Fusion");
}

UPFSettingSubCategory::UPFSettingSubCategory()
{
	mDisplayName = LOCTEXT("Set_Sub", "Règles de la partie");
}

#undef LOCTEXT_NAMESPACE
