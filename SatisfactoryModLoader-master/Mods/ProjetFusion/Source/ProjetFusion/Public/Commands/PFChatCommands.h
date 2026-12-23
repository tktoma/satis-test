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

/** /pf_donner <objet> [quantité] : met des objets dans l'inventaire du joueur (test). Objets du mod ou du jeu, solides seulement. */
UCLASS()
class PROJETFUSION_API APFCommand_Donner : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Donner();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_viser : coordonnées du point visé dans le repère du bâtiment visé (Location / Rotation pour son Blueprint). */
UCLASS()
class PROJETFUSION_API APFCommand_Viser : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Viser();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/**
 * /pf_port [annuler] (17/12) : place le port thermique automatique de la machine visée (et de toutes celles du même type)
 * au point visé, sortie selon la face ; mémorisé dans GameUserSettings.ini. « annuler » : revient à l'emplacement du mod.
 */
UCLASS()
class PROJETFUSION_API APFCommand_Port : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Port();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/**
 * /pf_fluide [secondes|stop] (21/12 : « souci de création de liquide/gaz dans le tuyau Mk3 ») : mesure le réseau de tuyaux
 * visé chaque seconde pendant N secondes (30 par défaut) — contenu total, part des ports de machines, débordements
 * au-delà de ce que le jeu permet, débit au-delà de la limite, limite de débit réelle des tuyaux Mk3 (tuyau / simulation).
 * Réseau fermé (aucune machine) : le contenu total doit rester constant, sinon du fluide est créé ou perdu.
 */
UCLASS()
class PROJETFUSION_API APFCommand_Fluide : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Fluide();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_son [0-400] (23/12) : volume des sons des machines du mod, en % (100 = calé sur les machines du jeu) ; mémorisé dans GameUserSettings.ini. */
UCLASS()
class PROJETFUSION_API APFCommand_Son : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Son();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_retirer [tout] : retire le site ajouté avec /pf_ajouter le plus proche (30 m), ou tous. */
UCLASS()
class PROJETFUSION_API APFCommand_Retirer : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Retirer();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_tp [lithium|terresrares|helium] [numéro] : liste les sites, ou téléporte au-dessus de l'un d'eux. */
UCLASS()
class PROJETFUSION_API APFCommand_Tp : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Tp();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_zone : région de la carte et volumes d'atmosphère (brouillard) où se trouve le joueur. Relevé complet dans le log. */
UCLASS()
class PROJETFUSION_API APFCommand_Zone : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Zone();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_phases [numéro] : phases de l'ascenseur spatial (prototype de l'Arche) ; avec un numéro, passe à cette phase (SAUVEGARDE DE TEST). */
UCLASS()
class PROJETFUSION_API APFCommand_Phases : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Phases();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};

/** /pf_arche [montage|depart|fin|lumiere x] : structure de l'Arche (phase 6), aperçus sans toucher aux phases. */
UCLASS()
class PROJETFUSION_API APFCommand_Arche : public AChatCommandInstance
{
	GENERATED_BODY()
public:
	APFCommand_Arche();
	virtual EExecutionStatus ExecuteCommand_Implementation(class UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label) override;
};
