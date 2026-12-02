#pragma once

/**
 * Hooks du mod sur les machines du jeu :
 *  - ralentissement des machines trop chaudes (Factory_TickProducing) ;
 *  - arrêt réel pendant l'arrêt de sécurité (CanProduce : animations et conso coupées).
 */
namespace PFHeatHooks
{
	void Install();
}
