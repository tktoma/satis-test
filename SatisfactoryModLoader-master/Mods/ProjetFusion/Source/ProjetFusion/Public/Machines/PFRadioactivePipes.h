#pragma once

#include "CoreMinimal.h"
#include "FGConstructDisqualifier.h"
#include "PFRadioactivePipes.generated.h"

class AActor;

/** Refus de démontage : tuyau ou réservoir qui contient un fluide radioactif. */
UCLASS()
class PROJETFUSION_API UPFCDRadioactivePipe : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDRadioactivePipe() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDRadioactivePipe", "Contenu radioactif : faites-le consommer ou stockez-le avant de démonter"); }
};

/**
 * Fluides radioactifs dans les tuyaux, réservoirs, pompes et vannes (2026-12-25, tktoma : « le tritium dans les tuyaux ne fait pas de zone radioactive »,
 * puis « empêche aussi de détruire le tuyau ou de purger »). Le jeu n'a aucun fluide radioactif : ses radiations ne viennent que des inventaires et
 * des tapis. Concernés aujourd'hui : le tritium et l'hexafluorure d'uranium ; tout fluide avec un mRadioactiveDecay l'est automatiquement.
 *
 *  - Zone : des points d'émission le long du tuyau, d'après son contenu (PFBalance::PipeRadiationShare : la paroi en arrête une partie).
 *  - Démontage refusé au-dessus d'un petit reste (PFBalance::RadioactiveResidueM3) ; remplacer un tuyau par un Mk supérieur ou y poser une vanne reste permis.
 *  - Purge refusée par l'hôte, et poignée de purge bloquée dans les fenêtres (UI/PFFlushGuard).
 */
namespace PFRadioactivePipes
{
	void InstallHooks();
	/** Tuyau, réservoir, pompe… (ou plan qui en contient) dont le contenu radioactif interdit le démontage. */
	bool IsLocked(const AActor* Actor);
	/** Purge interdite : ce tuyau, ou son réseau entier, contient encore trop de fluide radioactif. */
	bool IsFlushLocked(const AActor* Actor, bool bNetwork);
}
