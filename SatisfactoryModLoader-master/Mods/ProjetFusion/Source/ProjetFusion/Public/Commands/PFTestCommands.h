#pragma once

#include "CoreMinimal.h"
#include "Commands/PFCommandBase.h"
#include "PFTestCommands.generated.h"

// Commandes de test (2026-12-11, demande de tktoma : « plein d'outils pour tester »). Liste : /pf_aide.

/** Liste de toutes les commandes du mod */
UCLASS()
class PROJETFUSION_API APFCommand_Aide : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Aide();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_jalon liste | tous | <nom> : débloque des jalons (mod ou jeu, ex. 9-5) sans les payer */
UCLASS()
class PROJETFUSION_API APFCommand_Jalon : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Jalon();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_kit liste | <bâtiment> [nombre] : donne les matériaux pour construire un bâtiment du mod */
UCLASS()
class PROJETFUSION_API APFCommand_Kit : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Kit();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_remplir [cycles] : remplit l'entrée de la machine la plus proche (ou le réservoir de froid) */
UCLASS()
class PROJETFUSION_API APFCommand_Remplir : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Remplir();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_vider : vide la sortie de la machine la plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Vider : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Vider();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_temperature <°C> : impose la température de la machine qui chauffe la plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Temperature : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Temperature();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_aspirer [carte|dehors] : simule l'aspiration par un trou noir */
UCLASS()
class PROJETFUSION_API APFCommand_Aspirer : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Aspirer();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_vitesse <x> : accélère le temps du jeu (1 = normal) */
UCLASS()
class PROJETFUSION_API APFCommand_Vitesse : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Vitesse();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_verifier : contrôle du mod (Blueprints, recettes, jalons, codex, Arche) */
UCLASS()
class PROJETFUSION_API APFCommand_Verifier : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Verifier();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_codex : messages du codex du mod, joués ou non */
UCLASS()
class PROJETFUSION_API APFCommand_Codex : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Codex();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_info : tout sur la machine la plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Info : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Info();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_reseau : réseau thermique de la machine la plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Reseau : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Reseau();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_electricite [reset] : réseau électrique du bâtiment le plus proche */
UCLASS()
class PROJETFUSION_API APFCommand_Electricite : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Electricite();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_overclock <pourcent> : overclock de la machine la plus proche (éclats ajoutés) */
UCLASS()
class PROJETFUSION_API APFCommand_Overclock : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Overclock();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_recette [nom] : recettes de la machine la plus proche, ou en choisit une */
UCLASS()
class PROJETFUSION_API APFCommand_Recette : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Recette();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_soin : soigne complètement */
UCLASS()
class PROJETFUSION_API APFCommand_Soin : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Soin();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_aller X Y [Z] : téléportation aux coordonnées du jeu */
UCLASS()
class PROJETFUSION_API APFCommand_Aller : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Aller();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_inventaire vider : vide ton inventaire */
UCLASS()
class PROJETFUSION_API APFCommand_Inventaire : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Inventaire();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_points <objet> : points AWESOME d'un objet */
UCLASS()
class PROJETFUSION_API APFCommand_Points : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Points();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_traces on|off : traces détaillées du mod dans le log */
UCLASS()
class PROJETFUSION_API APFCommand_Traces : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Traces();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_stats : bâtiments du mod posés dans la partie */
UCLASS()
class PROJETFUSION_API APFCommand_Stats : public APFCommandBase
{
	GENERATED_BODY()
public:
	APFCommand_Stats();
	virtual EExecutionStatus PFRun(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};
