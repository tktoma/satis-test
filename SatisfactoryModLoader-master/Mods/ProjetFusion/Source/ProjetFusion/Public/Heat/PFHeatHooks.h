#pragma once

/**
 * Hooks du mod sur les machines du jeu :
 *  - ralentissement des machines trop chaudes (Factory_TickProducing) ;
 *  - arrêt réel pendant l'arrêt de sécurité (CanProduce : animations et conso coupées) ;
 *  - Power Shards renforcés après « Thermodynamique avancée » (GetCurrentMaxPotential).
 */
namespace PFHeatHooks
{
	void Install();

	/** Active le bonus des Power Shards (chaque shard compte double). Appelé par le sous-système de chaleur. */
	void SetShardBonus(bool bEnabled);
}
