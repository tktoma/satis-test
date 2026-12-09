#pragma once

#include "CoreMinimal.h"
#include "Command/ChatCommandInstance.h"
#include "PFChatCommands.generated.h"

/** /pf_position [lithium|terresrares|helium] [impur|normal|pur] : affiche ta position, prête à coller dans PFSites.cpp. */
UCLASS()
class PROJETFUSION_API APFCommand_Position : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Position();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_ajouter <lithium|terresrares|helium> [impur|normal|pur] : pose un site à tes pieds et le mémorise sur ce PC. */
UCLASS()
class PROJETFUSION_API APFCommand_Ajouter : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Ajouter();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_difficulte <off|facile|realiste> : règle le système de chaleur. */
UCLASS()
class PROJETFUSION_API APFCommand_Difficulte : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Difficulte();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_chaleur : température de la machine la plus proche de toi. */
UCLASS()
class PROJETFUSION_API APFCommand_Chaleur : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Chaleur();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_test_reacteur : active/désactive la condition « centrale nucléaire à moins de 50 m » de la chambre d'irradiation (test). */
UCLASS()
class PROJETFUSION_API APFCommand_TestReacteur : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_TestReacteur();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};
