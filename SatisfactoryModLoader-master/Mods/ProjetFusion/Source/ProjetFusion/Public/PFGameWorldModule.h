#pragma once

#include "CoreMinimal.h"
#include "Module/GameWorldModule.h"
#include "PFGameWorldModule.generated.h"

/**
 * Module racine du mod (trouvé automatiquement par SML, pas besoin de Blueprint).
 * Applique les données, puis enregistre jalons, sous-systèmes et commandes.
 */
UCLASS()
class PROJETFUSION_API UPFGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	UPFGameWorldModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};
