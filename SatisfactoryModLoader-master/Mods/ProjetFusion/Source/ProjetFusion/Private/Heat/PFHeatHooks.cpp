#include "Heat/PFHeatHooks.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Patching/NativeHookManager.h"
#include <atomic>

namespace
{
	std::atomic<bool> GShardBonus{ false };

	/** Vrai si la machine est en arrêt de sécurité (vitesse 0). Lu depuis les threads de production. */
	bool IsShutdown(const AFGBuildableFactory* Factory)
	{
		return APFHeatSubsystem::GetSpeedMultiplier(Factory) <= 0.001f;
	}
}

/*
 * Factory_TickProducing est protégée dans les classes du jeu.
 * On prend son adresse depuis une classe dérivée (accès autorisé), sans jamais l'instancier.
 * Le hook réduit le temps écoulé (dt) passé à la production : une machine à 50 % de vitesse
 * avance deux fois moins vite, une machine en arrêt de sécurité n'avance plus.
 */

struct FPFManufacturerHook : public AFGBuildableManufacturer
{
	static void Install()
	{
		AFGBuildableManufacturer* Sample = GetMutableDefault<AFGBuildableManufacturer>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableManufacturer* Self, float Dt)
			{
				const float Multiplier = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Multiplier < 0.999f)
				{
					Scope(Self, Dt * Multiplier);
				}
			});

		// Arrêt de sécurité : la machine ne produit plus du tout (animations, sons et
		// consommation électrique s'arrêtent comme pour une machine sans ingrédients).
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableManufacturer* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

struct FPFExtractorHook : public AFGBuildableResourceExtractor
{
	static void Install()
	{
		AFGBuildableResourceExtractor* Sample = GetMutableDefault<AFGBuildableResourceExtractor>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableResourceExtractor* Self, float Dt)
			{
				const float Multiplier = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Multiplier < 0.999f)
				{
					Scope(Self, Dt * Multiplier);
				}
			});

		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableResourceExtractor* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

/** Le puits de fracturation a sa propre version de CanProduce. */
struct FPFFrackingHook : public AFGBuildableFrackingExtractor
{
	static void Install()
	{
		AFGBuildableFrackingExtractor* Sample = GetMutableDefault<AFGBuildableFrackingExtractor>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFFrackingHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableFrackingExtractor* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

/**
 * Après « Thermodynamique avancée », chaque Power Shard d'overclock donne +100 % au lieu de +50 %.
 * 3 shards permettent donc 400 %, l'équivalent des 6 emplacements prévus,
 * sans toucher à l'interface du jeu (qui n'affiche que 3 emplacements).
 * Le calcul part toujours de la valeur d'origine du jeu : il ne peut pas se cumuler.
 */
struct FPFMaxPotentialHook
{
	static void Install()
	{
		AFGBuildableManufacturer* Sample = GetMutableDefault<AFGBuildableManufacturer>();
		SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableFactory::GetCurrentMaxPotential, Sample,
			[](auto& Scope, const AFGBuildableFactory* Self)
			{
				if (!GShardBonus.load(std::memory_order_relaxed) || !APFHeatSubsystem::IsHeatedMachine(Self)) { return; }
				const float Original = Scope(Self);
				const float Base = Self->GetMaxPotential();
				const float Bonus = FMath::Max(Original - Base, 0.f);
				Scope.Override(Base + Bonus * PFBalance::ShardBonusMultiplier);
			});
	}
};

void PFHeatHooks::SetShardBonus(bool bEnabled)
{
	GShardBonus.store(bEnabled, std::memory_order_relaxed);
}

void PFHeatHooks::Install()
{
	FPFManufacturerHook::Install();
	FPFExtractorHook::Install();
	FPFFrackingHook::Install();
	FPFMaxPotentialHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : hooks de chaleur installés"));
}
