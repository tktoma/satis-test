#include "Heat/PFHeatHooks.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Patching/NativeHookManager.h"
#include "Resources/FGPowerShardDescriptor.h"
#include "UObject/UObjectIterator.h"

namespace
{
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
 * Après « Thermodynamique avancée », chaque Power Shard d'overclock donne +100 % au lieu de +50 %
 * (3 shards = 400 %, l'équivalent des 6 emplacements prévus, avec l'interface d'origine à 3 cases).
 *
 * On modifie directement la valeur du shard (mExtraPotential sur l'objet par défaut de sa classe) :
 * le jeu, son interface et sa limite de saisie lisent tous cette valeur, contrairement à un hook
 * sur GetCurrentMaxPotential que le jeu contourne. Appelé sur le thread de jeu.
 */
struct FPFShardAccess : public UFGPowerShardDescriptor
{
	static float& ExtraPotential(UFGPowerShardDescriptor* Shard) { return Shard->*(&FPFShardAccess::mExtraPotential); }
};

void PFHeatHooks::SetShardBonus(bool bEnabled)
{
	// Valeur d'origine de chaque classe de shard, relevée avant toute modification.
	static TMap<TWeakObjectPtr<UClass>, float> Originals;

	// Charge la classe du shard du jeu si elle ne l'est pas encore, puis traite toutes les classes de shards.
	LoadClass<UFGPowerShardDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));

	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Class = *It;
		if (!Class->IsChildOf(UFGPowerShardDescriptor::StaticClass()) || Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
		if (UFGPowerShardDescriptor::GetPowerShardType(Class) != EPowerShardType::PST_Overclock) { continue; }

		UFGPowerShardDescriptor* Shard = Class->GetDefaultObject<UFGPowerShardDescriptor>();
		if (!Shard) { continue; }

		float& Value = FPFShardAccess::ExtraPotential(Shard);
		const float* Known = Originals.Find(Class);
		const float Original = Known ? *Known : Originals.Add(Class, Value);
		Value = bEnabled ? Original * PFBalance::ShardBonusMultiplier : Original;
		UE_LOG(LogProjetFusion, Display, TEXT("Power Shard %s : +%.0f %% par shard"), *Class->GetName(), Value * 100.f);
	}
}

void PFHeatHooks::Install()
{
	FPFManufacturerHook::Install();
	FPFExtractorHook::Install();
	FPFFrackingHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : hooks de chaleur installés"));
}
