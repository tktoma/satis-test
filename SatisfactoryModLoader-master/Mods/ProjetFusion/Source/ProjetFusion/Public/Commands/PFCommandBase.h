#pragma once

#include "CoreMinimal.h"
#include "Command/ChatCommandInstance.h"
#include "PFCommandBase.generated.h"

/**
 * Base des commandes du mod (2026-12-24, demande de tktoma) : les commandes de test sont réservées à l'hôte (et aux administrateurs d'un
 * serveur) et seulement si la partie les autorise. Les commandes d'information restent ouvertes à tous.
 */
UCLASS(Abstract)
class PROJETFUSION_API APFCommandBase : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override final;
	/** Travail de la commande, une fois le droit de l'utiliser vérifié. */
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) { return EExecutionStatus::UNCOMPLETED; }
	/** Commande qui ne fait qu'afficher une information. */
	bool IsInformation() const;
};
