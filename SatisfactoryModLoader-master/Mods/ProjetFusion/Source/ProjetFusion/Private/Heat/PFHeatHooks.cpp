#include "Heat/PFHeatHooks.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Patching/NativeHookManager.h"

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
	}
};

void PFHeatHooks::Install()
{
	FPFManufacturerHook::Install();
	FPFExtractorHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : hooks de chaleur installés"));
}
