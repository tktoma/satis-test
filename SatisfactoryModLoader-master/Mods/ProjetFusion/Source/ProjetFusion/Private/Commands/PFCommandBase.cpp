#include "Commands/PFCommandBase.h"
#include "Command/CommandSender.h"
#include "FGPlayerController.h"
#include "FGPlayerState.h"
#include "Core/PFBalance.h"
#include "Core/PFSettings.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

bool APFCommandBase::IsInformation() const
{
	static const TSet<FString> Names = { TEXT("pf_aide"), TEXT("pf_info"), TEXT("pf_chaleur"), TEXT("pf_reseau"), TEXT("pf_zone"), TEXT("pf_stats"), TEXT("pf_son"), TEXT("pf_codex"), TEXT("pf_difficulte") };
	return Names.Contains(CommandName);
}

EExecutionStatus APFCommandBase::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	if (!Sender) { return EExecutionStatus::UNCOMPLETED; }
	if (!IsInformation())
	{
		// Console du serveur : pas de joueur, toujours permise. Sinon, l'hôte de la partie ou un administrateur du serveur.
		const AFGPlayerController* Player = Sender->GetPlayer();
		const AFGPlayerState* State = Player ? Player->GetPlayerState<AFGPlayerState>() : nullptr;
		if (Player && !Player->IsLocalController() && !(State && State->IsServerAdmin()))
		{
			Sender->SendChatMessage(LOCTEXT("Cmd_HostOnly", "Commande de test réservée à l'hôte de la partie.").ToString(), FLinearColor::Red);
			return EExecutionStatus::INSUFFICIENT_PERMISSIONS;
		}
		if (!PFSettings::AreTestCommandsAllowed(GetWorld()))
		{
			Sender->SendChatMessage(LOCTEXT("Cmd_Disabled", "Commandes de test désactivées dans cette partie (réglage « Commandes de test » du mod).").ToString(), FLinearColor::Red);
			return EExecutionStatus::INSUFFICIENT_PERMISSIONS;
		}
	}
	return PFRun(Sender, Arguments, Label);
}

#undef LOCTEXT_NAMESPACE
