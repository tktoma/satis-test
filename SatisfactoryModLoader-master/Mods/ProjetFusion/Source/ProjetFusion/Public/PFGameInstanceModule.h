#pragma once

#include "CoreMinimal.h"
#include "Module/GameInstanceModule.h"
#include "PFGameInstanceModule.generated.h"

/**
 * Module d'instance de jeu (trouvé automatiquement par SML).
 *  - enregistre l'objet d'appels distants du mod (multijoueur) ;
 *  - ajoute le panneau d'overclock du mod (UPFOverclockWidget, tout en C++) dans celui du jeu ;
 *  - ajoute le panneau de la centrale à fusion si /ProjetFusion/UI/WBH_Fusion existe.
 */
UCLASS()
class PROJETFUSION_API UPFGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	UPFGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
