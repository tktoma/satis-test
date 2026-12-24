#include "Content/PFAlternates.h"
#include "Core/PFBalance.h"
#include "Content/PFRecipes.h"
#include "Content/PFResearch.h"
#include "FGRecipe.h"
#include "FGSchematic.h"

void UPFAltSchematicBase::PFSetAlternate(const TArray<TSubclassOf<UFGRecipe>>& Recipes, const TArray<TSubclassOf<UFGSchematic>>& Required, const UFGSchematic* Model)
{
	mType = ESchematicType::EST_Alternate;
	mDisplayName = UFGRecipe::GetRecipeName(Recipes[0]);
	mCost.Reset();
	mTimeToComplete = 0.f;
	mUnlocks.Reset();
	mUnlocks.Add(UPFUnlockRecipe::PFCreate(this, Recipes));
	if (Model)
	{
		// Champs protégés d'un autre objet : copie par réflexion.
		for (const TCHAR* Name : { TEXT("mSchematicCategory"), TEXT("mSchematicIcon"), TEXT("mSmallSchematicIcon"), TEXT("mTechTier"), TEXT("mMenuPriority") })
		{
			if (const FProperty* Prop = FindFProperty<FProperty>(UFGSchematic::StaticClass(), Name)) { Prop->CopyCompleteValue_InContainer(this, Model); }
		}
	}
	PFSetDependencies(Required);
}

namespace PFAlternates
{
	struct FEntry
	{
		TSubclassOf<UPFAltSchematicBase> Schematic;
		TArray<TSubclassOf<UFGRecipe>> Recipes;
		TArray<TSubclassOf<UFGSchematic>> Required;
	};

	const UFGSchematic* LoadGameSchematic(const FString& Path)
	{
		UClass* Class = LoadClass<UFGSchematic>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Class);
		if (!Class) { UE_LOG(LogProjetFusion, Warning, TEXT("[Disques durs] introuvable dans le jeu : %s"), *Path); }
		return Class ? Class->GetDefaultObject<UFGSchematic>() : nullptr;
	}

	TSubclassOf<UFGSchematic> Game(const TCHAR* Name)
	{
		const UFGSchematic* Found = LoadGameSchematic(FString::Printf(TEXT("/Game/FactoryGame/Schematics/Progression/%s.%s_C"), Name, Name));
		return Found ? TSubclassOf<UFGSchematic>(Found->GetClass()) : TSubclassOf<UFGSchematic>();
	}

	template<typename T> TSubclassOf<UFGSchematic> Mod() { return TSubclassOf<UFGSchematic>(T::StaticClass()); }
}

#define PF_ALT(Name, ...) { UPFSchematic_Alt##Name::StaticClass(), { UPFRecipe_Alt##Name::StaticClass() }, { __VA_ARGS__ } }
// Avec la recette d'une pièce qui ne sert qu'à des alternatives : comme dans le jeu, le disque dur donne les deux.
#define PF_ALT_WITH(Name, Part, ...) { UPFSchematic_Alt##Name::StaticClass(), { UPFRecipe_Alt##Name::StaticClass(), UPFRecipe_##Part::StaticClass() }, { __VA_ARGS__ } }

void PFAlternates::Apply()
{
	// Une alternative n'entre dans le tirage que si tous ces jalons sont achetés : le premier est celui qui la donnait avant,
	// les autres apportent sa machine ou ses ingrédients (liste calculée depuis les recettes, voir PLAN_CONTENU.md section 12).
	const TArray<FEntry> Entries = {
		// Palier 5
		PF_ALT(CableTorsade, Mod<UPFSchematic_Thermodynamique>(), Game(TEXT("Schematic_4-1")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(FilEtire, Mod<UPFSchematic_Thermodynamique>()),
		PF_ALT(PoutreTrempee, Mod<UPFSchematic_Thermodynamique>(), Game(TEXT("Schematic_4-1")), Game(TEXT("Schematic_5-1"))),
		// Palier 6
		PF_ALT(AcierArc, Mod<UPFSchematic_Gaz>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(BetonGypse, Mod<UPFSchematic_Gaz>(), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(CaoutchoucMethane, Mod<UPFSchematic_Gaz>(), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(FerHydrogene, Mod<UPFSchematic_Gaz>(), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(FerOxygene, Mod<UPFSchematic_Gaz>(), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(FiltreLaine, Mod<UPFSchematic_Gaz>(), Game(TEXT("Schematic_5-2"))),
		// Palier 7
		PF_ALT(AcierOxygene, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(AlcladLithium, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(AlumineEauChaude, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_7-1")), Mod<UPFSchematic_Thermodynamique>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(AluminiumElectrolyse, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(AluminiumOxycoupe, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(BatterieGraphite, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(BatterieLithium, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(BoitierArgon, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(CableSupra, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(CadreComposite, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(CarburantCatalyse, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(CarburantHydrocraquage, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(CarburantSynthese, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT_WITH(CarbureBoreArc, AcideBorique, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(DissipateurArgon, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(DissipateurGraphite, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(EauChaudeCompacte, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(HydrogeneReformage, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(LingotLithiumMethane, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(MoteurAimants, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(OscillateurLithium, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(PlastiqueCO2, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(PlastiqueMethane, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(PoutreArgon, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(QuartzBorosilicate, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(RotorNeodyme, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(SaumureEauChaude, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-1"))),
		PF_ALT(SoufreClaus, Mod<UPFResearch_GazToxique>(), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT_WITH(StatorAimants, BobineAimants, Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-1"))),
		PF_ALT(TuyauOxycoupe, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		PF_ALT_WITH(UniteRadioAimants, BobineAimants, Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_5-2")), Game(TEXT("Schematic_5-1"))),
		// Palier 8
		PF_ALT(AcideOstwald, Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT(AlumineBoue, Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT(BarreControleBore, Game(TEXT("Schematic_8-1")), Mod<UPFSchematic_Chimie>()),
		PF_ALT_WITH(BarreThorium, CelluleThorium, Game(TEXT("Schematic_8-1")), Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-2"))),
		PF_ALT(BarreUranium, Game(TEXT("Schematic_8-1")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT(CadreHelium, Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT(CarburantFusee, Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT_WITH(CelluleBoree, AcideBorique, Mod<UPFSchematic_NucleaireAvance>(), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT_WITH(CellulePlutoniumThorium, CelluleThorium, Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_8-1")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		PF_ALT(DissipateurNitrure, Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Mod<UPFSchematic_Chimie>()),
		PF_ALT(LimiteurNitrure, Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Mod<UPFSchematic_Chimie>()),
		PF_ALT(RefroidissementCarbo, Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(RefroidissementIsole, Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(SupercalculateurRefroidi, Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_7-1"))),
		PF_ALT_WITH(TurbomoteurNeodyme, BobineAimants, Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Mod<UPFSchematic_Chimie>(), Game(TEXT("Schematic_5-2"))),
		PF_ALT_WITH(VerreBorosilicate, AcideBorique, Game(TEXT("Schematic_8-1")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5")), Game(TEXT("Schematic_5-2"))),
		// Palier 9
		PF_ALT(AimantSupraHelium, Mod<UPFSchematic_Fusion>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(AimantSupraSAM, Mod<UPFSchematic_Fusion>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(ChargeNeutronsTritium, Mod<UPFSchematic_HautesEnergies>(), Game(TEXT("Schematic_8-1")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(CristalTempsPlasma, Mod<UPFSchematic_HautesEnergies>(), Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(DiamantGraphite, Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-5"))),
		PF_ALT(EclatExotique, Mod<UPFSchematic_HautesEnergies>(), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(OscillateurThorium, Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(PastilleDD, Mod<UPFSchematic_Fusion>(), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(ProcesseurPhotonique, Mod<UPFSchematic_HautesEnergies>(), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(SingulariteTrouNoir, Mod<UPFSchematic_HautesEnergies>(), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-4")), Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(TritiumPlutonium, Mod<UPFSchematic_Fusion>(), Game(TEXT("Schematic_8-1")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-5")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		PF_ALT(TurbomoteurSupra, Mod<UPFSchematic_Fusion>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_7-1")), Game(TEXT("Schematic_7-5"))),
		// Palier 10
		PF_ALT(BlindageComposite, Mod<UPFSchematic_Magnetisme>(), Game(TEXT("Schematic_9-4")), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1")), Game(TEXT("Schematic_8-1")), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-4")), Game(TEXT("Schematic_8-5"))),
		PF_ALT(PateBlocs, Mod<UPFSchematic_MatiereDegeneree>(), Game(TEXT("Schematic_8-2")), Game(TEXT("Schematic_8-5"))),
		// Palier 11
		PF_ALT(CapsuleIridium, Mod<UPFSchematic_Prospection>(), Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_9-4")), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1"))),
		PF_ALT(EclatStellaire, Mod<UPFSchematic_MateriauxSpatiaux>(), Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_9-4")), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1"))),
		PF_ALT(ExotiqueEtoile, Mod<UPFSchematic_Prospection>(), Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_9-4")), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1"))),
		PF_ALT(PlasmaHelium3, Mod<UPFSchematic_Prospection>(), Mod<UPFSchematic_ThermoAvancee>(), Game(TEXT("Schematic_9-4")), Game(TEXT("Schematic_9-2")), Game(TEXT("Schematic_9-1"))),
	};
	const UFGSchematic* Model = LoadGameSchematic(TEXT("/Game/FactoryGame/Schematics/Alternate/New_Update3/Schematic_Alternate_PureIronIngot.Schematic_Alternate_PureIronIngot_C"));
	for (const FEntry& Entry : Entries)
	{
		GetMutableDefault<UPFAltSchematicBase>(Entry.Schematic)->PFSetAlternate(Entry.Recipes, Entry.Required, Model);
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Disques durs] %d alternatives du mod ajoutées à celles du jeu"), Entries.Num());
}

#undef PF_ALT
#undef PF_ALT_WITH

TArray<TSubclassOf<UFGSchematic>> PFAlternates::AllSchematics()
{
	return {
		UPFSchematic_AltCableTorsade::StaticClass(), UPFSchematic_AltFilEtire::StaticClass(), UPFSchematic_AltPoutreTrempee::StaticClass(), UPFSchematic_AltAcierArc::StaticClass(),
		UPFSchematic_AltBetonGypse::StaticClass(), UPFSchematic_AltCaoutchoucMethane::StaticClass(), UPFSchematic_AltFerHydrogene::StaticClass(), UPFSchematic_AltFerOxygene::StaticClass(),
		UPFSchematic_AltFiltreLaine::StaticClass(), UPFSchematic_AltAcierOxygene::StaticClass(), UPFSchematic_AltAlcladLithium::StaticClass(), UPFSchematic_AltAlumineEauChaude::StaticClass(),
		UPFSchematic_AltAluminiumElectrolyse::StaticClass(), UPFSchematic_AltAluminiumOxycoupe::StaticClass(), UPFSchematic_AltBatterieGraphite::StaticClass(), UPFSchematic_AltBatterieLithium::StaticClass(),
		UPFSchematic_AltBoitierArgon::StaticClass(), UPFSchematic_AltCableSupra::StaticClass(), UPFSchematic_AltCadreComposite::StaticClass(), UPFSchematic_AltCarburantCatalyse::StaticClass(),
		UPFSchematic_AltCarburantHydrocraquage::StaticClass(), UPFSchematic_AltCarburantSynthese::StaticClass(), UPFSchematic_AltCarbureBoreArc::StaticClass(), UPFSchematic_AltDissipateurArgon::StaticClass(),
		UPFSchematic_AltDissipateurGraphite::StaticClass(), UPFSchematic_AltEauChaudeCompacte::StaticClass(), UPFSchematic_AltHydrogeneReformage::StaticClass(), UPFSchematic_AltLingotLithiumMethane::StaticClass(),
		UPFSchematic_AltMoteurAimants::StaticClass(), UPFSchematic_AltOscillateurLithium::StaticClass(), UPFSchematic_AltPlastiqueCO2::StaticClass(), UPFSchematic_AltPlastiqueMethane::StaticClass(),
		UPFSchematic_AltPoutreArgon::StaticClass(), UPFSchematic_AltQuartzBorosilicate::StaticClass(), UPFSchematic_AltRotorNeodyme::StaticClass(), UPFSchematic_AltSaumureEauChaude::StaticClass(),
		UPFSchematic_AltSoufreClaus::StaticClass(), UPFSchematic_AltStatorAimants::StaticClass(), UPFSchematic_AltTuyauOxycoupe::StaticClass(), UPFSchematic_AltUniteRadioAimants::StaticClass(),
		UPFSchematic_AltAcideOstwald::StaticClass(), UPFSchematic_AltAlumineBoue::StaticClass(), UPFSchematic_AltBarreControleBore::StaticClass(), UPFSchematic_AltBarreThorium::StaticClass(),
		UPFSchematic_AltBarreUranium::StaticClass(), UPFSchematic_AltCadreHelium::StaticClass(), UPFSchematic_AltCarburantFusee::StaticClass(), UPFSchematic_AltCelluleBoree::StaticClass(),
		UPFSchematic_AltCellulePlutoniumThorium::StaticClass(), UPFSchematic_AltDissipateurNitrure::StaticClass(), UPFSchematic_AltLimiteurNitrure::StaticClass(), UPFSchematic_AltRefroidissementCarbo::StaticClass(),
		UPFSchematic_AltRefroidissementIsole::StaticClass(), UPFSchematic_AltSupercalculateurRefroidi::StaticClass(), UPFSchematic_AltTurbomoteurNeodyme::StaticClass(), UPFSchematic_AltVerreBorosilicate::StaticClass(),
		UPFSchematic_AltAimantSupraHelium::StaticClass(), UPFSchematic_AltAimantSupraSAM::StaticClass(), UPFSchematic_AltChargeNeutronsTritium::StaticClass(), UPFSchematic_AltCristalTempsPlasma::StaticClass(),
		UPFSchematic_AltDiamantGraphite::StaticClass(), UPFSchematic_AltEclatExotique::StaticClass(), UPFSchematic_AltOscillateurThorium::StaticClass(), UPFSchematic_AltPastilleDD::StaticClass(),
		UPFSchematic_AltProcesseurPhotonique::StaticClass(), UPFSchematic_AltSingulariteTrouNoir::StaticClass(), UPFSchematic_AltTritiumPlutonium::StaticClass(), UPFSchematic_AltTurbomoteurSupra::StaticClass(),
		UPFSchematic_AltBlindageComposite::StaticClass(), UPFSchematic_AltPateBlocs::StaticClass(), UPFSchematic_AltCapsuleIridium::StaticClass(), UPFSchematic_AltEclatStellaire::StaticClass(),
		UPFSchematic_AltExotiqueEtoile::StaticClass(), UPFSchematic_AltPlasmaHelium3::StaticClass(),
	};
}
