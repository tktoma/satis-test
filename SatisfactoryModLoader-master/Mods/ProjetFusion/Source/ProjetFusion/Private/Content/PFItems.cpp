#include "Content/PFItems.h"
#include "Core/PFBalance.h"

#include "Engine/StaticMesh.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

void UPFItemBase::PFSetConveyorMesh(UStaticMesh* Mesh) { mConveyorMesh = Mesh; }
void UPFResourceBase::PFSetConveyorMesh(UStaticMesh* Mesh) { mConveyorMesh = Mesh; }

void UPFItemBase::PFSetup(const FText& Name, const FText& Desc, EResourceForm Form, EStackSize Stack, const FColor& Color, uint8 Glow)
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = Form;
	mStackSize = (Form == EResourceForm::RF_SOLID) ? Stack : EStackSize::SS_FLUID;
	// Taille de pile en cache (refixée au démarrage de la partie, voir FPFContent::Apply).
	mCachedStackSize = PFStackSizeValue(mStackSize);
	mCanBeDiscarded = true;
	// L'alpha n'est pas la transparence : c'est la lueur de l'indicateur des tuyaux (MM_PipeIndicator_01 : LiquidColorEmissive,
	// GasColorEmissive). Un FColor(r, g, b) vaut 255 : tout brillait et virait au jaune pâle (25/12, hélium et méthane confondus).
	// Le jeu met 0 presque partout, 150 au plus et environ quatre fois moins pour la couleur du gaz.
	if (Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS) { mFluidColor = FColor(Color.R, Color.G, Color.B, Glow); }
	if (Form == EResourceForm::RF_GAS) { mGasColor = FColor(Color.R, Color.G, Color.B, static_cast<uint8>(Glow / 4)); }
}

void UPFResourceBase::PFSetup(const FText& Name, const FText& Desc, const FLinearColor& PingColor)
{
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_BIG;
	mCachedStackSize = PFStackSizeValue(mStackSize); // voir UPFItemBase::PFSetup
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
		LOCTEXT("Lithium_D", "Métal le plus léger. Sert aux batteries et, dans la chambre d'irradiation, à produire du tritium."),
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
	// Faiblement radioactif (minerai d'uranium du jeu : 15, cellule d'uranium : 0,5).
	PFSetRadioactive(PFBalance::Radio_Thorium);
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
	PFSetEnergy(PFBalance::FusionPelletEnergyMJ);
}

UPFDesc_UraniumEnrichi::UPFDesc_UraniumEnrichi()
{
	IconName = TEXT("UraniumEnrichi");
	PFSetup(LOCTEXT("UraniumEnrichi", "Uranium enrichi"), LOCTEXT("UraniumEnrichi_D", "Uranium enrichi en isotope fissile par centrifugation du gaz UF6."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	// Plus radioactif que le minerai (15) : la combinaison anti-radiations devient utile.
	PFSetRadioactive(PFBalance::Radio_UraniumEnrichi);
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
	PFSetup(LOCTEXT("AzoteLiquide", "Azote liquide"), LOCTEXT("AzoteLiquide_D", "-196 °C. Le meilleur refroidissement, mais il s'évapore en azote gazeux."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(165, 230, 255));
}

UPFDesc_EauChaude::UPFDesc_EauChaude()
{
	IconName = TEXT("EauChaude");
	PFSetup(LOCTEXT("EauChaude", "Eau chaude"), LOCTEXT("EauChaude_D", "Eau réchauffée par un refroidisseur. À refroidir dans une tour ou à passer dans une turbine."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(255, 140, 120));
}

// ----------------------------------------------------------------------- Gaz
UPFDesc_AirAmbiant::UPFDesc_AirAmbiant()
{
	IconName = TEXT("AirAmbiant");
	PFSetup(LOCTEXT("AirAmbiant", "Air ambiant"), LOCTEXT("AirAmbiant_D", "78 % d'azote, 21 % d'oxygène, 1 % d'argon. La machine de tri en extrait l'oxygène et l'argon ; l'azote s'échappe."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(225, 238, 250));
}

UPFDesc_Oxygene::UPFDesc_Oxygene()
{
	IconName = TEXT("Oxygene");
	PFSetup(LOCTEXT("Oxygene", "Oxygène"), LOCTEXT("Oxygene_D", "Comburant : améliore l'acier, l'oxycoupage de l'aluminium et les carburants."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(60, 150, 255));
}

// ============================================ Pièces de l'Arche (prototype, 2026-12-11)
UPFDesc_ArcheCoque::UPFDesc_ArcheCoque()
{
	IconName = TEXT("ArcheCoque");
	PFSetup(LOCTEXT("ArcheCoque", "Section de coque de l'Arche"), LOCTEXT("ArcheCoque_D", "Pièce de l'Arche : une section de coque en alliage iridium-neutronium. À livrer par l'ascenseur spatial."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_ArchePropulseur::UPFDesc_ArchePropulseur()
{
	IconName = TEXT("ArchePropulseur");
	PFSetup(LOCTEXT("ArchePropulseur", "Propulseur à antimatière"), LOCTEXT("ArchePropulseur_D", "Pièce de l'Arche : propulseur alimenté par des charges d'antimatière. À livrer par l'ascenseur spatial."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_ArcheMoteur::UPFDesc_ArcheMoteur()
{
	IconName = TEXT("ArcheMoteur");
	PFSetup(LOCTEXT("ArcheMoteur", "Moteur à distorsion à singularité"), LOCTEXT("ArcheMoteur_D", "Pièce de l'Arche : un trou noir encapsulé tenu par des stabilisateurs de champ. À livrer par l'ascenseur spatial."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_ArcheCoeur::UPFDesc_ArcheCoeur()
{
	IconName = TEXT("ArcheCoeur");
	PFSetup(LOCTEXT("ArcheCoeur", "Cœur d'IA chronique"), LOCTEXT("ArcheCoeur_D", "Pièce de l'Arche : l'intelligence qui pilotera le voyage. À livrer par l'ascenseur spatial."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

// ============================================ Palier « Hautes énergies » (2026-12-11 soir)
UPFDesc_MatiereExotique::UPFDesc_MatiereExotique()
{
	IconName = TEXT("MatiereExotique");
	PFSetup(LOCTEXT("MatiereExotique", "Matière exotique"), LOCTEXT("MatiereExotique_D", "Matière à densité d'énergie négative, tirée du SAM et des cristaux de matière noire dans l'accélérateur. Elle ressort aussi de la formation d'un trou noir."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_ChargeNeutrons::UPFDesc_ChargeNeutrons()
{
	IconName = TEXT("ChargeNeutrons");
	PFSetup(LOCTEXT("ChargeNeutrons", "Charge de neutrons"), LOCTEXT("ChargeNeutrons_D", "Source de neutrons compacte : plasma d'hydrogène bombardé dans une barre de contrôle. Sert aux émetteurs laser, aux barres de ficsonium et aux bombes à neutrons."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_CapsuleTrouNoir::UPFDesc_CapsuleTrouNoir()
{
	IconName = TEXT("CapsuleTrouNoir");
	PFSetup(LOCTEXT("CapsuleTrouNoir", "Capsule à trou noir"), LOCTEXT("CapsuleTrouNoir_D", "Enceinte de confinement : aimants supraconducteurs et stabilisateur de plasma autour d'un cœur de ficsite."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_TrouNoir::UPFDesc_TrouNoir()
{
	IconName = TEXT("TrouNoir");
	PFSetup(LOCTEXT("TrouNoir", "Trou noir"), LOCTEXT("TrouNoir_D", "DANGER : trou noir nu, extrêmement instable. Ne pas porter, ne pas s'approcher à moins de 5 m (aspiration). À encapsuler sans attendre."), EResourceForm::RF_SOLID, EStackSize::SS_ONE);
	PFSetRadioactive(PFBalance::Radio_TrouNoir);
}

UPFDesc_TrouNoirEncapsule::UPFDesc_TrouNoirEncapsule()
{
	IconName = TEXT("TrouNoirEncapsule");
	PFSetup(LOCTEXT("TrouNoirEncapsule", "Trou noir encapsulé"), LOCTEXT("TrouNoirEncapsule_D", "Trou noir maintenu dans sa capsule. Source d'énergie et de gravité pour les machines laser."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_EmetteurLaser::UPFDesc_EmetteurLaser()
{
	IconName = TEXT("EmetteurLaser");
	PFSetup(LOCTEXT("EmetteurLaser", "Émetteur laser"), LOCTEXT("EmetteurLaser_D", "Cristal de diamant pompé par une charge de neutrons. Cœur des foreuses et extracteurs laser."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_BatteriePhotonique::UPFDesc_BatteriePhotonique()
{
	IconName = TEXT("BatteriePhotonique");
	PFSetup(LOCTEXT("BatteriePhotonique", "Batterie photonique"), LOCTEXT("BatteriePhotonique_D", "Batterie gorgée de matière photonique excitée : 4 fois l'énergie d'une batterie classique."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	mEnergyValue = PFBalance::BatteriePhotoniqueMJ;
}

UPFDesc_Plasma::UPFDesc_Plasma()
{
	IconName = TEXT("Plasma");
	PFSetup(LOCTEXT("Plasma", "Plasma"), LOCTEXT("Plasma_D", "Hydrogène ionisé par le SAM dans le convertisseur. Matière première des charges de neutrons."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 90, 220), 150);
}

// 2026-12-11 : hydrogène (électrolyse de l'eau) et ammoniac (procédé Haber-Bosch)
UPFDesc_Hydrogene::UPFDesc_Hydrogene()
{
	IconName = TEXT("Hydrogene");
	PFSetup(LOCTEXT("Hydrogene", "Hydrogène"), LOCTEXT("Hydrogene_D", "Gaz très léger, obtenu par électrolyse de l'eau. Sert à l'ammoniac, à l'hydrocraquage du résidu de pétrole lourd et au plasma."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 238, 240));
}

UPFDesc_Ammoniac::UPFDesc_Ammoniac()
{
	IconName = TEXT("Ammoniac");
	PFSetup(LOCTEXT("Ammoniac", "Ammoniac"), LOCTEXT("Ammoniac_D", "Hydrogène + azote (procédé Haber-Bosch). Brûlé avec de l'oxygène, il donne de l'acide nitrique (procédé Ostwald). Bon réfrigérant : il tourne presque sans perte dans un refroidisseur."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(125, 195, 165));
}

UPFDesc_Argon::UPFDesc_Argon()
{
	IconName = TEXT("Argon");
	PFSetup(LOCTEXT("Argon", "Argon"), LOCTEXT("Argon_D", "Gaz inerte, protège les soudures."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(175, 105, 255));
}

UPFDesc_GazToxique::UPFDesc_GazToxique()
{
	IconName = TEXT("GazToxique");
	PFSetup(LOCTEXT("GazToxique", "Gaz toxique"), LOCTEXT("GazToxique_D", "Gaz soufré. Lavé au mélangeur, il donne de l'acide sulfurique ; avec de l'oxygène, du soufre."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(135, 195, 40));
}

UPFDesc_Deuterium::UPFDesc_Deuterium()
{
	IconName = TEXT("Deuterium");
	PFSetup(LOCTEXT("Deuterium", "Deutérium"), LOCTEXT("Deuterium_D", "Hydrogène lourd extrait de l'eau lourde. Carburant de fusion."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 130, 185));
}

UPFDesc_Tritium::UPFDesc_Tritium()
{
	IconName = TEXT("Tritium");
	PFSetup(LOCTEXT("Tritium", "Tritium"), LOCTEXT("Tritium_D", "Hydrogène radioactif produit en irradiant du lithium. Carburant de fusion."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(120, 255, 150), 60);
	PFSetRadioactive(0.1f);
}

UPFDesc_Helium::UPFDesc_Helium()
{
	IconName = TEXT("Helium");
	PFSetup(LOCTEXT("Helium", "Hélium"), LOCTEXT("Helium_D", "Gaz rare. Refroidit les aimants supraconducteurs."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 205, 0));
}

UPFDesc_GazHelium::UPFDesc_GazHelium()
{
	IconName = TEXT("GazHelium");
	PFSetup(LOCTEXT("GazHelium", "Gaz naturel riche en hélium"), LOCTEXT("GazHelium_D", "Mélange de méthane et d'hélium. À séparer dans la machine de tri."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(158, 122, 62));
}

UPFDesc_CO2::UPFDesc_CO2()
{
	IconName = TEXT("CO2");
	PFSetup(LOCTEXT("CO2", "Dioxyde de carbone"), LOCTEXT("CO2_D", "Dégagé par le calcaire. Se transforme en glace carbonique."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(120, 132, 150));
}

UPFDesc_Methane::UPFDesc_Methane()
{
	IconName = TEXT("Methane");
	PFSetup(LOCTEXT("Methane", "Méthane"), LOCTEXT("Methane_D", "Le grisou des mines de charbon. Brûle dans les générateurs à carburant."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(22, 128, 126));
	// Énergie par unité du jeu (1 m³ = 1000 unités) : le carburant du jeu vaut 0,75 (750 MJ/m³).
	// Corrigé le 2026-12-10 : 600 par unité donnait 600 000 MJ/m³.
	PFSetEnergy(PFBalance::MethaneEnergyMJPerM3 / 1000.f);
}

UPFDesc_UF6::UPFDesc_UF6()
{
	IconName = TEXT("UF6");
	PFSetup(LOCTEXT("UF6", "Hexafluorure d'uranium"), LOCTEXT("UF6_D", "Uranium sous forme de gaz, prêt pour la centrifugation."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(138, 158, 82));
	PFSetRadioactive(0.2f);
}

// ------------------------------------- Produits transformés (2026-12-10, plan de contenu)
UPFDesc_CarbonateLithium::UPFDesc_CarbonateLithium()
{
	IconName = TEXT("CarbonateLithium");
	PFSetup(LOCTEXT("CarbonateLithium", "Carbonate de lithium"), LOCTEXT("CarbonateLithium_D", "Poudre blanche précipitée de la saumure par le CO2. Sert aux batteries."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_LingotLithium::UPFDesc_LingotLithium()
{
	IconName = TEXT("LingotLithium");
	PFSetup(LOCTEXT("LingotLithium", "Lingot de lithium"), LOCTEXT("LingotLithium_D", "Lithium métallique. Irradié dans la chambre d'irradiation, il donne du tritium."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_OxydeTerresRares::UPFDesc_OxydeTerresRares()
{
	IconName = TEXT("OxydeTerresRares");
	PFSetup(LOCTEXT("OxydeTerresRares", "Oxyde de terres rares"), LOCTEXT("OxydeTerresRares_D", "Terres rares purifiées. Entre dans les connecteurs haute vitesse et le néodyme."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_LingotNeodyme::UPFDesc_LingotNeodyme()
{
	IconName = TEXT("LingotNeodyme");
	PFSetup(LOCTEXT("LingotNeodyme", "Lingot de néodyme"), LOCTEXT("LingotNeodyme_D", "Alliage néodyme-fer. Base des aimants permanents."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_CarbureBore::UPFDesc_CarbureBore()
{
	IconName = TEXT("CarbureBore");
	PFSetup(LOCTEXT("CarbureBore", "Carbure de bore"), LOCTEXT("CarbureBore_D", "Céramique très dure qui absorbe les neutrons. Sert aux barres de contrôle."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_CelluleThorium::UPFDesc_CelluleThorium()
{
	IconName = TEXT("CelluleThorium");
	PFSetup(LOCTEXT("CelluleThorium", "Cellule de thorium encastrée"), LOCTEXT("CelluleThorium_D", "Thorium enfermé dans du béton. Combustible des barres au thorium."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
	PFSetRadioactive(PFBalance::Radio_CelluleThorium);
}

UPFDesc_Gypse::UPFDesc_Gypse()
{
	IconName = TEXT("Gypse");
	PFSetup(LOCTEXT("Gypse", "Gypse"), LOCTEXT("Gypse_D", "Résidu du lavage des gaz soufrés au calcaire. Durcit le béton."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_VerreNucleaire::UPFDesc_VerreNucleaire()
{
	IconName = TEXT("VerreNucleaire");
	PFSetup(LOCTEXT("VerreNucleaire", "Bloc de verre nucléaire"), LOCTEXT("VerreNucleaire_D", "Déchets nucléaires vitrifiés : stables, peu radioactifs, et acceptés par le puits AWESOME."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	PFSetRadioactive(PFBalance::Radio_VerreNucleaire);
}

// ------------------------------------------- Liquides transformés (2026-12-10)
UPFDesc_SaumureLithium::UPFDesc_SaumureLithium()
{
	IconName = TEXT("SaumureLithium");
	PFSetup(LOCTEXT("SaumureLithium", "Saumure de lithium"), LOCTEXT("SaumureLithium_D", "Lithium dissous dans l'acide. Le CO2 en précipite le carbonate."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(250, 185, 205));
}

UPFDesc_SolutionTerresRares::UPFDesc_SolutionTerresRares()
{
	IconName = TEXT("SolutionTerresRares");
	PFSetup(LOCTEXT("SolutionTerresRares", "Solution de terres rares"), LOCTEXT("SolutionTerresRares_D", "Terres rares dissoutes dans l'acide sulfurique. À calciner en oxyde."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(160, 90, 175));
}

UPFDesc_AcideBorique::UPFDesc_AcideBorique()
{
	IconName = TEXT("AcideBorique");
	PFSetup(LOCTEXT("AcideBorique", "Acide borique"), LOCTEXT("AcideBorique_D", "Bore dissous dans l'eau. Modère la fission dans les cellules d'uranium."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(200, 255, 100));
}

UPFDesc_CarburantOxygene::UPFDesc_CarburantOxygene()
{
	IconName = TEXT("CarburantOxygene");
	PFSetup(LOCTEXT("CarburantOxygene", "Carburant oxygéné"), LOCTEXT("CarburantOxygene_D", "Carburant enrichi en oxygène : brûle mieux. Accepté par le générateur à carburant, et en bidon par les véhicules et le jetpack."), EResourceForm::RF_LIQUID, EStackSize::SS_FLUID, FColor(255, 75, 55));
	PFSetEnergy(PFBalance::CarburantOxygeneEnergyMJPerM3 / 1000.f);
}

// ------------------------------ Équilibrage du 2026-12-11 (validé par tktoma à 00:25)
// ------------------------------ Pièces réutilisées et bidon (2026-12-24, demande de tktoma : se rapprocher du jeu, qui réutilise ses pièces)
UPFDesc_BidonCarburantOxygene::UPFDesc_BidonCarburantOxygene()
{
	IconName = TEXT("BidonCarburantOxygene");
	PFSetup(LOCTEXT("BidonCarbOxy", "Carburant oxygéné conditionné"), LOCTEXT("BidonCarbOxy_D", "Carburant oxygéné en bidon. Pour les véhicules et le jetpack : plus d'énergie que le carburant ordinaire."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
	PFSetEnergy(PFBalance::CarburantOxygeneEnergyMJPerM3);
}

UPFDesc_ElectrodeGraphite::UPFDesc_ElectrodeGraphite()
{
	IconName = TEXT("ElectrodeGraphite");
	PFSetup(LOCTEXT("ElectrodeGraphite", "Électrode en graphite"), LOCTEXT("ElectrodeGraphite_D", "Graphite pressé autour d'une tige de cuivre. Supporte un arc électrique : acier, aluminium, carbure de bore, électrolyseur."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_PlaqueComposite::UPFDesc_PlaqueComposite()
{
	IconName = TEXT("PlaqueComposite");
	PFSetup(LOCTEXT("PlaqueComposite", "Plaque composite"), LOCTEXT("PlaqueComposite_D", "Tôle Alclad renforcée au carbure de bore. Légère, très dure, et elle arrête les neutrons : outils de foreuse, blindages, cadres."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_BobineAimants::UPFDesc_BobineAimants()
{
	IconName = TEXT("BobineAimants");
	PFSetup(LOCTEXT("BobineAimants", "Bobine à aimants"), LOCTEXT("BobineAimants_D", "Aimants permanents bobinés de cuivre. Le cœur des moteurs les plus compacts."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_MethaneBrut::UPFDesc_MethaneBrut()
{
	IconName = TEXT("MethaneBrut");
	PFSetup(LOCTEXT("MethaneBrut", "Méthane brut"), LOCTEXT("MethaneBrut_D", "Méthane humide et soufré, tel qu'il sort du marais ou de la mine. Ne brûle pas : à épurer à la raffinerie avec du calcaire."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(98, 96, 34));
}

UPFDesc_DechetsIrradies::UPFDesc_DechetsIrradies()
{
	IconName = TEXT("DechetsIrradies");
	PFSetup(LOCTEXT("DechetsIrradies", "Déchets irradiés"), LOCTEXT("DechetsIrradies_D", "Déchets d'uranium épuisés par la chambre d'irradiation. Ne donnent plus que la moitié du plutonium ; peuvent être vitrifiés."), EResourceForm::RF_SOLID, EStackSize::SS_HUGE);
	PFSetRadioactive(PFBalance::Radio_DechetsIrradies);
}

UPFDesc_TigeCuivre::UPFDesc_TigeCuivre()
{
	IconName = TEXT("TigeCuivre");
	PFSetup(LOCTEXT("TigeCuivre", "Tige de cuivre"), LOCTEXT("TigeCuivre_D", "Barre de cuivre massif : le cœur des câbles thermiques."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_Graphite::UPFDesc_Graphite()
{
	IconName = TEXT("Graphite");
	PFSetup(LOCTEXT("Graphite", "Graphite"), LOCTEXT("Graphite_D", "Carbone cristallisé tiré du coke de pétrole. Conduit très bien la chaleur."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_LaineRoche::UPFDesc_LaineRoche()
{
	IconName = TEXT("LaineRoche");
	PFSetup(LOCTEXT("LaineRoche", "Laine de roche"), LOCTEXT("LaineRoche_D", "Fibres de laitier fondu : isole de la chaleur et filtre l'air."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_StabilisateurPlasma::UPFDesc_StabilisateurPlasma()
{
	IconName = TEXT("StabilisateurPlasma");
	PFSetup(LOCTEXT("StabilisateurPlasma", "Stabilisateur de plasma"), LOCTEXT("StabilisateurPlasma_D", "Anneau d'aimants supraconducteurs gainé de nitrure de bore : tient le plasma loin des parois. Pièce maîtresse de la centrale à fusion."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_NitrureBore::UPFDesc_NitrureBore()
{
	IconName = TEXT("NitrureBore");
	PFSetup(LOCTEXT("NitrureBore", "Nitrure de bore"), LOCTEXT("NitrureBore_D", "Céramique blanche qui conduit la chaleur comme un métal, sans conduire l'électricité. Gaine des câbles thermiques Mk3."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

// --------------------------------- Fluides conditionnés (conditionneur du jeu, 2026-12-10)
UPFDesc_BidonOxygene::UPFDesc_BidonOxygene()
{
	IconName = TEXT("BidonOxygene");
	PFSetup(LOCTEXT("BidonOxygene", "Oxygène conditionné"), LOCTEXT("BidonOxygene_D", "Oxygène sous pression dans une bouteille de gaz."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BidonArgon::UPFDesc_BidonArgon()
{
	IconName = TEXT("BidonArgon");
	PFSetup(LOCTEXT("BidonArgon", "Argon conditionné"), LOCTEXT("BidonArgon_D", "Argon sous pression dans une bouteille de gaz."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BidonMethane::UPFDesc_BidonMethane()
{
	IconName = TEXT("BidonMethane");
	PFSetup(LOCTEXT("BidonMethane", "Méthane conditionné"), LOCTEXT("BidonMethane_D", "Méthane sous pression dans une bouteille de gaz."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BidonHelium::UPFDesc_BidonHelium()
{
	IconName = TEXT("BidonHelium");
	PFSetup(LOCTEXT("BidonHelium", "Hélium conditionné"), LOCTEXT("BidonHelium_D", "Hélium sous pression dans une bouteille de gaz."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BidonDeuterium::UPFDesc_BidonDeuterium()
{
	IconName = TEXT("BidonDeuterium");
	PFSetup(LOCTEXT("BidonDeuterium", "Deutérium conditionné"), LOCTEXT("BidonDeuterium_D", "Deutérium sous pression dans une bouteille de gaz."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BidonTritium::UPFDesc_BidonTritium()
{
	IconName = TEXT("BidonTritium");
	PFSetup(LOCTEXT("BidonTritium", "Tritium conditionné"), LOCTEXT("BidonTritium_D", "Tritium sous pression dans une bouteille de gaz. Radioactif."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	PFSetRadioactive(PFBalance::Radio_BidonTritium);
}

UPFDesc_BidonAzoteLiquide::UPFDesc_BidonAzoteLiquide()
{
	IconName = TEXT("BidonAzoteLiquide");
	PFSetup(LOCTEXT("BidonAzoteLiquide", "Azote liquide conditionné"), LOCTEXT("BidonAzoteLiquide_D", "Azote liquide dans un bidon isolé."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BidonEauLourde::UPFDesc_BidonEauLourde()
{
	IconName = TEXT("BidonEauLourde");
	PFSetup(LOCTEXT("BidonEauLourde", "Eau lourde conditionnée"), LOCTEXT("BidonEauLourde_D", "Eau lourde dans un bidon."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}


// ============================================ Paliers 10 et 11 (2026-12-12)
UPFDesc_PlasmaQG::UPFDesc_PlasmaQG()
{
	IconName = TEXT("PlasmaQG");
	PFSetup(LOCTEXT("PlasmaQG", "Plasma quark-gluon"), LOCTEXT("PlasmaQG_D", "État de la matière d'avant les atomes, obtenu en comprimant du plasma avec une charge de neutrons dans l'accumulateur. Base du neutronium, des monopôles et de la matière étrange."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(255, 160, 70), 150);
}

UPFDesc_BlocCompresse::UPFDesc_BlocCompresse()
{
	IconName = TEXT("BlocCompresse");
	PFSetup(LOCTEXT("BlocCompresse", "Bloc de matière compressée"), LOCTEXT("BlocCompresse_D", "Cent minerais écrasés en un seul bloc. Matière première du neutronium."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_Neutronium::UPFDesc_Neutronium()
{
	IconName = TEXT("Neutronium");
	PFSetup(LOCTEXT("Neutronium", "Neutronium"), LOCTEXT("Neutronium_D", "Matière faite uniquement de neutrons, d'une densité absurde. Coques, plaques et monopôles."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_PlaqueNeutronium::UPFDesc_PlaqueNeutronium()
{
	IconName = TEXT("PlaqueNeutronium");
	PFSetup(LOCTEXT("PlaqueNeutronium", "Plaque de neutronium"), LOCTEXT("PlaqueNeutronium_D", "Poutres encastrées plaquées de neutronium : le blindage des machines de fin de partie."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_Monopole::UPFDesc_Monopole()
{
	IconName = TEXT("Monopole");
	PFSetup(LOCTEXT("Monopole", "Monopôle magnétique"), LOCTEXT("Monopole_D", "Aimant à un seul pôle, créé dans l'accélérateur. Bobines monopolaires et moteur à distorsion."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_BobineMonopolaire::UPFDesc_BobineMonopolaire()
{
	IconName = TEXT("BobineMonopolaire");
	PFSetup(LOCTEXT("BobineMonopolaire", "Bobine monopolaire"), LOCTEXT("BobineMonopolaire_D", "Bobine bâtie autour d'un monopôle : champ magnétique sans retour, pour les stabilisateurs de champ et les propulseurs."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_MatiereEtrange::UPFDesc_MatiereEtrange()
{
	IconName = TEXT("MatiereEtrange");
	PFSetup(LOCTEXT("MatiereEtrange", "Matière étrange"), LOCTEXT("MatiereEtrange_D", "Matière à quarks étranges, stable par miracle. Ne se propage pas. Blindages et processeurs à quarks."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_BlindageEtrange::UPFDesc_BlindageEtrange()
{
	IconName = TEXT("BlindageEtrange");
	PFSetup(LOCTEXT("BlindageEtrange", "Blindage étrange"), LOCTEXT("BlindageEtrange_D", "Plaques de neutronium liées par de la matière étrange. Coque de l'Arche."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_ProcesseurQuarks::UPFDesc_ProcesseurQuarks()
{
	IconName = TEXT("ProcesseurQuarks");
	PFSetup(LOCTEXT("ProcesseurQuarks", "Processeur à quarks"), LOCTEXT("ProcesseurQuarks_D", "Calcul dans la matière étrange elle-même. Cœur d'IA chronique."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_StabilisateurChamp::UPFDesc_StabilisateurChamp()
{
	IconName = TEXT("StabilisateurChamp");
	PFSetup(LOCTEXT("StabilisateurChamp", "Stabilisateur de champ"), LOCTEXT("StabilisateurChamp_D", "Bobines monopolaires et stabilisateur de plasma autour d'un trou noir encapsulé : tient un champ de distorsion."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_Iridium::UPFDesc_Iridium()
{
	IconName = TEXT("Iridium");
	PFSetup(LOCTEXT("Iridium", "Iridium"), LOCTEXT("Iridium_D", "Métal rare rapporté par les sondes d'extraction. Alliage iridium-neutronium."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_PoussiereEtoile::UPFDesc_PoussiereEtoile()
{
	IconName = TEXT("PoussiereEtoile");
	PFSetup(LOCTEXT("PoussiereEtoile", "Poussière d'étoile"), LOCTEXT("PoussiereEtoile_D", "Poussière interstellaire rapportée par les sondes. Cristal stellaire."), EResourceForm::RF_SOLID, EStackSize::SS_BIG);
}

UPFDesc_Helium3::UPFDesc_Helium3()
{
	IconName = TEXT("Helium3");
	PFSetup(LOCTEXT("Helium3", "Hélium-3"), LOCTEXT("Helium3_D", "Isotope léger de l'hélium, rapporté par les sondes. Pastilles D-³He pour la centrale à fusion."), EResourceForm::RF_GAS, EStackSize::SS_FLUID, FColor(205, 255, 232));
}

UPFDesc_AlliageIrNeutronium::UPFDesc_AlliageIrNeutronium()
{
	IconName = TEXT("AlliageIrNeutronium");
	PFSetup(LOCTEXT("AlliageIrNeutronium", "Alliage iridium-neutronium"), LOCTEXT("AlliageIrNeutronium_D", "Alliage de coque de l'Arche et de ses propulseurs."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_CristalStellaire::UPFDesc_CristalStellaire()
{
	IconName = TEXT("CristalStellaire");
	PFSetup(LOCTEXT("CristalStellaire", "Cristal stellaire"), LOCTEXT("CristalStellaire_D", "Poussière d'étoile cristallisée autour d'un cristal de temps dans le plasma quark-gluon. Cœur d'IA chronique."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_PastilleDHe3::UPFDesc_PastilleDHe3()
{
	IconName = TEXT("PastilleDHe3");
	PFSetup(LOCTEXT("PastilleDHe3", "Pastille D-³He"), LOCTEXT("PastilleDHe3_D", "Combustible haut de gamme de la centrale à fusion : deux fois plus d'énergie que la pastille D-T, et des aimants usés deux fois moins vite (presque pas de neutrons)."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
	PFSetEnergy(PFBalance::FusionDHe3EnergyMJ);
}

UPFDesc_Antimatiere::UPFDesc_Antimatiere()
{
	IconName = TEXT("Antimatiere");
	PFSetup(LOCTEXT("Antimatiere", "Antimatière"), LOCTEXT("Antimatiere_D", "Matière inverse : au contact de la matière, tout disparaît dans un éclair. Se stocke dans un piège magnétique."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_ChargePropulsion::UPFDesc_ChargePropulsion()
{
	IconName = TEXT("ChargePropulsion");
	PFSetup(LOCTEXT("ChargePropulsion", "Charge de propulsion"), LOCTEXT("ChargePropulsion_D", "Antimatière confinée entre deux plaques de neutronium : le carburant du propulseur de l'Arche."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_CapsuleOrbitale::UPFDesc_CapsuleOrbitale()
{
	IconName = TEXT("CapsuleOrbitale");
	PFSetup(LOCTEXT("CapsuleOrbitale", "Capsule orbitale"), LOCTEXT("CapsuleOrbitale_D", "Capsule à balise pour la catapulte. Elle ne revient pas : après quelques minutes en orbite, elle retombe à 100 m du tir ou bien plus loin, avec des Somersloops et des sphères de Mercer. Suivez sa balise."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_SondeExtraction::UPFDesc_SondeExtraction()
{
	IconName = TEXT("SondeExtraction");
	PFSetup(LOCTEXT("SondeExtraction", "Sonde d'extraction"), LOCTEXT("SondeExtraction_D", "Le cœur des trois capsules de la catapulte : capteurs, bras et foreuse. Elle ne survit pas au retour, mais une partie se recycle."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_Balise::UPFDesc_Balise()
{
	IconName = TEXT("Balise");
	PFSetup(LOCTEXT("Balise", "Balise orbitale"), LOCTEXT("Balise_D", "Feu à éclats et émetteur. Montée sur une capsule orbitale, elle permet de la retrouver après sa chute."), EResourceForm::RF_SOLID, EStackSize::SS_MEDIUM);
}

UPFDesc_CapsuleRessources::UPFDesc_CapsuleRessources()
{
	IconName = TEXT("CapsuleRessources");
	PFSetup(LOCTEXT("CapsuleRessources", "Capsule de ressources"), LOCTEXT("CapsuleRessources_D", "Capsule de prélèvement pour la catapulte : iridium, poussière d'étoile ou hélium-3, selon la mission choisie. Elle revient cassée, avec sa récolte."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_CapsuleDisque::UPFDesc_CapsuleDisque()
{
	IconName = TEXT("CapsuleDisque");
	PFSetup(LOCTEXT("CapsuleDisque", "Capsule de récupération"), LOCTEXT("CapsuleDisque_D", "Capsule à pince et à batteries photoniques pour la catapulte. Elle décroche les disques durs des épaves en orbite et revient cassée."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

UPFDesc_CapsuleCassee::UPFDesc_CapsuleCassee()
{
	IconName = TEXT("CapsuleCassee");
	PFSetup(LOCTEXT("CapsuleCassee", "Capsule cassée"), LOCTEXT("CapsuleCassee_D", "Ce qui reste d'une capsule après la rentrée. La machine de tri, le constructeur ou l'assembleuse en récupèrent une partie ; le reste va au broyeur AWESOME."), EResourceForm::RF_SOLID, EStackSize::SS_SMALL);
}

#undef LOCTEXT_NAMESPACE
