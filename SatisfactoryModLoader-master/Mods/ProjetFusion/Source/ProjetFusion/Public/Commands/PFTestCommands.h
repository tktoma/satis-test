#pragma once

#include "CoreMinimal.h"
#include "Command/ChatCommandInstance.h"
#include "PFTestCommands.generated.h"

// Commandes de test (2026-12-11, demande de tktoma : « plein d'outils pour tester »). Liste : /pf_aide.

/** Liste de toutes les commandes du mod */
UCLASS()
class PROJETFUSION_API APFCommand_Aide : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Aide();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_jalon liste | tous | <nom> : débloque des jalons (mod ou jeu, ex. 9-5) sans les payer */
UCLASS()
class PROJETFUSION_API APFCommand_Jalon : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Jalon();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_kit liste | <bâtiment> [nombre] : donne les matériaux pour construire un bâtiment du mod */
UCLASS()
class PROJETFUSION_API APFCommand_Kit : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Kit();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_remplir [cycles] : remplit l'entrée de la machine la plus proche (ou le réservoir de froid) */
UCLASS()
class PROJETFUSION_API APFCommand_Remplir : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Remplir();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_vider : vide la sortie de la machine la plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Vider : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Vider();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_temperature <°C> : impose la température de la machine qui chauffe la plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Temperature : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Temperature();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_aspirer [carte|dehors] : simule l'aspiration par un trou noir */
UCLASS()
class PROJETFUSION_API APFCommand_Aspirer : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Aspirer();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_vitesse <x> : accélère le temps du jeu (1 = normal) */
UCLASS()
class PROJETFUSION_API APFCommand_Vitesse : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Vitesse();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_verifier : contrôle du mod (Blueprints, recettes, jalons, codex, Arche) */
UCLASS()
class PROJETFUSION_API APFCommand_Verifier : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Verifier();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_codex : messages du codex du mod, joués ou non */
UCLASS()
class PROJETFUSION_API APFCommand_Codex : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Codex();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};
