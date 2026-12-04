#include "Content/PFItems.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

void UPFItemBase::PFSetup(const FText& Name, const FText& Desc, EResourceForm Form, EStackSize Stack, const FColor& Color)
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = Form;
	mStackSize = (Form == EResourceForm::RF_SOLID) ? Stack : EStackSize::SS_FLUID;
	// Taille de pile en cache : -1 = « à recalculer » depuis mStackSize au premier usage.
	// Sans ça elle restait à 0 pour nos objets créés en C++ : aucune case ne pouvait les recevoir
	// (ex. la raffinerie bloquée en fin de cycle sur la glace).
	mCachedStackSize = INDEX_NONE;
	mCanBeDiscarded = true;
	if (Form == EResourceForm::RF_LIQUID) { mFluidColor = Color; }
	if (Form == EResourceForm::RF_GAS) { mFluidColor = Color; mGasColor = Color; }
}

void UPFResourceBase::PFSetup(const FText& Name, const FText& Desc, const FLinearColor& PingColor)
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_BIG;
	mCachedStackSize = INDEX_NONE; // voir UPFItemBase::PFSetup
	mCanBeDiscarded = true;
	mPingColor = PingColor;
	mCollectSpeedMultiplier = 1.f;
}

void UPFResourceBase::PFCopyDepositLookFrom(const UFGResourceDescriptor* Source)
{
	if (!Source) { return; }
	// Les champs sont protégés dans la classe du jeu : on passe par la réflexion.
	static const FName Props[] = { TEXT("mDepositMesh"), TEXT("mDepositMaterial"), TEXT("mDecalMaterial"), TEXT("mDecalSize"), TEXT("mCompassTexture"), TEXT("mManualMiningParticle"), TEXT("mFactoryMiningParticle"), TEXT("mDestroyedParticle"), TEXT("mManualMiningAudioName") };
	for (const FName& PropName : Props)
	{
		if (FProperty* Prop = UFGResourceDescriptor::StaticClass()->FindPropertyByName(PropName))
		{
			Prop->CopyCompleteValue_InContainer(this, Source);
		}
	}
}

// ------------------------------------------------------------------ Minerais
UPFDesc_Lithium::UPFDesc_Lithium()
{
	IconName = TEXT("Lithium");
	PFSetup(LOCTEXT("Lithium", "Lithium"),
		LOCTEXT("Lithium_D", "Métal le plus léger. Sert aux batteries et, irradié près d'une centrale à fission, à produire du tritium."),
		FLinearColor(0.85f, 0.85f, 0.95f));
}

UPFDesc_TerresRares::UPFDesc_TerresRares()
{
	IconName = TEXT("TerresRares");
	PFSetup(LOCTEXT("TerresRares", "Terres rares"),
		LOCTEXT("TerresRares_D", "Minerai riche en néodyme, indispensable aux aimants. Un seul gisement connu, dans une zone radioactive."),
		FLinearColor(0.6f, 0.3f, 0.7f));
}

// ------------------------------------------------------------------- Solides
UPFDesc_Laitier::UPFDesc_Laitier()
{
	IconName = TEXT("Laitier");
	PFSetup(LOCTEXT("Laitier", "Laitier"), LOCTEXT("Laitier_D", "Résidu de l'extraction du fer. On en récupère encore un peu de fer, ou on en fait du béton."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_BoueRouge::UPFDesc_BoueRouge()
{
	IconName = TEXT("BoueRouge");
	PFSetup(LOCTEXT("BoueRouge", "Boue rouge"), LOCTEXT("BoueRouge_D", "Déchet de la bauxite. Contient des traces de terres rares, récupérables avec patience."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_Bore::UPFDesc_Bore()
{
	IconName = TEXT("Bore");
	PFSetup(LOCTEXT("Bore", "Bore"), LOCTEXT("Bore_D", "Absorbe les neutrons. Utilisé dans les barres de contrôle et le combustible de fusion."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_Thorium::UPFDesc_Thorium()
{
	IconName = TEXT("Thorium");
	PFSetup(LOCTEXT("Thorium", "Thorium"), LOCTEXT("Thorium_D", "Métal radioactif présent dans les terres rares. Combustible nucléaire alternatif."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	PFSetRadioactive(0.5f);
}

UPFDesc_Glace::UPFDesc_Glace()
{
	IconName = TEXT("Glace");
	PFSetup(LOCTEXT("Glace", "Glace"), LOCTEXT("Glace_D", "Absorbe beaucoup de chaleur en fondant. Refroidissement moyen."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_GlaceCarbonique::UPFDesc_GlaceCarbonique()
{
	IconName = TEXT("GlaceCarbonique");
	PFSetup(LOCTEXT("GlaceCarbonique", "Glace carbonique"), LOCTEXT("GlaceCarbonique_D", "CO2 solide à -78 °C. Se sublime directement en gaz."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_AimantPermanent::UPFDesc_AimantPermanent()
{
	IconName = TEXT("AimantPermanent");
	PFSetup(LOCTEXT("AimantPermanent", "Aimant permanent"), LOCTEXT("AimantPermanent_D", "Aimant au néodyme. Sert à la séparation magnétique et aux machines avancées."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_AimantSupra::UPFDesc_AimantSupra()
{
	IconName = TEXT("AimantSupra");
	PFSetup(LOCTEXT("AimantSupra", "Aimant supraconducteur"), LOCTEXT("AimantSupra_D", "Confine le plasma de fusion. Ne fonctionne que refroidi à l'hélium."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_PastilleFusion::UPFDesc_PastilleFusion()
{
	IconName = TEXT("PastilleFusion");
	PFSetup(LOCTEXT("PastilleFusion", "Pastille de fusion D-T"), LOCTEXT("PastilleFusion_D", "Deutérium et tritium gelés dans une coque de bore. Combustible de la centrale à fusion."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	// 2500 MW pendant 60 s = 150 000 MJ par pastille.
	PFSetEnergy(150000.f);
}

UPFDesc_UraniumEnrichi::UPFDesc_UraniumEnrichi()
{
	IconName = TEXT("UraniumEnrichi");
	PFSetup(LOCTEXT("UraniumEnrichi", "Uranium enrichi"), LOCTEXT("UraniumEnrichi_D", "Uranium enrichi en isotope fissile par centrifugation du gaz UF6."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	PFSetRadioactive(0.75f);
}

// ------------------------------------------------------------------ Liquides
UPFDesc_EauLourde::UPFDesc_EauLourde()
{
	IconName = TEXT("EauLourde");
	PFSetup(LOCTEXT("EauLourde", "Eau lourde"), LOCTEXT("EauLourde_D", "Eau dont l'hydrogène est du deutérium. Rare, excellent fluide de refroidissement."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(70, 110, 200));
}

UPFDesc_AzoteLiquide::UPFDesc_AzoteLiquide()
{
	IconName = TEXT("AzoteLiquide");
	PFSetup(LOCTEXT("AzoteLiquide", "Azote liquide"), LOCTEXT("AzoteLiquide_D", "-196 °C. Le meilleur refroidissement, mais il s'évapore en azote gazeux."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(200, 230, 255));
}

UPFDesc_EauChaude::UPFDesc_EauChaude()
{
	IconName = TEXT("EauChaude");
	PFSetup(LOCTEXT("EauChaude", "Eau chaude"), LOCTEXT("EauChaude_D", "Eau réchauffée par un refroidisseur. À refroidir dans une tour ou à passer dans une turbine."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(230, 120, 60));
}

// ----------------------------------------------------------------------- Gaz
UPFDesc_AirAmbiant::UPFDesc_AirAmbiant()
{
	IconName = TEXT("AirAmbiant");
	PFSetup(LOCTEXT("AirAmbiant", "Air ambiant"), LOCTEXT("AirAmbiant_D", "78 % d'azote, 21 % d'oxygène, 1 % d'argon. À séparer dans la machine de tri."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(220, 230, 240));
}

UPFDesc_Oxygene::UPFDesc_Oxygene()
{
	IconName = TEXT("Oxygene");
	PFSetup(LOCTEXT("Oxygene", "Oxygène"), LOCTEXT("Oxygene_D", "Améliore la fabrication de l'acier."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(120, 190, 255));
}

UPFDesc_Argon::UPFDesc_Argon()
{
	IconName = TEXT("Argon");
	PFSetup(LOCTEXT("Argon", "Argon"), LOCTEXT("Argon_D", "Gaz inerte, protège les soudures."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(190, 120, 255));
}

UPFDesc_GazToxique::UPFDesc_GazToxique()
{
	IconName = TEXT("GazToxique");
	PFSetup(LOCTEXT("GazToxique", "Gaz toxique"), LOCTEXT("GazToxique_D", "Gaz soufré. À traiter dans un laveur pour obtenir de l'acide sulfurique."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(150, 200, 60));
}

UPFDesc_Deuterium::UPFDesc_Deuterium()
{
	IconName = TEXT("Deuterium");
	PFSetup(LOCTEXT("Deuterium", "Deutérium"), LOCTEXT("Deuterium_D", "Hydrogène lourd extrait de l'eau lourde. Carburant de fusion."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 150, 200));
}

UPFDesc_Tritium::UPFDesc_Tritium()
{
	IconName = TEXT("Tritium");
	PFSetup(LOCTEXT("Tritium", "Tritium"), LOCTEXT("Tritium_D", "Hydrogène radioactif produit en irradiant du lithium. Carburant de fusion."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(120, 255, 150));
	PFSetRadioactive(0.1f);
}

UPFDesc_Helium::UPFDesc_Helium()
{
	IconName = TEXT("Helium");
	PFSetup(LOCTEXT("Helium", "Hélium"), LOCTEXT("Helium_D", "Gaz rare. Refroidit les aimants supraconducteurs."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 240, 150));
}

UPFDesc_GazHelium::UPFDesc_GazHelium()
{
	IconName = TEXT("GazHelium");
	PFSetup(LOCTEXT("GazHelium", "Gaz naturel riche en hélium"), LOCTEXT("GazHelium_D", "Mélange de méthane et d'hélium. À séparer dans la machine de tri."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(240, 220, 160));
}

UPFDesc_CO2::UPFDesc_CO2()
{
	IconName = TEXT("CO2");
	PFSetup(LOCTEXT("CO2", "Dioxyde de carbone"), LOCTEXT("CO2_D", "Dégagé par le calcaire. Se transforme en glace carbonique."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(170, 170, 170));
}

UPFDesc_Methane::UPFDesc_Methane()
{
	IconName = TEXT("Methane");
	PFSetup(LOCTEXT("Methane", "Méthane"), LOCTEXT("Methane_D", "Le grisou des mines de charbon. Brûle dans les générateurs à carburant."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(140, 200, 230));
	// Valeur énergétique par m³ (comparable au carburant du jeu, un peu plus faible).
	PFSetEnergy(600.f);
}

UPFDesc_UF6::UPFDesc_UF6()
{
	IconName = TEXT("UF6");
	PFSetup(LOCTEXT("UF6", "Hexafluorure d'uranium"), LOCTEXT("UF6_D", "Uranium sous forme de gaz, prêt pour la centrifugation."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(200, 255, 120));
	PFSetRadioactive(0.2f);
}

#undef LOCTEXT_NAMESPACE
