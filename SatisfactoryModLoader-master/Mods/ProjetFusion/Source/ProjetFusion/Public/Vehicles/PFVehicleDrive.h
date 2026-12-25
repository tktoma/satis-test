#pragma once

#include "CoreMinimal.h"
#include "Resources/FGItemDescriptor.h"

class AFGWheeledVehicle;

/**
 * Véhicules à roues (2026-12-25, tktoma) : quatre recherches ajoutent chacune une vitesse, +25 % de la vitesse max du véhicule, montée et
 * descendue avec deux touches ; une troisième touche lance un turbo de 3 s, seulement sur une batterie photonique.
 * La conduite est calculée sur l'ordinateur du conducteur (comme dans le jeu), la dépense sur l'hôte. L'état est dans APFPlayerBattery.
 */
namespace PFVehicle
{
	/** Ce que le véhicule brûle : la batterie ou le carburant entamé s'il en reste (le jeu le retient et le sauvegarde), sinon la case. */
	struct FFuel
	{
		TSubclassOf<UFGItemDescriptor> Item;
		/** Reste de la pièce entamée et sa contenance (MJ). */
		float ChargeMJ = 0.f;
		float CapacityMJ = 0.f;
		/** Pièces encore dans la case, et leur sorte (pas toujours celle de la pièce entamée). */
		int32 Count = 0;
		TSubclassOf<UFGItemDescriptor> Next;
	};
	FFuel GetFuel(const AFGWheeledVehicle* Vehicle);
	bool NeedsFuel(const AFGWheeledVehicle* Vehicle);
	/** La pièce entamée est une batterie photonique. */
	bool IsPhotonic(const AFGWheeledVehicle* Vehicle);
	/** Consommation à fond (MW) dans cette vitesse, sans le turbo : aller plus vite coûte le carré de la vitesse. */
	float FullThrottleMW(const AFGWheeledVehicle* Vehicle, int32 Gear);
	/** Accélérateur, de 0 à 1. */
	float GetThrottle(const AFGWheeledVehicle* Vehicle);
	/** Évite un plantage d'Unreal quand la physique d'un véhicule est retirée ou refaite. */
	void InstallHooks();
}
