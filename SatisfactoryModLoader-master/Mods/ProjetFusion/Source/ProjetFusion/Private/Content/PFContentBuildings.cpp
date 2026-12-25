#include "PFContentData.h"
#include "Machines/PFBuildables.h"
#include "Trains/PFTrains.h"
#include "FGCategory.h"
#include "FGFreightWagon.h"
#include "FGLocomotive.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Engine/Texture2D.h"
#include "UObject/UObjectHash.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

// ================================================== Descripteurs de bâtiments
UPFDescB_Radiateur::UPFDescB_Radiateur() { PFSetup(TEXT("Radiateur"), LOCTEXT("B_Radiateur", "Radiateur"), LOCTEXT("B_Radiateur_D", "Refroidit les machines reliées par câble thermique, contre de l'électricité. Puissance réglable avec le curseur."), PFCat::Manufacturers()); }
UPFDescB_Accumulateur::UPFDescB_Accumulateur() { PFSetup(TEXT("Accumulateur"), LOCTEXT("B_Accu", "Accumulateur"), LOCTEXT("B_Accu_D", "Concentre une énergie colossale dans un volume minuscule : charges de neutrons et trous noirs. Consommation variable, jusqu'à 20 000 MW."), PFCat::Manufacturers()); }
UPFDescB_ReservoirFroid::UPFDescB_ReservoirFroid() { PFSetup(TEXT("ReservoirFroid"), LOCTEXT("B_ResFroid", "Réservoir de froid"), LOCTEXT("B_ResFroid_D", "Sur un réseau thermique : stocke le refroidissement en trop et le rend pendant les pics de chaleur (jusqu'à 60 °C, réserve de 5 minutes). Sans électricité."), PFCat::Storage()); }
UPFDescB_Refroidisseur::UPFDescB_Refroidisseur() { PFSetup(TEXT("Refroidisseur"), LOCTEXT("B_Refroidisseur", "Refroidisseur à fluide"), LOCTEXT("B_Refroidisseur_D", "Refroidit les machines reliées par câble thermique, avec un fluide. Plus le fluide est froid, plus il refroidit."), PFCat::Manufacturers()); }
UPFDescB_TourRefroidissement::UPFDescB_TourRefroidissement() { PFSetup(TEXT("TourRefroidissement"), LOCTEXT("B_Tour", "Tour de refroidissement"), LOCTEXT("B_Tour_D", "Ramène l'eau chaude à froid, sans perte d'eau."), PFCat::Manufacturers()); }
UPFDescB_TurbineVapeur::UPFDescB_TurbineVapeur() { PFSetup(TEXT("TurbineVapeur"), LOCTEXT("B_Turbine", "Turbine à vapeur"), LOCTEXT("B_Turbine_D", "Récupère l'énergie de l'eau chaude : produit de l'électricité, mais ne rend que la moitié de l'eau."), PFCat::Generators()); }
UPFDescB_CollecteurGaz::UPFDescB_CollecteurGaz() { PFSetup(TEXT("CollecteurGaz"), LOCTEXT("B_Collecteur", "Collecteur de gaz"), LOCTEXT("B_Collecteur_D", "Aspire l'air ambiant. Près d'un pilier de gaz toxique ou d'une source d'hélium, il capte aussi ces gaz."), PFCat::Manufacturers()); }
UPFDescB_Cheminee::UPFDescB_Cheminee() { PFSetup(TEXT("Cheminee"), LOCTEXT("B_Cheminee", "Cheminée de dégazage"), LOCTEXT("B_Cheminee_D", "Relâche n'importe quel gaz dans la nature (600 m³/min). Refuse les liquides."), PFCat::Manufacturers()); }
UPFDescB_MachineTri::UPFDescB_MachineTri() { PFSetup(TEXT("MachineTri"), LOCTEXT("B_Tri", "Machine de tri"), LOCTEXT("B_Tri_D", "Sépare les gaz et l'eau lourde. Sert aussi de centrifugeuse pour enrichir l'uranium."), PFCat::Manufacturers()); }
UPFDescB_Electrolyseur::UPFDescB_Electrolyseur() { PFSetup(TEXT("Electrolyseur"), LOCTEXT("B_Electro", "Électrolyseur"), LOCTEXT("B_Electro_D", "Décompose l'eau en hydrogène et oxygène, ou l'eau lourde en deutérium et oxygène."), PFCat::Manufacturers()); }
UPFDescB_ModuleForeuse::UPFDescB_ModuleForeuse() { PFSetup(TEXT("ModuleForeuse"), LOCTEXT("B_Module", "Module de foreuse Mk1"), LOCTEXT("B_Module_D", "À placer près d'une foreuse Mk3. Ajoute une 2e sortie (surplus de minerai + sous-produit) et un port de gaz."), PFCat::Miners()); }
UPFDescB_ChambreIrradiation::UPFDescB_ChambreIrradiation() { PFSetup(TEXT("ChambreIrradiation"), LOCTEXT("B_Irr", "Chambre d'irradiation"), LOCTEXT("B_Irr_D", "Irradie le lithium avec des déchets nucléaires pour produire du tritium. Les déchets ressortent irradiés."), PFCat::Manufacturers()); }
UPFDescB_CentraleFusion::UPFDescB_CentraleFusion() { PFSetup(TEXT("CentraleFusion"), LOCTEXT("B_Fusion", "Centrale à fusion"), LOCTEXT("B_Fusion_D", "7 500 MW. Brûle des pastilles D-T ou D-³He, refroidit ses aimants à l'hélium. Allumage : 60 s à 1 500 MW."), PFCat::Generators()); }


// Train Mk2 (décidé le 2026-12-11, fait le 23/12)
UPFDescV_LocomotiveMk2::UPFDescV_LocomotiveMk2() { PFSetup(TEXT("LocomotiveMk2"), LOCTEXT("V_LocomotiveMk2", "Locomotive électrique Mk2"), LOCTEXT("V_LocomotiveMk2_D", "Propulsion magnétique : 240 km/h, le double de la première locomotive, et une traction deux fois plus forte. De 60 à 250 MW. Les wagons du jeu suivent. Dans un train mixte, la plus rapide des locomotives tournées dans le sens de la marche donne la vitesse.")); }
UPFDescV_WagonMk2::UPFDescV_WagonMk2() { PFSetup(TEXT("WagonMk2"), LOCTEXT("V_WagonMk2", "Wagon de fret Mk2"), LOCTEXT("V_WagonMk2_D", "Conteneur caréné sur bogies magnétiques, dans la ligne de la locomotive Mk2. Transporte des objets ou un fluide, comme le wagon du jeu, mais deux fois plus : 64 emplacements, ou 4 cuves de 1 200 m³ qui peuvent porter 4 fluides différents. Roule à 240 km/h derrière des locomotives Mk2.")); }
UPFDescB_GareMk2::UPFDescB_GareMk2() { PFSetup(TEXT("GareMk2"), LOCTEXT("B_GareMk2", "Gare Mk2"), LOCTEXT("B_GareMk2_D", "Tous les quais de cette gare, du jeu ou Mk2, chargent et déchargent les trains 2 fois plus vite. 100 MW."), PFCat::Trains()); }
UPFDescB_QuaiFretMk2::UPFDescB_QuaiFretMk2() { PFSetup(TEXT("QuaiFretMk2"), LOCTEXT("B_QuaiFretMk2", "Quai de fret Mk2"), LOCTEXT("B_QuaiFretMk2_D", "Charge et décharge les wagons de fret, avec 4 entrées et 4 sorties de tapis au lieu de 2. Chaque sortie peut être réservée à une ressource (dans la fenêtre du quai) ; sinon, ordre de l'inventaire. Stock doublé : 96 emplacements, de quoi vider un wagon Mk2 en une fois. 100 MW."), PFCat::Trains()); }
UPFDescB_QuaiFluideMk2::UPFDescB_QuaiFluideMk2() { PFSetup(TEXT("QuaiFluideMk2"), LOCTEXT("B_QuaiFluideMk2", "Quai à fluide Mk2"), LOCTEXT("B_QuaiFluideMk2_D", "Charge et décharge les liquides et les gaz, avec 4 entrées et 4 sorties de tuyau au lieu de 2. Quatre cuves de 1 600 m³, une par entrée et par sortie : jusqu'à 4 fluides différents. 100 MW."), PFCat::Trains()); }

// Réseau thermique
UPFDescB_CableThermiqueMk1::UPFDescB_CableThermiqueMk1() { PFSetup(TEXT("CableThermiqueMk1"), LOCTEXT("B_CabMk1", "Câble thermique Mk1"), LOCTEXT("B_CabMk1_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 100 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_CableThermiqueMk2::UPFDescB_CableThermiqueMk2() { PFSetup(TEXT("CableThermiqueMk2"), LOCTEXT("B_CabMk2", "Câble thermique Mk2"), LOCTEXT("B_CabMk2_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 250 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_CableThermiqueMk3::UPFDescB_CableThermiqueMk3() { PFSetup(TEXT("CableThermiqueMk3"), LOCTEXT("B_CabMk3", "Câble thermique Mk3"), LOCTEXT("B_CabMk3_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 600 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
// Tuyau Mk3 (2026-12-10, idée de tktoma : sortir le surplus des extracteurs de pétrole à 6 Power Shards)
UPFDescB_TuyauMk3SansIndicateur::UPFDescB_TuyauMk3SansIndicateur() { PFSetup(TEXT("TuyauMk3SansIndicateur"), LOCTEXT("B_TuyauMk3SI", "Tuyau Mk3 (sans indicateur)"), LOCTEXT("B_TuyauMk3SI_D", "Tuyau Mk3, 1 200 m³/min, sans l'indicateur de débit : plus discret."), PFCat::Pipes()); }
UPFDescB_ForeuseLaser::UPFDescB_ForeuseLaser() { PFSetup(TEXT("ForeuseLaser"), LOCTEXT("B_ForeuseLaser", "Foreuse laser"), LOCTEXT("B_ForeuseLaser_D", "Fore au laser, sans Power Shard : 1 200 objets/min par sortie (jusqu'à 4 800 avec un module Mk3), quel que soit le gisement. L'électricité et la chaleur montent très vite sur les gisements pauvres. Refuse l'uranium."), PFCat::Miners()); }
UPFDescB_ExtracteurLaser::UPFDescB_ExtracteurLaser() { PFSetup(TEXT("ExtracteurLaser"), LOCTEXT("B_ExtracteurLaser", "Extracteur de pétrole laser"), LOCTEXT("B_ExtracteurLaser_D", "Pompe au laser, sans Power Shard : 1 200 m³/min par sortie (jusqu'à 3 600 avec un module Mk2), quel que soit le gisement. Électricité et chaleur selon le gisement."), PFCat::Miners()); }
UPFDescB_ModuleForeuseMk2::UPFDescB_ModuleForeuseMk2() { PFSetup(TEXT("ModuleForeuseMk2"), LOCTEXT("B_ModuleForeuseMk2", "Module de foreuse Mk2"), LOCTEXT("B_ModuleForeuseMk2_D", "À fixer sur une foreuse laser : 2 sorties tapis de plus (surplus de minerai + sous-produit) et un port de gaz. +100 MW."), PFCat::Miners()); }
UPFDescB_ModuleForeuseMk3::UPFDescB_ModuleForeuseMk3() { PFSetup(TEXT("ModuleForeuseMk3"), LOCTEXT("B_ModuleForeuseMk3", "Module de foreuse Mk3 (laser)"), LOCTEXT("B_ModuleForeuseMk3_D", "À fixer sur une foreuse laser : 3 sorties tapis de plus (surplus de minerai + sous-produit) et un port de gaz. +250 MW."), PFCat::Miners()); }
UPFDescB_ModuleExtracteurMk1::UPFDescB_ModuleExtracteurMk1() { PFSetup(TEXT("ModuleExtracteurMk1"), LOCTEXT("B_ModuleExtracteurMk1", "Module d'extracteur Mk1"), LOCTEXT("B_ModuleExtracteurMk1_D", "À fixer sur un extracteur de pétrole laser : 1 sortie tuyau de plus. +100 MW."), PFCat::Miners()); }
UPFDescB_ModuleExtracteurMk2::UPFDescB_ModuleExtracteurMk2() { PFSetup(TEXT("ModuleExtracteurMk2"), LOCTEXT("B_ModuleExtracteurMk2", "Module d'extracteur Mk2"), LOCTEXT("B_ModuleExtracteurMk2_D", "À fixer sur un extracteur de pétrole laser : 2 sorties tuyau de plus. +250 MW."), PFCat::Miners()); }
UPFDescB_PiegeMagnetique::UPFDescB_PiegeMagnetique() { PFSetup(TEXT("PiegeMagnetique"), LOCTEXT("B_PiegeMagnetique", "Piège magnétique"), LOCTEXT("B_PiegeMagnetique_D", "Module de l'accumulateur : se pose contre un accumulateur et aspire son antimatière (jusqu'à 50). 500 MW en permanence. DANGER : une coupure de courant avec de l'antimatière dedans tue tous les pionniers."), PFCat::Manufacturers()); }
UPFDescB_ConvoyeurMagnetique::UPFDescB_ConvoyeurMagnetique() { PFSetup(TEXT("ConvoyeurMagnetique"), LOCTEXT("B_ConvoyeurMagnetique", "Convoyeur magnétique"), LOCTEXT("B_ConvoyeurMagnetique_D", "Seul tapis qui peut transporter l'antimatière (60 objets/min). Sur un tapis normal, dans un répartiteur ou un conteneur, l'antimatière explose."), PFCat::Belts()); }
UPFDescB_CatapulteOrbitale::UPFDescB_CatapulteOrbitale() { PFSetup(TEXT("CatapulteOrbitale"), LOCTEXT("B_CatapulteOrbitale", "Catapulte orbitale"), LOCTEXT("B_CatapulteOrbitale_D", "Lance des capsules (butin extraterrestre au hasard sur la carte) et des sondes d'extraction (iridium, poussière d'étoile, hélium-3). De 2 000 à 30 000 MW."), PFCat::Manufacturers()); }
UPFDescB_TuyauMk3::UPFDescB_TuyauMk3() { PFSetup(TEXT("TuyauMk3"), LOCTEXT("B_TuyauMk3", "Tuyau Mk3"), LOCTEXT("B_TuyauMk3_D", "Transporte les liquides et les gaz : jusqu'à 1 200 m³/min, le double du Mk2. Pour les extracteurs de pétrole poussés à 400 %. Les pompes et les vannes suivent le débit du tuyau."), PFCat::Pipes()); }
UPFDescB_SupportCable::UPFDescB_SupportCable() { PFSetup(TEXT("SupportCable"), LOCTEXT("B_SupCab", "Support de câble thermique"), LOCTEXT("B_SupCab_D", "Support au sol pour câble thermique."), PFCat::PipeSupports()); }
UPFDescB_SupportCableMural::UPFDescB_SupportCableMural() { PFSetup(TEXT("SupportCableMural"), LOCTEXT("B_SupCabM", "Support mural de câble thermique"), LOCTEXT("B_SupCabM_D", "Support à fixer au mur pour câble thermique."), PFCat::PipeSupports()); }
UPFDescB_SupportCablePlafond::UPFDescB_SupportCablePlafond() { PFSetup(TEXT("SupportCablePlafond"), LOCTEXT("B_SupCabP", "Support de plafond de câble thermique"), LOCTEXT("B_SupCabP_D", "Support à fixer au plafond pour câble thermique."), PFCat::PipeSupports()); }
UPFDescB_FusionneurThermique::UPFDescB_FusionneurThermique() { PFSetup(TEXT("FusionneurThermique"), LOCTEXT("B_FusTh", "Jonction thermique"), LOCTEXT("B_FusTh_D", "Relie jusqu'à 4 câbles thermiques. La chaleur circule librement entre tous les câbles branchés."), PFCat::Pipes()); }

// ============================================================ Cases de fluide
namespace PFFluid
{
	FProperty* FluidDefaultProp() { static FProperty* Prop = FindFProperty<FProperty>(AFGBuildableFactory::StaticClass(), TEXT("mFluidStackSizeDefault")); return Prop; }
	FIntProperty* FluidMultiplierProp() { static FIntProperty* Prop = FindFProperty<FIntProperty>(AFGBuildableFactory::StaticClass(), TEXT("mFluidStackSizeMultiplier")); return Prop; }

	/** Case de fluide = 50 m³ x Multiplier. */
	void SetFactoryFluidStack(AFGBuildableFactory* Factory, int32 Multiplier)
	{
		if (!Factory) { return; }
		if (FProperty* Prop = FluidDefaultProp()) { *Prop->ContainerPtrToValuePtr<uint8>(Factory) = static_cast<uint8>(EStackSize::SS_FLUID); }
		if (FIntProperty* Prop = FluidMultiplierProp()) { Prop->SetPropertyValue_InContainer(Factory, Multiplier); }
	}

	/** Capacité d'une case de fluide de la machine, en unités du jeu (1 m³ = 1000). */
	int32 GetFactoryFluidCapacity(const AFGBuildableFactory* Factory)
	{
		const FProperty* DefaultProp = FluidDefaultProp();
		const FIntProperty* MultProp = FluidMultiplierProp();
		const EStackSize Size = DefaultProp ? static_cast<EStackSize>(*DefaultProp->ContainerPtrToValuePtr<uint8>(Factory)) : EStackSize::SS_FLUID;
		const int32 Multiplier = MultProp ? FMath::Max(1, MultProp->GetPropertyValue_InContainer(Factory)) : 1;
		return PFStackSizeValue(Size) * Multiplier;
	}
}

void PFData::ApplyMachineSettings(AFGBuildableFactory* Machine, const FString& AssetName)
{
	if (!Machine) { return; }
	const int32 FluidMultiplier = PFBalance::GetBuildingFluidMultiplier(AssetName);
	if (FluidMultiplier > 0) { PFFluid::SetFactoryFluidStack(Machine, FluidMultiplier); }
	// Somersloops : comme le jeu, la production double quand tous les emplacements sont pleins (0,25 chacun pour 4, 0,5 pour 2).
	const int32 Somersloops = PFBalance::GetBuildingSomersloops(AssetName);
	if (Somersloops < 0) { return; }
	const auto SetBool = [Machine](const TCHAR* Name, bool bValue) { if (const FBoolProperty* P = FindFProperty<FBoolProperty>(AFGBuildableFactory::StaticClass(), Name)) { P->SetPropertyValue_InContainer(Machine, bValue); } };
	SetBool(TEXT("mCanChangeProductionBoost"), Somersloops > 0);
	if (Somersloops == 0) { return; }
	SetBool(TEXT("mOverrideProductionShardSlotSize"), true);
	if (const FIntProperty* P = FindFProperty<FIntProperty>(AFGBuildableFactory::StaticClass(), TEXT("mProductionShardSlotSize"))) { P->SetPropertyValue_InContainer(Machine, Somersloops); }
	if (const FFloatProperty* P = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mProductionShardBoostMultiplier"))) { P->SetPropertyValue_InContainer(Machine, 1.f / Somersloops); }
}

void PFData::ApplyPlacedMachineSettings(AFGBuildableFactory* Machine)
{
	// Une machine posée ne recopie du modèle de sa classe que les réglages déjà différents du C++ du jeu au chargement du Blueprint : ceux que
	// le mod écrit après (Somersloops, cases de fluide) étaient ignorés (25/12, tktoma : 1 Somersloop sur la catapulte au lieu de 0).
	static TMap<const UClass*, FString> Names;             // vide : pas un bâtiment du mod
	const UClass* Class = Machine ? Machine->GetClass() : nullptr;
	if (!Class) { return; }
	const FString* Found = Names.Find(Class);
	if (!Found)
	{
		FString Name;
		if (Class->GetPathName().StartsWith(TEXT("/ProjetFusion/")))
		{
			Name = Class->GetName();
			if (!Name.RemoveFromStart(TEXT("Build_")) || !Name.RemoveFromEnd(TEXT("_C"))) { Name.Reset(); }
		}
		Found = &Names.Add(Class, Name);
		if (!Name.IsEmpty() && (PFBalance::GetBuildingSomersloops(Name) >= 0 || PFBalance::GetBuildingFluidMultiplier(Name) > 0))
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Machines] %s : %d emplacement(s) de Somersloop, cases de fluide x%d (-1 : réglage du Blueprint)"), *Name,
				PFBalance::GetBuildingSomersloops(Name), PFBalance::GetBuildingFluidMultiplier(Name));
		}
	}
	if (!Found->IsEmpty()) { ApplyMachineSettings(Machine, *Found); }
}

/**
 * Vérifie que chaque recette du mod tient dans les cases des machines qui la fabriquent :
 * quantité par cycle > case -> la machine ne démarre jamais (avertissement) ;
 * > moitié de la case -> moins de 2 cycles de réserve (simple information).
 */
void PFData::CheckRecipeCapacities()
{
	TArray<UClass*> Classes;
	GetDerivedClasses(UPFRecipeBase::StaticClass(), Classes);
	int32 Problems = 0;
	for (UClass* Class : Classes)
	{
		if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
		const UPFRecipeBase* Recipe = Class->GetDefaultObject<UPFRecipeBase>();
		for (const TSoftClassPtr<UObject>& ProducerPtr : Recipe->PFGetProducedIn())
		{
			UClass* Producer = ProducerPtr.LoadSynchronous();
			if (!Producer || !Producer->IsChildOf(AFGBuildableFactory::StaticClass())) { continue; }
			const int32 FluidCapacity = PFFluid::GetFactoryFluidCapacity(Producer->GetDefaultObject<AFGBuildableFactory>());

			auto Check = [&](const TArray<FItemAmount>& Amounts, const TCHAR* Side)
			{
				for (const FItemAmount& Amount : Amounts)
				{
					if (!Amount.ItemClass) { continue; }
					const EResourceForm Form = UFGItemDescriptor::GetForm(Amount.ItemClass);
					const bool bFluid = Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS;
					const int32 Capacity = bFluid ? FluidCapacity : UFGItemDescriptor::GetStackSize(Amount.ItemClass);
					if (Capacity <= 0) { continue; }
					const float Shown = bFluid ? Amount.Amount / 1000.f : Amount.Amount;
					const float ShownCapacity = bFluid ? Capacity / 1000.f : Capacity;
					if (Amount.Amount > Capacity)
					{
						++Problems;
						UE_LOG(LogProjetFusion, Warning, TEXT("Recette %s (%s) : %s %.1f par cycle > case de %.0f -> la machine ne démarrera jamais"),
							*Class->GetName(), *Producer->GetName(), Side, Shown, ShownCapacity);
					}
					else if (Amount.Amount * 2 > Capacity)
					{
						UE_LOG(LogProjetFusion, Log, TEXT("Recette %s (%s) : %s %.1f par cycle, case de %.0f (moins de 2 cycles de réserve)"),
							*Class->GetName(), *Producer->GetName(), Side, Shown, ShownCapacity);
					}
				}
			};
			Check(Recipe->GetIngredients(), TEXT("entrée"));
			Check(Recipe->GetProducts(), TEXT("sortie"));
		}
	}
	UE_LOG(LogProjetFusion, Display, TEXT("Recettes du mod : %d dépassement(s) de capacité des machines"), Problems);
}

// ============================================================ Bâtiments
void PFData::ApplyBuildings()
{
	using namespace PFPaths;

	struct FBuildingDef { UPFBuildingDescBase* Desc; UPFRecipeBase* Recipe; TArray<FItemAmount> Cost; };
	const TArray<FBuildingDef> Buildings = {
		// 2026-12-11 : tiges de cuivre (conduction) à la place des tôles de cuivre
		{ CDO<UPFDescB_Radiateur>(), CDO<UPFBuild_Radiateur>(), { Amt(TigeCu, 10), Amt(Rotor, 4), Amt(Wire, 20) } },
		{ CDO<UPFDescB_Refroidisseur>(), CDO<UPFBuild_Refroidisseur>(), { Amt(SteelPipe, 10), Amt(Motor, 4), Amt(TigeCu, 10) } },
		{ CDO<UPFDescB_Accumulateur>(), CDO<UPFBuild_Accumulateur>(), { Amt(FusedFrame, 20), Amt(AimantSupra, 20), Amt(TemporalProcessor, 10), Amt(CoolingSystem, 50) } }, // 2026-12-11 soir
		{ CDO<UPFDescB_ReservoirFroid>(), CDO<UPFBuild_ReservoirFroid>(), { Amt(HeavyFrame, 4), Amt(SteelPipe, 20), Amt(LaineRoche, 20), Amt(TigeCu, 10) } }, // 2026-12-11 : isolé à la laine de roche
		{ CDO<UPFDescB_TourRefroidissement>(), CDO<UPFBuild_TourRefroidissement>(), { Amt(Concrete, 30), Amt(SteelPipe, 10), Amt(Motor, 4) } },
		{ CDO<UPFDescB_TurbineVapeur>(), CDO<UPFBuild_TurbineVapeur>(), { Amt(HeavyFrame, 4), Amt(Motor, 8), Amt(Rotor, 10), Amt(LaineRoche, 10) } }, // 2026-12-11 : isolation
		{ CDO<UPFDescB_CollecteurGaz>(), CDO<UPFBuild_CollecteurGaz>(), { Amt(SteelPipe, 10), Amt(Motor, 5), Amt(Rubber, 10), Amt(GasFilter, 2) } }, // 2026-12-11 : filtres
		{ CDO<UPFDescB_Cheminee>(), CDO<UPFBuild_Cheminee>(), { Amt(SteelPipe, 20), Amt(Concrete, 20) } },
		{ CDO<UPFDescB_MachineTri>(), CDO<UPFBuild_MachineTri>(), { Amt(HeavyFrame, 4), Amt(Computer, 10), Amt(SteelPipe, 20) } }, // 2026-12-12 : tuyaux au lieu de boîtiers alu (Gaz au palier 6)
		{ CDO<UPFDescB_Electrolyseur>(), CDO<UPFBuild_Electrolyseur>(), { Amt(HeavyFrame, 4), Amt(Computer, 10), Amt(Cable, 30), Amt(Electrode, 10) } }, // 2026-12-24 : vraies électrodes
		{ CDO<UPFDescB_ModuleForeuse>(), CDO<UPFBuild_ModuleForeuse>(), { Amt(HeavyFrame, 4), Amt(Motor, 8), Amt(Computer, 10), Amt(PlaqueComposite, 10) } }, // 2026-12-24 : outils au carbure de bore
		{ CDO<UPFDescB_ChambreIrradiation>(), CDO<UPFBuild_ChambreIrradiation>(), { Amt(HeavyFrame, 10), Amt(EncasedBeam, 20), Amt(ControlRod, 5), Amt(PlaqueComposite, 20), Amt(Verre, 10) } }, // blindage : verre nucléaire et plaques composites
		{ CDO<UPFDescB_CentraleFusion>(), CDO<UPFBuild_CentraleFusion>(), { Amt(FusedFrame, 20), Amt(ComputerSuper, 30), Amt(Stabilisateur, 10), Amt(CoolingSystem, 50), Amt(PlaqueComposite, 100) } }, // stabilisateurs, et blindage composite (24/12)
		// Réseau thermique (câbles : coût par mètre, comme les tuyaux)
		// 2026-12-11 (tktoma) : Mk1 tiges de cuivre ; Mk2 + un conducteur (graphite) ; Mk3 + nitrure de bore
		{ CDO<UPFDescB_CableThermiqueMk1>(), CDO<UPFBuild_CableThermiqueMk1>(), { Amt(TigeCu, 2) } },
		{ CDO<UPFDescB_CableThermiqueMk2>(), CDO<UPFBuild_CableThermiqueMk2>(), { Amt(TigeCu, 2), Amt(Graphite, 1) } },
		{ CDO<UPFDescB_CableThermiqueMk3>(), CDO<UPFBuild_CableThermiqueMk3>(), { Amt(TigeCu, 2), Amt(Graphite, 1), Amt(NitrureBore, 1) } },
		{ CDO<UPFDescB_SupportCable>(), CDO<UPFBuild_SupportCable>(), { Amt(Concrete, 2), Amt(TigeCu, 1) } }, // déjà en béton
		// Tuyau Mk3 (coût par mètre ; jeu : Mk2 = 2 tôles de cuivre + 1 plastique)
		{ CDO<UPFDescB_TuyauMk3>(), CDO<UPFBuild_TuyauMk3>(), { Amt(AluminumPlate, 2), Amt(Plastic, 1) } },
		{ CDO<UPFDescB_TuyauMk3SansIndicateur>(), CDO<UPFBuild_TuyauMk3SansIndicateur>(), { Amt(AluminumPlate, 2), Amt(Plastic, 1) } },
		{ CDO<UPFDescB_SupportCableMural>(), CDO<UPFBuild_SupportCableMural>(), { Amt(TigeCu, 2), Amt(Concrete, 1) } },
		{ CDO<UPFDescB_SupportCablePlafond>(), CDO<UPFBuild_SupportCablePlafond>(), { Amt(TigeCu, 2), Amt(Concrete, 1) } },
		{ CDO<UPFDescB_FusionneurThermique>(), CDO<UPFBuild_FusionneurThermique>(), { Amt(TigeCu, 4), Amt(Rotor, 1), Amt(Concrete, 1) } },
		// Train Mk2 (PLAN_CONTENU section 9) : la locomotive, un véhicule, est plus bas
		{ CDO<UPFDescB_GareMk2>(), CDO<UPFBuild_GareMk2>(), { Amt(HeavyFrame, 20), Amt(Computer, 20), Amt(Concrete, 50), Amt(Aimant, 20) } },
		{ CDO<UPFDescB_QuaiFretMk2>(), CDO<UPFBuild_QuaiFretMk2>(), { Amt(HeavyFrame, 20), Amt(Computer, 20), Amt(Concrete, 50), Amt(Aimant, 20) } },
		{ CDO<UPFDescB_QuaiFluideMk2>(), CDO<UPFBuild_QuaiFluideMk2>(), { Amt(HeavyFrame, 20), Amt(Computer, 20), Amt(Concrete, 50), Amt(Aimant, 20) } },
		// Paliers 10 et 11 (2026-12-12, PLAN_CONTENU section 9)
		{ CDO<UPFDescB_ForeuseLaser>(), CDO<UPFBuild_ForeuseLaser>(), { Amt(TrouNoirEncapsule, 2), Amt(EmetteurLaser, 4), Amt(FusedFrame, 20), Amt(TemporalProcessor, 10), Amt(CoolingSystem, 50) } },
		{ CDO<UPFDescB_ExtracteurLaser>(), CDO<UPFBuild_ExtracteurLaser>(), { Amt(TrouNoirEncapsule, 1), Amt(EmetteurLaser, 2), Amt(FusedFrame, 10), Amt(TemporalProcessor, 5), Amt(CoolingSystem, 30) } },
		{ CDO<UPFDescB_ModuleForeuseMk2>(), CDO<UPFBuild_ModuleForeuseMk2>(), { Amt(EmetteurLaser, 1), Amt(FusedFrame, 10), Amt(ComputerSuper, 10), Amt(CoolingSystem, 20), Amt(PlaqueComposite, 20) } },
		{ CDO<UPFDescB_ModuleForeuseMk3>(), CDO<UPFBuild_ModuleForeuseMk3>(), { Amt(TrouNoirEncapsule, 1), Amt(EmetteurLaser, 2), Amt(FusedFrame, 20), Amt(TemporalProcessor, 10) } },
		{ CDO<UPFDescB_ModuleExtracteurMk1>(), CDO<UPFBuild_ModuleExtracteurMk1>(), { Amt(EmetteurLaser, 1), Amt(HeavyFrame, 10), Amt(ComputerSuper, 10) } },
		{ CDO<UPFDescB_ModuleExtracteurMk2>(), CDO<UPFBuild_ModuleExtracteurMk2>(), { Amt(TrouNoirEncapsule, 1), Amt(EmetteurLaser, 2), Amt(FusedFrame, 20) } },
		{ CDO<UPFDescB_PiegeMagnetique>(), CDO<UPFBuild_PiegeMagnetique>(), { Amt(BobineMonopolaire, 4), Amt(PlaqueNeutronium, 20), Amt(ComputerSuper, 10), Amt(MatiereExotique, 10) } }, // 24/12 : la matière exotique repousse l'antimatière
		{ CDO<UPFDescB_ConvoyeurMagnetique>(), CDO<UPFBuild_ConvoyeurMagnetique>(), { Amt(AimantSupra, 1), Amt(FicsiteMesh, 2) } }, // par mètre
		{ CDO<UPFDescB_CatapulteOrbitale>(), CDO<UPFBuild_CatapulteOrbitale>(), { Amt(PlaqueNeutronium, 50), Amt(BobineMonopolaire, 20), Amt(ProcesseurQuarks, 20), Amt(FusedFrame, 100), Amt(StabilisateurChamp, 10) } },
	};

	for (const FBuildingDef& Def : Buildings)
	{
		UPFBuildingDescBase* Desc = Def.Desc;
		UClass* BuildClass = TSoftClassPtr<AFGBuildable>(FSoftObjectPath(FPFContent::BuildPath(Desc->AssetName))).LoadSynchronous();
		if (BuildClass)
		{
			Desc->PFSetBuildable(BuildClass);
			// Consommation électrique imposée (équilibrage centralisé dans PFBalance).
			const float PowerMW = PFBalance::GetBuildingPowerMW(Desc->AssetName);
			if (PowerMW >= 0.f && BuildClass->IsChildOf(AFGBuildableFactory::StaticClass()))
			{
				PFSetFactoryPowerConsumption(BuildClass->GetDefaultObject<AFGBuildableFactory>(), PowerMW);
			}
			// Cases de fluide et Somersloops : ici pour les menus et les contrôles, et sur chaque machine posée (PFData::ApplyMachineSettings).
			if (BuildClass->IsChildOf(AFGBuildableFactory::StaticClass())) { PFData::ApplyMachineSettings(BuildClass->GetDefaultObject<AFGBuildableFactory>(), Desc->AssetName); }
			// Tuyau Mk3 : débit imposé (le Blueprint, enfant du tuyau Mk2, garderait 600 m³/min).
			if (Desc->AssetName.StartsWith(TEXT("TuyauMk3")))
			{
				if (BuildClass->IsChildOf(AFGBuildablePipeline::StaticClass()))
				{
					AFGBuildablePipeline* Pipe = BuildClass->GetDefaultObject<AFGBuildablePipeline>();
					Pipe->mFlowLimit = PFBalance::PipeMk3FlowPerMinute / 60.f;
					UE_LOG(LogProjetFusion, Display, TEXT("%s : débit max %.0f m³/min"), *Desc->AssetName, Pipe->mFlowLimit * 60.f);
				}
				else
				{
					UE_LOG(LogProjetFusion, Error, TEXT("Tuyau Mk3 : %s n'est pas un tuyau (classe parente attendue : Build_PipelineMK2)"), *BuildClass->GetName());
				}
			}
			// Réglages des lasers.
			const bool bLaser = Desc->AssetName == TEXT("ForeuseLaser") || Desc->AssetName == TEXT("ExtracteurLaser");
			if (bLaser)
			{
				if (BuildClass->IsChildOf(AFGBuildableResourceExtractor::StaticClass()))
				{
					AFGBuildableFactory* Laser = BuildClass->GetDefaultObject<AFGBuildableFactory>();
					PFSetFactoryPowerConsumption(Laser, PFBalance::LaserBaseMW);
					if (FFloatProperty* Exponent = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumptionExponent")))
					{
						Exponent->SetPropertyValue_InContainer(Laser, PFBalance::LaserPowerExponent);
					}
					// Sans Power Shard ni Somersloop : le débit vient des sorties (APFSpaceSubsystem).
					if (FBoolProperty* Override = FindFProperty<FBoolProperty>(AFGBuildableFactory::StaticClass(), TEXT("mOverridePotentialShardSlots")))
					{
						Override->SetPropertyValue_InContainer(Laser, true);
					}
					if (FIntProperty* Slots = FindFProperty<FIntProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPotentialShardSlots")))
					{
						Slots->SetPropertyValue_InContainer(Laser, 0);
					}
					if (FBoolProperty* Boost = FindFProperty<FBoolProperty>(AFGBuildableFactory::StaticClass(), TEXT("mCanChangeProductionBoost")))
					{
						Boost->SetPropertyValue_InContainer(Laser, false);
					}
					UE_LOG(LogProjetFusion, Display, TEXT("%s : laser, %.0f MW de base, exposant %.1f, sans Power Shard"), *Desc->AssetName, PFBalance::LaserBaseMW, PFBalance::LaserPowerExponent);
				}
				else
				{
					UE_LOG(LogProjetFusion, Error, TEXT("%s doit être enfant de Build_MinerMk3 (foreuse) ou Build_OilPump (extracteur)"), *Desc->AssetName);
				}
			}
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (le bâtiment ne sera pas constructible)"), *FPFContent::BuildPath(Desc->AssetName));
		}

		const bool bPower = Desc->SubCategoryPath.Contains(TEXT("Sub_Power"));
		const bool bStorage = Desc->SubCategoryPath.Contains(TEXT("Sub_Organisation"));
		const bool bLogistics = Desc->SubCategoryPath.Contains(TEXT("Sub_Transport"));
		const bool bTrains = Desc->SubCategoryPath.Contains(TEXT("SC_Trains"));
		const FString CatPath = bTrains ? PFCat::Vehicles() : bPower ? PFCat::Power() : (bStorage ? PFCat::Organisation() : (bLogistics ? PFCat::Logistics() : PFCat::Production()));
		UClass* Cat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(CatPath)).LoadSynchronous();
		UClass* SubCat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(Desc->SubCategoryPath)).LoadSynchronous();
		Desc->PFSetCategories(Cat, SubCat);

		if (UTexture2D* Icon = LoadIcon(Desc->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Desc->GetClass(), Icon);
		}
		// Ordre dans le menu de construction (2026-12-14, demande de tktoma). Priorités du jeu relevées (PFExtract) :
		// tuyaux 0-5 (jonction 2, pompes 3-4, vanne 5), supports de tuyau 0-3, stockage 1-9 (tampon 8, tampon industriel 9),
		// fabrication 1-21 (puis convertisseur 100), générateurs 1-20, foreuses 3-5. Les blocs plus bas (tuyau Mk3,
		// foreuse et extracteur laser, convoyeur magnétique) se rangent eux-mêmes après leur bâtiment du jeu.
		{
			static const TMap<FString, float> MenuOrder = {
				{ TEXT("CableThermiqueMk1"), 10.f }, { TEXT("CableThermiqueMk2"), 11.f }, { TEXT("CableThermiqueMk3"), 12.f },
				{ TEXT("FusionneurThermique"), 13.f },
				{ TEXT("SupportCable"), 10.f }, { TEXT("SupportCableMural"), 11.f }, { TEXT("SupportCablePlafond"), 12.f },
				{ TEXT("ReservoirFroid"), 10.f },
				{ TEXT("Radiateur"), 30.f }, { TEXT("Refroidisseur"), 31.f }, { TEXT("TourRefroidissement"), 32.f },
				{ TEXT("CollecteurGaz"), 40.f }, { TEXT("MachineTri"), 41.f }, { TEXT("Electrolyseur"), 42.f }, { TEXT("Cheminee"), 43.f },
				{ TEXT("ChambreIrradiation"), 50.f }, { TEXT("Accumulateur"), 60.f }, { TEXT("PiegeMagnetique"), 61.f },
				{ TEXT("CatapulteOrbitale"), 62.f },
				{ TEXT("TurbineVapeur"), 8.5f }, { TEXT("CentraleFusion"), 9.f },
				{ TEXT("ModuleForeuse"), 5.6f }, { TEXT("ModuleForeuseMk2"), 5.7f }, { TEXT("ModuleForeuseMk3"), 5.8f },
				{ TEXT("ModuleExtracteurMk1"), 2.6f }, { TEXT("ModuleExtracteurMk2"), 2.7f },
			};
			if (const float* Priority = MenuOrder.Find(Desc->AssetName)) { Desc->PFSetMenuPriority(*Priority); }
		}
		// Tuyau Mk3 : rangé juste après le tuyau Mk2 du jeu (avec ou sans indicateur), avec son icône tant que T_TuyauMk3 n'existe pas.
		if (Desc->AssetName.StartsWith(TEXT("TuyauMk3")))
		{
			const bool bNoIndicator = Desc->AssetName == TEXT("TuyauMk3SansIndicateur");
			if (const TSubclassOf<UFGItemDescriptor> PipeMk2 = LoadItem(Building(TEXT("PipelineMk2"), bNoIndicator ? TEXT("Desc_PipelineMK2_NoIndicator") : TEXT("Desc_PipelineMK2"))))
			{
				Desc->PFSetMenuPriority(UFGItemDescriptor::GetMenuPriority(PipeMk2) + 0.5f);
				Desc->PFSetQuickSwitchGroup(UFGItemDescriptor::GetQuickSwitchGroup(PipeMk2));
				if (!UFGItemDescriptor::GetSmallIcon(Desc->GetClass()))
				{
					UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), UFGItemDescriptor::GetSmallIcon(PipeMk2));
					UFGItemDescriptor::SetBigIcon(Desc->GetClass(), UFGItemDescriptor::GetBigIcon(PipeMk2));
				}
			}
		}

		// Enfants d'un bâtiment du jeu (2026-12-12) : rangés juste après lui, même groupe de changement rapide, son icône à défaut.
		{
			FString Folder, GameDesc;
			if (Desc->AssetName == TEXT("ForeuseLaser")) { Folder = TEXT("MinerMK3"); GameDesc = TEXT("Desc_MinerMk3"); }
			else if (Desc->AssetName == TEXT("ExtracteurLaser")) { Folder = TEXT("OilPump"); GameDesc = TEXT("Desc_OilPump"); }
			else if (Desc->AssetName == TEXT("ConvoyeurMagnetique")) { Folder = TEXT("ConveyorBeltMk1"); GameDesc = TEXT("Desc_ConveyorBeltMk1"); }
			else if (Desc->AssetName == TEXT("GareMk2")) { Folder = TEXT("Train/Station"); GameDesc = TEXT("Desc_TrainStation"); }
			else if (Desc->AssetName == TEXT("QuaiFretMk2")) { Folder = TEXT("Train/Station"); GameDesc = TEXT("Desc_TrainDockingStation"); }
			else if (Desc->AssetName == TEXT("QuaiFluideMk2")) { Folder = TEXT("Train/Station"); GameDesc = TEXT("Desc_TrainDockingStationLiquid"); }
			const TSubclassOf<UFGItemDescriptor> Parent = Folder.IsEmpty() ? nullptr : LoadItem(Building(Folder, GameDesc));
			if (Parent)
			{
				Desc->PFSetMenuPriority(UFGItemDescriptor::GetMenuPriority(Parent) + 0.5f);
				if (Desc->AssetName != TEXT("ConvoyeurMagnetique")) { Desc->PFSetQuickSwitchGroup(UFGItemDescriptor::GetQuickSwitchGroup(Parent)); }
				if (!UFGItemDescriptor::GetSmallIcon(Desc->GetClass()))
				{
					UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), UFGItemDescriptor::GetSmallIcon(Parent));
					UFGItemDescriptor::SetBigIcon(Desc->GetClass(), UFGItemDescriptor::GetBigIcon(Parent));
				}
			}
		}

		Def.Recipe->PFSet(FText::GetEmpty(), Def.Cost, { FItemAmount(Desc->GetClass(), 1) }, 1.f, M_BuildGun);
	}
}

// ============================================================ Véhicules : train Mk2 (2026-12-23)
void PFData::ApplyVehicles()
{
	using namespace PFPaths;
	FPFTrains::ApplyFeet();

	{
		UPFDescV_LocomotiveMk2* Desc = CDO<UPFDescV_LocomotiveMk2>();
		UClass* VehicleClass = TSoftClassPtr<AFGVehicle>(FSoftObjectPath(FPFTrains::LocomotiveClassPath)).LoadSynchronous();
		if (VehicleClass && VehicleClass->IsChildOf(AFGLocomotive::StaticClass()))
		{
			Desc->PFSetVehicle(VehicleClass);
			FPFTrains::ApplyPower(VehicleClass->GetDefaultObject<AFGLocomotive>());
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (lancer Outils/pf_trains.py dans l'éditeur ; la locomotive Mk2 ne sera pas constructible)"), FPFTrains::LocomotiveClassPath);
		}
		if (UTexture2D* Icon = LoadIcon(Desc->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Desc->GetClass(), Icon);
		}
		UClass* Cat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(PFCat::Vehicles())).LoadSynchronous();
		UClass* SubCat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(PFCat::Trains())).LoadSynchronous();
		Desc->PFPlaceNextTo(LoadItem(TEXT("/Game/FactoryGame/Buildable/Vehicle/Train/Locomotive/Desc_Locomotive.Desc_Locomotive_C")), Cat, SubCat);
		CDO<UPFBuild_LocomotiveMk2>()->PFSet(FText::GetEmpty(), { Amt(HeavyFrame, 10), Amt(Motor, 10), Amt(Computer, 10), Amt(Aimant, 20) },
			{ FItemAmount(Desc->GetClass(), 1) }, 1.f, M_BuildGun);

		// Wagon Mk2 (2026-12-24, tktoma : « wagons Mk2 dans le style de la locomotive, inventaire par 2 »)
		UPFDescV_WagonMk2* Wagon = CDO<UPFDescV_WagonMk2>();
		UClass* WagonClass = TSoftClassPtr<AFGVehicle>(FSoftObjectPath(FPFTrains::WagonClassPath)).LoadSynchronous();
		if (WagonClass && WagonClass->IsChildOf(AFGFreightWagon::StaticClass()))
		{
			Wagon->PFSetVehicle(WagonClass);
			FPFTrains::ApplyWagon(WagonClass->GetDefaultObject<AFGFreightWagon>());
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (lancer Outils/pf_trains.py dans l'éditeur ; le wagon Mk2 ne sera pas constructible)"), FPFTrains::WagonClassPath);
		}
		if (UTexture2D* Icon = LoadIcon(Wagon->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Wagon->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Wagon->GetClass(), Icon);
		}
		Wagon->PFPlaceNextTo(LoadItem(TEXT("/Game/FactoryGame/Buildable/Vehicle/Train/Wagon/Desc_FreightWagon.Desc_FreightWagon_C")), Cat, SubCat);
		CDO<UPFBuild_WagonMk2>()->PFSet(FText::GetEmpty(), { Amt(HeavyFrame, 5), Amt(AluminumCasing, 20), Amt(Aimant, 8) },
			{ FItemAmount(Wagon->GetClass(), 1) }, 1.f, M_BuildGun);
	}
}

#undef LOCTEXT_NAMESPACE
