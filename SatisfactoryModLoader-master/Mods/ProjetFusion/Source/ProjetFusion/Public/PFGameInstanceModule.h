#pragma once

#include "CoreMinimal.h"
#include "Module/GameInstanceModule.h"
#include "PFGameInstanceModule.generated.h"

/**
 * Module d'instance de jeu (trouvé automatiquement par SML).
 *  - enregistre l'objet d'appels distants du mod (multijoueur) ;
 *  - ajoute le panneau d'overclock du mod dans celui du jeu, si le réglage du hook existe :
 *    /ProjetFusion/UI/WBH_Overclock (Data Asset « Widget Blueprint Hook Data » créé dans l'éditeur).
 */
UCLASS()
class PROJETFUSION_API UPFGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	UPFGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
