#include "Content/PFCodex.h"
#include "Content/PFContentBase.h"
#include "Content/PFRecipes.h"
#include "PFBalance.h"
#include "Narrative/FGMessage.h"
#include "UI/Message/FGAudioMessage.h"
#include "UI/Message/FGMessageSender.h"
#include "FGStorySubsystem.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	TArray<UFGMessage*>& Messages()
	{
		static TArray<UFGMessage*> List;
		return List;
	}

	void AddMessage(const TCHAR* Name, TSubclassOf<UFGSchematic> Schematic, const FText& Title, const FText& Text)
	{
		// Nom et propriétaire fixes : la sauvegarde retrouve le message par son chemin (messages déjà joués).
		UObject* Outer = GetMutableDefault<UPFSchematic_Thermodynamique>();
		UFGMessage* Message = NewObject<UFGMessage>(Outer, FName(Name));
		PFKeepAlive(Message);
		Message->mTitle = Title;
		Message->mMessage = Text;
		Message->mMessageSharing = EMessageSharing::EMS_AlwaysShare;
		Message->mCanBeQueued = true;
		Message->mPriority = 1.f;
		Message->mTriggerDelay = 2.f;
		static UClass* Ada = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Interface/UI/Message/Sender/Sender_ADA.Sender_ADA_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Ada);
		Message->mSubtitles.Add(FMessageSubtitle(Text, TSubclassOf<UFGMessageSender>(Ada)));
		UPFSchematicPurchasedDependency* Trigger = NewObject<UPFSchematicPurchasedDependency>(Message);
		Trigger->PFSetSchematics({ Schematic });
		Message->mTrigger = Trigger;
		Messages().Add(Message);
	}
}

void PFCodex::CreateMessages()
{
	if (Messages().Num() > 0) { return; }

	AddMessage(TEXT("PFCodex_Chaleur"), UPFSchematic_Thermodynamique::StaticClass(),
		LOCTEXT("Codex_Chaleur", "Projet Fusion : la chaleur"),
		LOCTEXT("Codex_Chaleur_T", "Pionnier, vos machines chauffent désormais quand vous les poussez.\n\n"
			"• Mode facile : seul l'overclock chauffe. Mode difficile : toute la charge chauffe, même à 100 %.\n"
			"• Au-delà de 100 °C, le rendement baisse (de 100 % à 10 %) : la machine consomme tout, mais produit moins.\n"
			"• À 150 °C, arrêt d'urgence ; redémarrage à 110 °C.\n"
			"• Reliez les machines à un radiateur (électricité) ou à un refroidisseur (eau, glace, azote liquide…) avec des câbles thermiques. "
			"Mk1 : 100 °C, Mk2 : 250 °C, Mk3 : 600 °C par câble.\n"
			"Commande : /pf_chaleur près d'une machine."));

	AddMessage(TEXT("PFCodex_Chimie"), UPFSchematic_Chimie::StaticClass(),
		LOCTEXT("Codex_Chimie", "Projet Fusion : minerais rares"),
		LOCTEXT("Codex_Chimie_T", "Le lithium (3 gisements) et les terres rares (un seul gisement, pur) apparaissent au scanner de ressources.\n\n"
			"• Lithium → saumure (acide sulfurique) → carbonate (CO2) → lingots. Le carbonate entre dans les batteries.\n"
			"• Terres rares → solution → oxyde → néodyme → aimants permanents (unités de radiocontrôle, accélérateur de particules).\n"
			"• Sous-produits : bore (lithium) et thorium (terres rares).\n"
			"Ce jalon est requis pour « Développement du système de contrôle »."));

	AddMessage(TEXT("PFCodex_Gaz"), UPFSchematic_Gaz::StaticClass(),
		LOCTEXT("Codex_Gaz", "Projet Fusion : les gaz"),
		LOCTEXT("Codex_Gaz_T", "Le collecteur de gaz aspire l'air ; près des piliers toxiques ou dans le marais, il capte aussi ces gaz.\n\n"
			"• Machine de tri : air → oxygène + argon ; gaz du marais → hélium + méthane brut ; eau → eau lourde.\n"
			"• Le méthane brut ne brûle pas : épurez-le au mélangeur (silice + calcaire) avant le générateur à carburant.\n"
			"• Module de foreuse : 2e sortie et sous-produits sur les foreuses Mk3.\n"
			"Attention : le gaz du marais est toxique. Portez un masque à gaz ou restez dans un véhicule."));

	AddMessage(TEXT("PFCodex_ThermoAvancee"), UPFSchematic_ThermoAvancee::StaticClass(),
		LOCTEXT("Codex_ThermoAv", "Projet Fusion : 400 %"),
		LOCTEXT("Codex_ThermoAv_T", "Chaque emplacement d'overclock accepte maintenant 2 Power Shards : jusqu'à 6 shards et 400 %.\n\n"
			"• La chaleur grimpe très vite au-delà de 250 % : prévoyez des câbles Mk3 et beaucoup de refroidissement.\n"
			"• Tuyau Mk3 : 1 200 m³/min, pour les extracteurs de pétrole poussés à 400 %. Pompes et vannes suivent le tuyau."));

	AddMessage(TEXT("PFCodex_Nucleaire"), UPFSchematic_NucleaireAvance::StaticClass(),
		LOCTEXT("Codex_Nucl", "Projet Fusion : nucléaire avancé"),
		LOCTEXT("Codex_Nucl_T", "Les cellules d'uranium demandent désormais de l'uranium enrichi : minerai + acide → UF6 → centrifugation.\n\n"
			"• La barre d'uranium dure 4 minutes au lieu de 5 : le nucléaire reste fort, mais la fusion fera mieux.\n"
			"• Les déchets d'uranium se vitrifient (silice) en blocs de verre, acceptés par le puits AWESOME.\n"
			"• Thorium et bore : cellules au thorium, carbure de bore pour les barres de contrôle et la centrale nucléaire.\n"
			"Ce jalon est requis pour « Énergie nucléaire »."));

	AddMessage(TEXT("PFCodex_Fusion"), UPFSchematic_Fusion::StaticClass(),
		LOCTEXT("Codex_Fusion", "Projet Fusion : la fusion"),
		LOCTEXT("Codex_Fusion_T", "La centrale à fusion produit 7 500 MW.\n\n"
			"• Allumage : 60 s à 1 500 MW, puis une pastille D-T toutes les 2 minutes et 20 m³/min d'hélium pour ses aimants.\n"
			"• Tritium : chambre d'irradiation (lingots de lithium + déchets d'uranium, qui ressortent irradiés : moitié moins de plutonium) "
			"ou déchets de plutonium (moins de lithium).\n"
			"• Deutérium : eau lourde → électrolyse. Variante deutérium-deutérium : sans tritium, mais plus de deutérium et de bore.\n"
			"• Les aimants supraconducteurs s'usent, plus vite en surchauffe. Construction : 10 stabilisateurs de plasma."));

	UE_LOG(LogProjetFusion, Display, TEXT("Codex : %d entrée(s) du mod"), Messages().Num());
}

bool PFCodex::Register(UWorld* World)
{
	AFGStorySubsystem* Story = World ? AFGStorySubsystem::Get(World) : nullptr;
	if (!Story || Messages().Num() == 0) { return false; }
	// Liste privée du sous-système : accès par réflexion.
	static FArrayProperty* Prop = FindFProperty<FArrayProperty>(AFGStorySubsystem::StaticClass(), TEXT("mAllMessages"));
	if (!Prop) { return false; }
	TArray<TObjectPtr<UFGMessage>>* All = Prop->ContainerPtrToValuePtr<TArray<TObjectPtr<UFGMessage>>>(Story);
	if (All->Num() == 0) { return false; } // messages du jeu pas encore chargés : on réessaiera
	int32 Added = 0;
	for (UFGMessage* Message : Messages())
	{
		if (!All->Contains(Message)) { All->Add(Message); ++Added; }
	}
	if (Added > 0) { UE_LOG(LogProjetFusion, Display, TEXT("Codex : %d message(s) du mod ajouté(s) à la partie"), Added); }
	return true;
}

#undef LOCTEXT_NAMESPACE
