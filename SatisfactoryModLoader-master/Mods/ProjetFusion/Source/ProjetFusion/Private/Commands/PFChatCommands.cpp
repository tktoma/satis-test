#include "Commands/PFChatCommands.h"
#include "Core/PFBalance.h"
#include "Core/PFSettings.h"
#include "Core/PFText.h"
#include "Command/CommandSender.h"
#include "World/PFSitesSubsystem.h"
#include "Thermal/PFHeatSubsystem.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Machines/PFBuildables.h"
#include "MachineEffects/PFMachineSounds.h"
#include "FGDismantleInterface.h"
#include "FGBuildableSubsystem.h"
#include "FGPlayerController.h"
#include "FGInventoryComponent.h"
#include "Resources/FGItemDescriptor.h"
#include "GameFramework/Pawn.h"
#include "FGCharacterPlayer.h"
#include "Content/PFItems.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"
#include "UObject/UObjectHash.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "EngineUtils.h"
#include "FGAtmosphereVolume.h"
#include "Atmosphere/UFGBiome.h"
#include "FGVolumeMapArea.h"
#include "World/PFMapArea.h"
#include "FGMapArea.h"
#include "FGGamePhaseManager.h"
#include "Space/PFArche.h"
#include "Space/PFArcheSubsystem.h"
#include "Buildables/FGBuildablePipeline.h"
#include "FGPipeConnectionComponent.h"
#include "FGPipeConnectionFactory.h"
#include "FGFluidIntegrantInterface.h"
#include "FGPipeSubsystem.h"
#include "FGPipeNetwork.h"
#include "Containers/Ticker.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	APawn* GetSenderPawn(UCommandSender* Sender)
	{
		AFGPlayerController* Controller = Sender ? Sender->GetPlayer() : nullptr;
		return Controller ? Controller->GetPawn() : nullptr;
	}

	/** Position au sol, sous le joueur (le pivot du personnage est à hauteur de hanche). */
	FVector GroundLocation(const APawn* Pawn)
	{
		return Pawn->GetActorLocation() - FVector(0.f, 0.f, 90.f);
	}

	EResourcePurity ParsePurity(const TArray<FString>& Arguments, int32 Index)
	{
		if (!Arguments.IsValidIndex(Index)) { return RP_Normal; }
		const FString P = Arguments[Index].ToLower();
		if (P.StartsWith(TEXT("imp"))) { return RP_Inpure; }
		if (P.StartsWith(TEXT("pur"))) { return RP_Pure; }
		return RP_Normal;
	}

	const TCHAR* PurityCpp(EResourcePurity Purity)
	{
		switch (Purity)
		{
		case RP_Inpure: return TEXT("RP_Inpure");
		case RP_Pure: return TEXT("RP_Pure");
		default: return TEXT("RP_Normal");
		}
	}

	const TCHAR* KindCpp(EPFSiteKind Kind)
	{
		switch (Kind)
		{
		case EPFSiteKind::TerresRares: return TEXT("EPFSiteKind::TerresRares");
		case EPFSiteKind::Helium: return TEXT("EPFSiteKind::Helium");
		default: return TEXT("EPFSiteKind::Lithium");
		}
	}
}

// ---------------------------------------------------------------- /pf_position
APFCommand_Position::APFCommand_Position()
{
	CommandName = TEXT("pf_position");
	Usage = LOCTEXT("Usage_Position", "/pf_position [lithium|terresrares|helium] [impur|normal|pur]");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Position::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = GetSenderPawn(Sender);
	if (!Pawn) { return EExecutionStatus::UNCOMPLETED; }

	EPFSiteKind Kind = EPFSiteKind::Lithium;
	if (Arguments.Num() > 0) { APFSitesSubsystem::KindFromString(Arguments[0], Kind); }
	const FVector L = GroundLocation(Pawn);

	const FString Line = FString::Printf(TEXT("{ %s, FVector(%.0f.f, %.0f.f, %.0f.f), %s },"), KindCpp(Kind), L.X, L.Y, L.Z, PurityCpp(ParsePurity(Arguments, 1)));
	Sender->SendChatMessage(Line);
	UE_LOG(LogProjetFusion, Display, TEXT("[pf_position] %s"), *Line);
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_ajouter
APFCommand_Ajouter::APFCommand_Ajouter()
{
	CommandName = TEXT("pf_ajouter");
	Usage = LOCTEXT("Usage_Ajouter", "/pf_ajouter <lithium|terresrares|helium> [impur|normal|pur]");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Ajouter::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = GetSenderPawn(Sender);
	APFSitesSubsystem* Sites = APFSitesSubsystem::Get(Pawn);
	if (!Pawn || !Sites) { return EExecutionStatus::UNCOMPLETED; }

	FPFSite Site;
	if (!APFSitesSubsystem::KindFromString(Arguments[0], Site.Kind)) { return EExecutionStatus::BAD_ARGUMENTS; }
	Site.Purity = ParsePurity(Arguments, 1);
	// On pose le site 4 m devant le joueur pour ne pas l'enterrer dedans.
	Site.Location = GroundLocation(Pawn) + Pawn->GetActorForwardVector() * 400.f;

	if (Sites->AddSite(Site, true))
	{
		Sender->SendChatMessage(FString::Printf(TEXT("Site %s posé et mémorisé."), *APFSitesSubsystem::KindToString(Site.Kind)));
		return EExecutionStatus::COMPLETED;
	}
	Sender->SendChatMessage(TEXT("Un site existe déjà ici."), FLinearColor::Yellow);
	return EExecutionStatus::UNCOMPLETED;
}

// ------------------------------------------------------------- /pf_difficulte
APFCommand_Difficulte::APFCommand_Difficulte()
{
	CommandName = TEXT("pf_difficulte");
	Usage = LOCTEXT("Usage_Difficulte", "/pf_difficulte [off|facile|difficile|extreme]");
	MinNumberOfArguments = 0;
}

EExecutionStatus APFCommand_Difficulte::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(this);
	if (!Heat) { return EExecutionStatus::UNCOMPLETED; }

	const TCHAR* const Names[] = { PF_TR(TEXT("désactivée"), TEXT("off")), PF_TR(TEXT("facile"), TEXT("easy")), PF_TR(TEXT("difficile"), TEXT("hard")), PF_TR(TEXT("extrême"), TEXT("extreme")) };
	if (Arguments.Num() == 0)
	{
		Sender->SendChatMessage(PF_PRINTF(TEXT("Chaleur : %s"), TEXT("Heat: %s"), Names[FMath::Clamp(static_cast<int32>(Heat->GetDifficulty()), 0, 3)]));
		return EExecutionStatus::COMPLETED;
	}
	// La difficulté se choisit avant de créer la partie : la changer ensuite est une commande de test.
	const AFGPlayerController* Player = Sender->GetPlayer();
	if ((Player && !Player->IsLocalController()) || !PFSettings::AreTestCommandsAllowed(GetWorld()))
	{
		Sender->SendChatMessage(PF_TR(TEXT("La difficulté se choisit avant de créer la partie."), TEXT("The difficulty is chosen before creating the game.")), FLinearColor::Red);
		return EExecutionStatus::INSUFFICIENT_PERMISSIONS;
	}
	const FString Arg = Arguments[0].ToLower();
	EPFHeatDifficulty Level = EPFHeatDifficulty::Realistic;
	if (Arg == TEXT("off") || Arg == TEXT("desactive")) { Level = EPFHeatDifficulty::Off; }
	else if (Arg == TEXT("facile") || Arg == TEXT("easy")) { Level = EPFHeatDifficulty::Easy; }
	else if (Arg == TEXT("realiste") || Arg == TEXT("réaliste") || Arg == TEXT("difficile") || Arg == TEXT("hard")) { Level = EPFHeatDifficulty::Realistic; }
	else if (Arg == TEXT("extreme") || Arg == TEXT("extrême")) { Level = EPFHeatDifficulty::Extreme; }
	else { return EExecutionStatus::BAD_ARGUMENTS; }

	Heat->SetDifficulty(Level);
	Sender->SendChatMessage(PF_PRINTF(TEXT("Chaleur : %s"), TEXT("Heat: %s"), Names[FMath::Clamp(static_cast<int32>(Level), 0, 3)]));
	return EExecutionStatus::COMPLETED;
}

// --------------------------------------------------------------- /pf_chaleur
APFCommand_Chaleur::APFCommand_Chaleur()
{
	CommandName = TEXT("pf_chaleur");
	Usage = LOCTEXT("Usage_Chaleur", "/pf_chaleur");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Chaleur::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = GetSenderPawn(Sender);
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Pawn);
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(Pawn);
	if (!Pawn || !Heat || !Buildables) { return EExecutionStatus::UNCOMPLETED; }

	TArray<AFGBuildableFactory*> Factories;
	Buildables->GetTypedBuildable<AFGBuildableFactory>(Factories);

	// Machine qui chauffe la plus proche, et appareil de refroidissement le plus proche.
	AFGBuildableFactory* Nearest = nullptr;
	AFGBuildableFactory* NearestCooler = nullptr;
	const APFColdReservoir* NearestReservoir = nullptr;
	float BestReservoirSq = FMath::Square(3000.f);
	float BestSq = FMath::Square(3000.f);
	float BestCoolerSq = FMath::Square(3000.f);
	for (AFGBuildableFactory* Factory : Factories)
	{
		const float DistSq = FVector::DistSquared(Factory->GetActorLocation(), Pawn->GetActorLocation());
		if (const APFColdReservoir* Reservoir = Cast<APFColdReservoir>(Factory))
		{
			if (DistSq < BestReservoirSq) { BestReservoirSq = DistSq; NearestReservoir = Reservoir; }
			continue;
		}
		// Mêmes règles que le calcul de chaleur (une seule source de vérité).
		if (APFHeatSubsystem::IsCoolerDevice(Factory))
		{
			if (DistSq < BestCoolerSq) { BestCoolerSq = DistSq; NearestCooler = Factory; }
			continue;
		}
		if (APFHeatSubsystem::IsThermalLoad(Factory) && DistSq < BestSq) { BestSq = DistSq; Nearest = Factory; }
	}

	Sender->SendChatMessage(PF_PRINTF(TEXT("Machines suivies : %d"), TEXT("Machines tracked: %d"), Heat->GetTrackedCount()));

	if (NearestCooler)
	{
		float Capacity = 0.f;
		if (const APFRadiator* Radiator = Cast<APFRadiator>(NearestCooler)) { Capacity = Radiator->GetCoolingCapacity(); }
		else if (const APFFluidCooler* Cooler = Cast<APFFluidCooler>(NearestCooler)) { Capacity = Cooler->GetCoolingCapacity(); }
		Sender->SendChatMessage(PF_PRINTF(TEXT("%s : refroidit de %.0f °C (%s)"), TEXT("%s: cools by %.0f °C (%s)"), *NearestCooler->GetName(), Capacity,
			NearestCooler->IsProducing() ? PF_TR(TEXT("en marche"), TEXT("running")) : PF_TR(TEXT("à l'arrêt : électricité ?"), TEXT("stopped: power?"))));
	}

	if (NearestReservoir)
	{
		const float Exchange = NearestReservoir->GetLastExchange();
		Sender->SendChatMessage(PF_PRINTF(TEXT("Réservoir de froid : %.0f %% (%s)"), TEXT("Cold reservoir: %.0f%% (%s)"), NearestReservoir->GetFillRatio() * 100.f,
			Exchange > 0.5f ? *PF_PRINTF(TEXT("se charge de %.0f °C"), TEXT("storing %.0f °C"), Exchange)
			: Exchange < -0.5f ? *PF_PRINTF(TEXT("rend %.0f °C"), TEXT("releasing %.0f °C"), -Exchange)
			: PF_TR(TEXT("au repos"), TEXT("idle"))));
	}

	if (!Nearest)
	{
		Sender->SendChatMessage(PF_TR(TEXT("Aucune machine qui chauffe à moins de 30 m."), TEXT("No machine producing heat within 30 m.")), FLinearColor::Yellow);
		return EExecutionStatus::COMPLETED;
	}

	const FPFMachineHeat State = Heat->GetHeat(Nearest);
	Sender->SendChatMessage(PF_PRINTF(TEXT("%s : %.0f °C (cible %.0f °C, refroidissement %.0f °C), rendement %.0f %%%s"), TEXT("%s: %.0f °C (target %.0f °C, cooling %.0f °C), efficiency %.0f%%%s"),
		*Nearest->GetName(), State.Temperature, State.TargetTemperature, State.Cooling, State.SpeedMultiplier * 100.f,
		State.bShutdown ? PF_TR(TEXT(", ARRÊT DE SÉCURITÉ"), TEXT(", SAFETY SHUTDOWN")) : TEXT("")));

	// Réseau thermique de la machine
	const FPFThermalNetwork* Network = Heat->GetNetworkOf(Nearest);
	if (Network && (Network->CableCount > 0 || Network->Coolers.Num() > 0))
	{
		Sender->SendChatMessage(PF_PRINTF(TEXT("Réseau thermique : %d machine(s), %d refroidisseur(s), %d câble(s) — chaleur %.0f °C, refroidissement dispo %.0f °C, évacué %.0f °C"), TEXT("Thermal network: %d machine(s), %d cooler(s), %d cable(s) — heat %.0f °C, cooling available %.0f °C, removed %.0f °C"),
			Network->Machines.Num(), Network->Coolers.Num(), Network->CableCount, Network->Demand, Network->Supply, Network->Flow));
	}
	else
	{
		Sender->SendChatMessage(PF_TR(TEXT("Réseau thermique : aucun (branche un câble thermique sur le port du côté droit de la machine)."), TEXT("Thermal network: none (connect a thermal cable to the port on the machine's right side).")), FLinearColor::Yellow);
	}

	// Emplacements de shards (diagnostic de l'amélioration « 2 shards par emplacement »).
	if (UFGInventoryComponent* Inventory = Nearest->GetPotentialInventory())
	{
		UClass* ShardClass = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));
		FString Sizes;
		for (int32 Index = 0; Index < Inventory->GetSizeLinear(); ++Index)
		{
			Sizes += FString::Printf(TEXT("%s%d"), Sizes.IsEmpty() ? TEXT("") : TEXT(", "), Inventory->GetSlotSize(Index, ShardClass));
		}
		Sender->SendChatMessage(PF_PRINTF(TEXT("Emplacements shards (tailles) : %s — max %.0f %%"), TEXT("Power shard slots (sizes): %s — max %.0f%%"), *Sizes, Nearest->GetCurrentMaxPotential() * 100.f));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_donner
namespace
{
	/**
	 * Objet par son nom court : objets du mod (PFDesc_<Nom>, ex. Lithium, Glace), sinon objets du jeu
	 * (Desc_<Nom> dans Parts ou RawResources, ex. NuclearWaste, OreUranium, IronPlate). Quelques alias en français.
	 */
	TSubclassOf<UFGItemDescriptor> FindItemByName(const FString& Input)
	{
		static const TMap<FString, FString> Aliases = {
			{ TEXT("dechets"), TEXT("NuclearWaste") }, { TEXT("déchets"), TEXT("NuclearWaste") },
			{ TEXT("uranium"), TEXT("OreUranium") }, { TEXT("fer"), TEXT("OreIron") }, { TEXT("cuivre"), TEXT("OreCopper") },
			{ TEXT("charbon"), TEXT("Coal") }, { TEXT("soufre"), TEXT("Sulfur") }, { TEXT("bauxite"), TEXT("OreBauxite") },
			{ TEXT("quartz"), TEXT("RawQuartz") }, { TEXT("pierre"), TEXT("Stone") }, { TEXT("acier"), TEXT("SteelIngot") },
		};
		const FString* Alias = Aliases.Find(Input.ToLower());
		const FString Name = Alias ? *Alias : Input;

		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass(), UPFEquipmentDescBase::StaticClass(), UPFNobeliskDescBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->GetName().Equals(TEXT("PFDesc_") + Name, ESearchCase::IgnoreCase)) { return Class; }
			}
		}
		for (const TCHAR* Root : { TEXT("/Game/FactoryGame/Resource/Parts/"), TEXT("/Game/FactoryGame/Resource/RawResources/") })
		{
			const FString Path = FString::Printf(TEXT("%s%s/Desc_%s.Desc_%s_C"), Root, *Name, *Name, *Name);
			if (UClass* Class = LoadClass<UFGItemDescriptor>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Class; }
		}
		return nullptr;
	}
}

APFCommand_Donner::APFCommand_Donner()
{
	CommandName = TEXT("pf_donner");
	Usage = LOCTEXT("Usage_Donner", "/pf_donner <objet> [quantité] — ex. /pf_donner lithium 100, /pf_donner dechets 50, /pf_donner IronPlate 200");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Donner::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(GetSenderPawn(Sender));
	UFGInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr;
	if (!Inventory) { return EExecutionStatus::UNCOMPLETED; }

	const TSubclassOf<UFGItemDescriptor> Item = FindItemByName(Arguments[0]);
	if (!Item)
	{
		Sender->SendChatMessage(FString::Printf(TEXT("Objet inconnu : %s (nom du mod comme lithium, glace, aimantpermanent, ou du jeu comme NuclearWaste, IronPlate)"), *Arguments[0]), FLinearColor::Yellow);
		return EExecutionStatus::BAD_ARGUMENTS;
	}
	const EResourceForm Form = UFGItemDescriptor::GetForm(Item);
	if (Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS)
	{
		Sender->SendChatMessage(TEXT("Les fluides ne vont pas dans l'inventaire : utilise un réservoir ou une machine."), FLinearColor::Yellow);
		return EExecutionStatus::BAD_ARGUMENTS;
	}

	const int32 Wanted = Arguments.IsValidIndex(1) ? FMath::Clamp(FCString::Atoi(*Arguments[1]), 1, 10000) : 100;
	const int32 Added = Inventory->AddStack(FInventoryStack(Wanted, Item), true);
	Sender->SendChatMessage(FString::Printf(TEXT("%d x %s ajouté(s)%s"), Added, *UFGItemDescriptor::GetItemName(Item).ToString(),
		Added < Wanted ? TEXT(" (inventaire plein)") : TEXT("")));
	return Added > 0 ? EExecutionStatus::COMPLETED : EExecutionStatus::UNCOMPLETED;
}

// ---------------------------------------------------------------- /pf_viser
APFCommand_Viser::APFCommand_Viser()
{
	CommandName = TEXT("pf_viser");
	Usage = LOCTEXT("Usage_Viser", "/pf_viser : vise un endroit d'un bâtiment, donne Location / Rotation pour son Blueprint");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Viser::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGPlayerController* Controller = Sender ? Sender->GetPlayer() : nullptr;
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	if (!Controller || !Pawn) { return EExecutionStatus::UNCOMPLETED; }

	// Rayon depuis la caméra, sur 50 m, dans la direction du regard (le réticule).
	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	FCollisionQueryParams Params(TEXT("PFViser"), true, Pawn);
	// Ce que voit le pistolet de construction (démontage, remplacement) : son propre canal, « BuildGun » (23/12, câbles thermiques).
	FHitResult GunHit;
	Pawn->GetWorld()->LineTraceSingleByChannel(GunHit, ViewLocation, ViewLocation + ViewRotation.Vector() * 5000.f, ECC_GameTraceChannel5, Params);
	const AActor* GunTarget = GunHit.GetActor();
	const bool bCanDismantle = GunTarget && GunTarget->Implements<UFGDismantleInterface>() && IFGDismantleInterface::Execute_CanDismantle(GunTarget);
	const FString GunText = FString::Printf(TEXT("Pistolet : %s (pièce %s), %s"), *GetNameSafe(GunTarget), *GetNameSafe(GunHit.GetComponent()), bCanDismantle ? TEXT("démontable") : TEXT("pas démontable"));
	Sender->SendChatMessage(GunText);
	UE_LOG(LogProjetFusion, Display, TEXT("[pf_viser] %s"), *GunText);
	FHitResult Hit;
	if (!Pawn->GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 5000.f, ECC_Visibility, Params) || !Hit.GetActor())
	{
		Sender->SendChatMessage(TEXT("Rien de visé à moins de 50 m."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}

	const AActor* Target = Hit.GetActor();
	const FTransform& Frame = Target->GetActorTransform();
	// Repère du bâtiment : pivot au sol au centre, +X = avant (mêmes axes que dans son Blueprint).
	const FVector Local = Frame.InverseTransformPosition(Hit.ImpactPoint);
	const FVector Normal = Frame.InverseTransformVectorNoScale(Hit.ImpactNormal);
	const float Yaw = FMath::RoundToFloat(FMath::RadiansToDegrees(FMath::Atan2(Normal.Y, Normal.X)) / 5.f) * 5.f;
	auto Round10 = [](float V) { return FMath::RoundToFloat(V / 10.f) * 10.f; };

	Sender->SendChatMessage(FString::Printf(TEXT("%s (pièce %s)"), *Target->GetClass()->GetName().LeftChop(2), *GetNameSafe(Hit.GetComponent())));
	Sender->SendChatMessage(FString::Printf(TEXT("Location (%.0f, %.0f, %.0f)  — Rotation (0, 0, %.0f) pour une connexion tournée vers l'extérieur"),
		Round10(Local.X), Round10(Local.Y), Round10(Local.Z), Yaw));
	Sender->SendChatMessage(FString::Printf(TEXT("Monde : (%.0f, %.0f, %.0f)"), Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Hit.ImpactPoint.Z));
	UE_LOG(LogProjetFusion, Display, TEXT("[pf_viser] %s %s : local (%.1f, %.1f, %.1f), normale locale (%.2f, %.2f, %.2f), monde %s"),
		*Target->GetName(), *GetNameSafe(Hit.GetComponent()), Local.X, Local.Y, Local.Z, Normal.X, Normal.Y, Normal.Z, *Hit.ImpactPoint.ToString());
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_son
APFCommand_Son::APFCommand_Son()
{
	CommandName = TEXT("pf_son");
	Usage = LOCTEXT("Usage_Son", "/pf_son [0-400] : volume des sons des machines du mod en % (100 = normal)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Son::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	if (!Sender) { return EExecutionStatus::UNCOMPLETED; }
	if (Arguments.Num() > 0)
	{
		if (!Arguments[0].IsNumeric())
		{
			Sender->SendChatMessage(PF_TR(TEXT("Donne un nombre : /pf_son 100 = normal, 50 = moitié, 0 = coupé."), TEXT("Enter a number: /pf_son 100 = normal, 50 = half, 0 = muted.")), FLinearColor::Yellow);
			return EExecutionStatus::BAD_ARGUMENTS;
		}
		FPFSoundBank::SetUserPercent(FCString::Atof(*Arguments[0]));
	}
	Sender->SendChatMessage(PF_PRINTF(TEXT("Sons des machines du mod : %.0f %%"), TEXT("Mod machine sounds: %.0f%%"), FPFSoundBank::GetUserPercent()));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_port
APFCommand_Port::APFCommand_Port()
{
	CommandName = TEXT("pf_port");
	Usage = LOCTEXT("Usage_Port", "/pf_port [annuler] : met le port thermique de ce type de machine au point visé (ou revient à sa place d'origine)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Port::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGPlayerController* Controller = Sender ? Sender->GetPlayer() : nullptr;
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	if (!Controller || !Pawn) { return EExecutionStatus::UNCOMPLETED; }

	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	FCollisionQueryParams Params(TEXT("PFPort"), true, Pawn);
	FHitResult Hit;
	if (!Pawn->GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 3000.f, ECC_Visibility, Params))
	{
		Sender->SendChatMessage(TEXT("Visez la paroi de la machine (à moins de 30 m)."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}

	// Les bâtiments du jeu n'ont pas de collision à eux (instances du jeu) : on prend la machine qui chauffe la plus proche
	// du point visé (pivot à moins de 25 m).
	AFGBuildableFactory* Machine = Cast<AFGBuildableFactory>(Hit.GetActor());
	if (!Machine || (!APFHeatSubsystem::IsThermalLoad(Machine) && !APFHeatSubsystem::IsCoolerDevice(Machine)))
	{
		Machine = nullptr;
		float BestSq = FMath::Square(2500.f);
		TArray<AFGBuildableFactory*> Factories;
		if (AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(Pawn->GetWorld())) { Buildables->GetTypedBuildable<AFGBuildableFactory>(Factories); }
		for (AFGBuildableFactory* Factory : Factories)
		{
			if (!IsValid(Factory) || (!APFHeatSubsystem::IsThermalLoad(Factory) && !APFHeatSubsystem::IsCoolerDevice(Factory))) { continue; }
			const float DistSq = FVector::DistSquared(Factory->GetActorLocation(), Hit.ImpactPoint);
			if (DistSq < BestSq) { BestSq = DistSq; Machine = Factory; }
		}
	}
	if (!Machine)
	{
		Sender->SendChatMessage(TEXT("Aucune machine avec port thermique près du point visé."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}
	const FString ClassName = Machine->GetClass()->GetName();

	if (Arguments.Num() > 0 && Arguments[0].ToLower().StartsWith(TEXT("annul")))
	{
		const bool bRemoved = APFHeatSubsystem::ClearPortSpotOverride(ClassName);
		Sender->SendChatMessage(bRemoved ? FString::Printf(TEXT("%s : le port revient à sa place d'origine (ports libres)."), *ClassName.LeftChop(2))
			: FString::Printf(TEXT("%s : pas d'emplacement choisi à annuler."), *ClassName.LeftChop(2)));
		return EExecutionStatus::COMPLETED;
	}

	// Repère de la machine. Sortie = normale de la face, à l'horizontale ; point de branchement 20 cm devant la paroi
	// (le modèle du port tient dans les 24 cm derrière ce point, comme pour les emplacements calculés).
	const FTransform& Frame = Machine->GetActorTransform();
	FVector Normal = Frame.InverseTransformVectorNoScale(Hit.ImpactNormal);
	Normal.Z = 0.f;
	if (!Normal.Normalize())
	{
		Sender->SendChatMessage(TEXT("Visez une paroi verticale (pas le dessus ni le dessous)."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}
	const float Yaw = FMath::RoundToFloat(FMath::RadiansToDegrees(FMath::Atan2(Normal.Y, Normal.X)) / 5.f) * 5.f;
	const FVector Facing = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Local = Frame.InverseTransformPosition(Hit.ImpactPoint) + Facing * 20.f;
	const FVector Rounded(FMath::RoundToFloat(Local.X), FMath::RoundToFloat(Local.Y), FMath::RoundToFloat(Local.Z));
	APFHeatSubsystem::SetPortSpotOverride(ClassName, Rounded, Yaw);

	Sender->SendChatMessage(FString::Printf(TEXT("%s : port thermique en (%.0f, %.0f, %.0f), sortie %.0f°. Tous les ports libres de ce type y vont."),
		*ClassName.LeftChop(2), Rounded.X, Rounded.Y, Rounded.Z, Yaw), FLinearColor::Green);
	Sender->SendChatMessage(TEXT("Un port déjà relié garde sa place : démontez son câble et reposez-le."));
	UE_LOG(LogProjetFusion, Display, TEXT("[pf_port] { TEXT(\"%s\"), FVector(%.0f.f, %.0f.f, %.0f.f), %.0f.f },  (machine %s)"),
		*ClassName, Rounded.X, Rounded.Y, Rounded.Z, Yaw, *Machine->GetName());
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_fluide
namespace PFFluidProbe
{
	enum class EKind : uint8 { PipeMk3, Pipe, PortIn, PortOut, Other };

	struct FBoxRef
	{
		TWeakObjectPtr<UObject> Owner;                  // tuyau, pompe, réservoir… ou le port de la machine
		IFGFluidIntegrantInterface* Integrant = nullptr;
		TWeakObjectPtr<UFGPipeConnectionComponent> Link; // une connexion de l'élément : sert à voir si le réseau change
		EKind Kind = EKind::Other;
		FString Name;
		FVector Where = FVector::ZeroVector;
		float PipeFlowLimit = 0.f;                      // tuyaux : mFlowLimit du bâtiment (m³/s)
	};

	struct FState
	{
		TArray<FBoxRef> Boxes;
		int32 NetworkID = INDEX_NONE;
		TWeakObjectPtr<UCommandSender> Who;
		FTSTicker::FDelegateHandle Ticker;
		int32 Elapsed = 0;
		int32 Duration = 30;
		double StartTotal = 0.0;
		double StartPorts = 0.0;
		double LastTotal = 0.0;
		int32 Anomalies = 0;
		FString WorstAnomaly;
		bool bClosed = false;
	};
	FState State;

	const TCHAR* KindName(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::PipeMk3: return TEXT("tuyau Mk3");
		case EKind::Pipe: return TEXT("tuyau");
		case EKind::PortIn: return TEXT("entrée de machine");
		case EKind::PortOut: return TEXT("sortie de machine");
		default: return TEXT("pompe/jonction/réservoir");
		}
	}

	void Say(const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		if (UCommandSender* Sender = State.Who.Get()) { Sender->SendChatMessage(Text, Color); }
		UE_LOG(LogProjetFusion, Display, TEXT("[pf_fluide] %s"), *Text);
	}

	/** bFromTicker : appelé pendant la mesure, qui renvoie ensuite faux (le ticker se retire seul). */
	void Stop(const FString& Why, bool bFromTicker = false)
	{
		if (!bFromTicker && State.Ticker.IsValid()) { FTSTicker::GetCoreTicker().RemoveTicker(State.Ticker); }
		State.Ticker.Reset();
		if (!Why.IsEmpty()) { Say(Why, FLinearColor::Yellow); }
		State.Boxes.Reset();
		State.NetworkID = INDEX_NONE;
	}

	/** Une mesure. Renvoie faux quand la mesure est finie (ou impossible). */
	bool Sample(float)
	{
		double Total = 0.0, Max = 0.0, Ports = 0.0;
		int32 Bad = 0;
		FString Worst;
		float WorstScore = 0.f;
		for (const FBoxRef& Ref : State.Boxes)
		{
			if (!Ref.Owner.IsValid() || !Ref.Integrant)
			{
				Stop(TEXT("Mesure arrêtée : un élément du réseau a été démonté."), true);
				return false;
			}
			if (const UFGPipeConnectionComponent* Link = Ref.Link.Get(); Link && Link->GetPipeNetworkID() != State.NetworkID)
			{
				Stop(TEXT("Mesure arrêtée : le réseau a changé (tuyau ajouté ou retiré). Relancez /pf_fluide."), true);
				return false;
			}
			const FFluidBox* Box = Ref.Integrant->GetFluidBox();
			if (!Box) { continue; }
			Total += Box->Content;
			Max += Box->MaxContent;
			if (Ref.Kind == EKind::PortIn || Ref.Kind == EKind::PortOut) { Ports += Box->Content; }

			// Anomalies : contenu non fini ou négatif, au-delà du trop-plein permis par le jeu, débit au-delà de la limite.
			const float Allowed = Box->MaxContent * (1.f + Box->MaxOverfillPct);
			float Score = 0.f;
			FString What;
			if (!FMath::IsFinite(Box->Content)) { Score = 1000.f; What = TEXT("contenu invalide (NaN)"); }
			else if (Box->Content < -0.001f) { Score = -Box->Content; What = FString::Printf(TEXT("contenu négatif %.3f m³"), Box->Content); }
			else if (Box->Content > Allowed + 0.01f)
			{
				Score = Box->Content - Allowed;
				What = FString::Printf(TEXT("contenu %.2f m³ > %.2f permis (max %.2f + %.0f %%)"), Box->Content, Allowed, Box->MaxContent, Box->MaxOverfillPct * 100.f);
			}
			else if (Box->FlowLimit > 0.f && FMath::Abs(Box->FlowThrough) > Box->FlowLimit * 1.02f + 0.01f)
			{
				Score = FMath::Abs(Box->FlowThrough) - Box->FlowLimit;
				What = FString::Printf(TEXT("débit %.0f m³/min > limite %.0f"), FMath::Abs(Box->FlowThrough) * 60.f, Box->FlowLimit * 60.f);
			}
			if (Score > 0.f)
			{
				++Bad;
				if (Score > WorstScore)
				{
					WorstScore = Score;
					Worst = FString::Printf(TEXT("%s %s en (%.0f, %.0f, %.0f) : %s"), KindName(Ref.Kind), *Ref.Name, Ref.Where.X, Ref.Where.Y, Ref.Where.Z, *What);
				}
			}
		}

		if (State.Elapsed == 0)
		{
			State.StartTotal = Total;
			State.StartPorts = Ports;
		}
		const double Step = Total - State.LastTotal;
		State.LastTotal = Total;
		if (Bad > 0)
		{
			State.Anomalies += Bad;
			if (!Worst.IsEmpty()) { State.WorstAnomaly = Worst; }
			UE_LOG(LogProjetFusion, Warning, TEXT("[pf_fluide] t=%d s : %d anomalie(s), la pire : %s"), State.Elapsed, Bad, *Worst);
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[pf_fluide] t=%d s : total %.3f m³ (max %.1f), ports des machines %.3f m³, variation %+.3f m³/s"),
			State.Elapsed, Total, Max, Ports, State.Elapsed > 0 ? Step : 0.0);
		if (State.Elapsed > 0 && State.Elapsed % 5 == 0 && State.Elapsed < State.Duration)
		{
			Say(FString::Printf(TEXT("t=%d s : total %.2f m³ (%+.2f depuis le début, soit %+.1f m³/min)%s"), State.Elapsed, Total, Total - State.StartTotal,
				(Total - State.StartTotal) * 60.0 / State.Elapsed, Bad > 0 ? *FString::Printf(TEXT(", %d anomalie(s)"), Bad) : TEXT("")));
		}

		if (State.Elapsed >= State.Duration)
		{
			const double Delta = Total - State.StartTotal;
			const double PerMinute = Delta * 60.0 / FMath::Max(1, State.Duration);
			Say(FString::Printf(TEXT("Fin (%d s) : total %.2f → %.2f m³ (%+.2f, soit %+.1f m³/min) ; ports des machines %.2f → %.2f m³."),
				State.Duration, State.StartTotal, Total, Delta, PerMinute, State.StartPorts, Ports), FLinearColor::Green);
			if (State.bClosed)
			{
				const double Tolerance = FMath::Max(0.5, Max * 0.002);
				if (FMath::Abs(Delta) > Tolerance)
				{
					Say(FString::Printf(TEXT("RÉSEAU FERMÉ : %+.2f m³ en %d s → du fluide est %s par la simulation."), Delta, State.Duration,
						Delta > 0 ? TEXT("CRÉÉ") : TEXT("PERDU")), FLinearColor::Red);
				}
				else
				{
					Say(TEXT("Réseau fermé : contenu constant (pas de création ni de perte)."), FLinearColor::Green);
				}
			}
			else
			{
				Say(TEXT("Réseau avec machines : comparez la variation avec (débit produit − débit consommé). Contenu qui monte sans arrêt alors que tout est consommé = création."));
			}
			if (State.Anomalies > 0)
			{
				Say(FString::Printf(TEXT("%d anomalie(s) relevée(s) ; la dernière pire : %s (détail par seconde dans le log)."), State.Anomalies, *State.WorstAnomaly), FLinearColor::Red);
			}
			else
			{
				Say(TEXT("Aucune anomalie (ni débordement, ni débit au-delà de la limite)."));
			}
			Stop(FString(), true);
			return false;
		}
		++State.Elapsed;
		return true;
	}
}

APFCommand_Fluide::APFCommand_Fluide()
{
	CommandName = TEXT("pf_fluide");
	Usage = LOCTEXT("Usage_Fluide", "/pf_fluide [secondes|stop] : mesure le réseau de tuyaux visé (contenu total, débordements, tuyaux Mk3)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Fluide::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	using namespace PFFluidProbe;
	AFGPlayerController* Controller = Sender ? Sender->GetPlayer() : nullptr;
	APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	UWorld* World = Pawn ? Pawn->GetWorld() : nullptr;
	if (!World) { return EExecutionStatus::UNCOMPLETED; }

	if (Arguments.Num() > 0 && Arguments[0].ToLower() == TEXT("stop"))
	{
		State.Who = Sender;
		Stop(TEXT("Mesure arrêtée."));
		return EExecutionStatus::COMPLETED;
	}
	if (State.Ticker.IsValid())
	{
		Sender->SendChatMessage(TEXT("Une mesure est déjà en cours (/pf_fluide stop pour l'arrêter)."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}
	int32 Seconds = 30;
	if (Arguments.Num() > 0 && Arguments[0].IsNumeric()) { Seconds = FMath::Clamp(FCString::Atoi(*Arguments[0]), 5, 600); }

	// Élément visé : une connexion de tuyau sur l'acteur touché, sinon la connexion de tuyau la plus proche (5 m).
	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	FCollisionQueryParams Params(TEXT("PFFluide"), true, Pawn);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 3000.f, ECC_Visibility, Params))
	{
		Sender->SendChatMessage(TEXT("Visez un tuyau (à moins de 30 m)."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}
	TArray<AFGBuildable*> All;
	if (AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(World)) { Buildables->GetTypedBuildable<AFGBuildable>(All); }

	int32 NetworkID = INDEX_NONE;
	if (const AActor* Actor = Hit.GetActor())
	{
		TInlineComponentArray<UFGPipeConnectionComponent*> Links(Actor);
		for (const UFGPipeConnectionComponent* Link : Links)
		{
			if (Link && Link->GetPipeNetworkID() != INDEX_NONE) { NetworkID = Link->GetPipeNetworkID(); break; }
		}
	}
	if (NetworkID == INDEX_NONE)
	{
		float BestSq = FMath::Square(500.f);
		for (const AFGBuildable* Buildable : All)
		{
			if (!IsValid(Buildable) || FVector::DistSquared(Buildable->GetActorLocation(), Hit.ImpactPoint) > FMath::Square(6000.f)) { continue; }
			TInlineComponentArray<UFGPipeConnectionComponent*> Links(Buildable);
			for (const UFGPipeConnectionComponent* Link : Links)
			{
				if (!Link || Link->GetPipeNetworkID() == INDEX_NONE) { continue; }
				const float DistSq = FVector::DistSquared(Link->GetComponentLocation(), Hit.ImpactPoint);
				if (DistSq < BestSq) { BestSq = DistSq; NetworkID = Link->GetPipeNetworkID(); }
			}
		}
	}
	if (NetworkID == INDEX_NONE)
	{
		Sender->SendChatMessage(TEXT("Pas de tuyau relié à un réseau près du point visé (visez le tuyau lui-même ou une de ses extrémités)."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}

	// Tous les éléments du réseau (une boîte de fluide chacun ; un port de machine est sa propre boîte).
	State = FState();
	State.NetworkID = NetworkID;
	State.Who = Sender;
	State.Duration = Seconds;
	TSet<IFGFluidIntegrantInterface*> Seen;
	int32 Counts[5] = { 0, 0, 0, 0, 0 };
	float Mk3PipeLimit = 0.f, Mk3BoxMin = TNumericLimits<float>::Max(), Mk3BoxMax = 0.f;
	for (AFGBuildable* Buildable : All)
	{
		if (!IsValid(Buildable)) { continue; }
		TInlineComponentArray<UFGPipeConnectionComponent*> Links(Buildable);
		for (UFGPipeConnectionComponent* Link : Links)
		{
			if (!Link || Link->GetPipeNetworkID() != NetworkID) { continue; }
			IFGFluidIntegrantInterface* Integrant = Link->GetFluidIntegrant();
			if (!Integrant || Seen.Contains(Integrant)) { continue; }
			Seen.Add(Integrant);
			FBoxRef Ref;
			Ref.Integrant = Integrant;
			Ref.Link = Link;
			Ref.Name = Buildable->GetName();
			Ref.Where = Link->GetComponentLocation();
			if (UFGPipeConnectionFactory* Port = Cast<UFGPipeConnectionFactory>(Link))
			{
				Ref.Owner = Port;
				Ref.Kind = Port->GetPipeConnectionType() == EPipeConnectionType::PCT_PRODUCER ? EKind::PortOut : EKind::PortIn;
				Ref.Name += TEXT(".") + Port->GetName();
			}
			else if (AFGBuildablePipeline* Pipe = Cast<AFGBuildablePipeline>(Buildable))
			{
				Ref.Owner = Pipe;
				Ref.Kind = Pipe->GetClass()->GetName().StartsWith(TEXT("Build_TuyauMk3")) ? EKind::PipeMk3 : EKind::Pipe;
				Ref.PipeFlowLimit = Pipe->GetFlowLimit();
				if (Ref.Kind == EKind::PipeMk3)
				{
					Mk3PipeLimit = FMath::Max(Mk3PipeLimit, Ref.PipeFlowLimit);
					if (const FFluidBox* Box = Integrant->GetFluidBox())
					{
						Mk3BoxMin = FMath::Min(Mk3BoxMin, Box->FlowLimit);
						Mk3BoxMax = FMath::Max(Mk3BoxMax, Box->FlowLimit);
					}
				}
			}
			else
			{
				Ref.Owner = Buildable;
				Ref.Kind = EKind::Other;
			}
			++Counts[static_cast<int32>(Ref.Kind)];
			State.Boxes.Add(Ref);
		}
	}
	State.bClosed = Counts[static_cast<int32>(EKind::PortIn)] + Counts[static_cast<int32>(EKind::PortOut)] == 0;

	FString Fluid = TEXT("vide");
	int32 GameCount = -1;
	if (AFGPipeSubsystem* Pipes = AFGPipeSubsystem::Get(World))
	{
		if (AFGPipeNetwork* Network = Pipes->FindPipeNetwork(NetworkID))
		{
			GameCount = Network->NumFluidIntegrants();
			if (const TSubclassOf<UFGItemDescriptor> Desc = Network->GetFluidDescriptor())
			{
				Fluid = UFGItemDescriptor::GetItemName(Desc).ToString()
					+ (UFGItemDescriptor::GetForm(Desc) == EResourceForm::RF_GAS ? TEXT(", gaz") : TEXT(", liquide"));
			}
		}
	}
	Say(FString::Printf(TEXT("Réseau %d (%s) : %d tuyau(x) Mk3, %d autre(s) tuyau(x), %d sortie(s) et %d entrée(s) de machine, %d pompe(s)/jonction(s)/réservoir(s)%s. Mesure pendant %d s."),
		NetworkID, *Fluid, Counts[0], Counts[1], Counts[3], Counts[2], Counts[4],
		GameCount >= 0 && GameCount != State.Boxes.Num() ? *FString::Printf(TEXT(" (le jeu en compte %d)"), GameCount) : TEXT(""), Seconds), FLinearColor::Green);
	if (Counts[0] > 0)
	{
		const bool bSame = FMath::IsNearlyEqual(Mk3BoxMin, Mk3PipeLimit, 0.01f) && FMath::IsNearlyEqual(Mk3BoxMax, Mk3PipeLimit, 0.01f);
		Say(FString::Printf(TEXT("Tuyaux Mk3 : limite du bâtiment %.0f m³/min, limite dans la simulation %.0f à %.0f m³/min%s."),
			Mk3PipeLimit * 60.f, Mk3BoxMin * 60.f, Mk3BoxMax * 60.f, bSame ? TEXT("") : TEXT(" ← DIFFÉRENTES")), bSame ? FLinearColor::White : FLinearColor::Red);
	}
	if (State.bClosed)
	{
		Say(TEXT("Réseau fermé (aucune machine) : le contenu total doit rester constant."));
	}
	if (PFFluidProbe::Sample(0.f))
	{
		State.Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&PFFluidProbe::Sample), 1.f);
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_retirer
APFCommand_Retirer::APFCommand_Retirer()
{
	CommandName = TEXT("pf_retirer");
	Usage = LOCTEXT("Usage_Retirer", "/pf_retirer [tout] : retire le site ajouté à la main le plus proche (30 m), ou tous");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Retirer::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = GetSenderPawn(Sender);
	APFSitesSubsystem* Sites = APFSitesSubsystem::Get(Pawn);
	if (!Pawn || !Sites) { return EExecutionStatus::UNCOMPLETED; }

	const bool bAll = Arguments.Num() > 0 && Arguments[0].ToLower() == TEXT("tout");
	TArray<FString> Lines;
	const int32 Count = Sites->RemoveSites(Pawn->GetActorLocation(), 3000.f, bAll, Lines);
	for (const FString& Line : Lines) { Sender->SendChatMessage(Line); }
	if (Count == 0 && Lines.Num() == 0)
	{
		Sender->SendChatMessage(bAll ? TEXT("Aucun site ajouté à la main.") : TEXT("Aucun site ajouté à la main à moins de 30 m."), FLinearColor::Yellow);
	}
	return Count > 0 ? EExecutionStatus::COMPLETED : EExecutionStatus::UNCOMPLETED;
}

// ---------------------------------------------------------------- /pf_tp
APFCommand_Tp::APFCommand_Tp()
{
	CommandName = TEXT("pf_tp");
	Usage = LOCTEXT("Usage_Tp", "/pf_tp [lithium|terresrares|helium] [numéro] : liste les sites, ou téléporte au-dessus de l'un d'eux");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Tp::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = GetSenderPawn(Sender);
	APFSitesSubsystem* Sites = APFSitesSubsystem::Get(Pawn);
	if (!Pawn || !Sites) { return EExecutionStatus::UNCOMPLETED; }

	// Filtre par type (facultatif) puis numéro (1 = premier).
	bool bFilter = false;
	EPFSiteKind Kind = EPFSiteKind::Lithium;
	int32 ArgIndex = 0;
	if (Arguments.IsValidIndex(0) && APFSitesSubsystem::KindFromString(Arguments[0], Kind)) { bFilter = true; ArgIndex = 1; }
	TArray<FPFSite> List;
	for (const FPFSite& Site : Sites->GetAllSites())
	{
		if (!bFilter || Site.Kind == Kind) { List.Add(Site); }
	}
	if (List.Num() == 0)
	{
		Sender->SendChatMessage(TEXT("Aucun site."), FLinearColor::Yellow);
		return EExecutionStatus::UNCOMPLETED;
	}

	if (!Arguments.IsValidIndex(ArgIndex))
	{
		// Liste numérotée.
		for (int32 Index = 0; Index < List.Num(); ++Index)
		{
			const FPFSite& Site = List[Index];
			const TCHAR* Purity = Site.Purity == RP_Pure ? TEXT("pur") : (Site.Purity == RP_Inpure ? TEXT("impur") : TEXT("normal"));
			Sender->SendChatMessage(FString::Printf(TEXT("%d. %s %s (%.0f, %.0f)"), Index + 1, *APFSitesSubsystem::KindToString(Site.Kind), Purity, Site.Location.X, Site.Location.Y));
		}
		Sender->SendChatMessage(bFilter ? FString::Printf(TEXT("/pf_tp %s <numéro> pour y aller"), *APFSitesSubsystem::KindToString(Kind)) : FString(TEXT("/pf_tp <numéro> pour y aller")));
		return EExecutionStatus::COMPLETED;
	}

	const int32 Number = FCString::Atoi(*Arguments[ArgIndex]);
	if (!List.IsValidIndex(Number - 1))
	{
		Sender->SendChatMessage(FString::Printf(TEXT("Numéro entre 1 et %d."), List.Num()), FLinearColor::Yellow);
		return EExecutionStatus::BAD_ARGUMENTS;
	}
	const FPFSite& Site = List[Number - 1];
	Sites->TeleportToSite(Pawn, Site);
	Sender->SendChatMessage(FString::Printf(TEXT("Téléporté au-dessus de : %s (%.0f, %.0f)"), *APFSitesSubsystem::KindToString(Site.Kind), Site.Location.X, Site.Location.Y));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_zone
APFCommand_Zone::APFCommand_Zone()
{
	CommandName = TEXT("pf_zone");
	Usage = LOCTEXT("Usage_Zone", "/pf_zone : région et brouillard (volumes d'atmosphère) à ta position ; relevé complet dans le log");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Zone::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = GetSenderPawn(Sender);
	if (!Pawn) { return EExecutionStatus::UNCOMPLETED; }
	UWorld* World = Pawn->GetWorld();
	const FVector Here = Pawn->GetActorLocation();

	// Région de la carte (nom affiché sur la carte du jeu).
	{
		const TSubclassOf<UFGMapArea> Area = PFGetMapAreaAt(World, Here);
		const bool bHelium = Area && GetNameSafe(Area).Contains(PFBalance::HeliumAreaKeyword);
		Sender->SendChatMessage(PF_PRINTF(TEXT("Région : %s (%s)%s"), TEXT("Region: %s (%s)%s"), Area ? *UFGMapArea::GetAreaDisplayName(Area).ToString() : PF_TR(TEXT("aucune"), TEXT("none")),
			*GetNameSafe(Area), bHelium ? PF_TR(TEXT(" — riche en hélium"), TEXT(" — rich in helium")) : TEXT("")));
	}

	// Volumes d'atmosphère (brouillard local) : ceux qui contiennent le joueur, et le relevé de tous dans le log.
	int32 Count = 0;
	for (TActorIterator<AFGAtmosphereVolume> It(World); It; ++It)
	{
		AFGAtmosphereVolume* Volume = *It;
		FExponentialFogSettings Fog;
		Volume->GetSettings(Fog);
		const FBox Box = Volume->GetComponentsBoundingBox(true);
		const bool bInside = Volume->EncompassesPoint(Here);
		const FString Line = PF_PRINTF(TEXT("%s%s : biome %s, priorité %.0f, brouillard densité %.4f%s (%s), hauteur %.0f, X %.0f à %.0f, Y %.0f à %.0f, Z %.0f à %.0f"), TEXT("%s%s: biome %s, priority %.0f, fog density %.4f%s (%s), height %.0f, X %.0f to %.0f, Y %.0f to %.0f, Z %.0f to %.0f"),
			bInside ? PF_TR(TEXT("ICI → "), TEXT("HERE → ")) : TEXT(""), *Volume->GetName(), *GetNameSafe(Volume->mBiome), Volume->GetPriority(),
			Fog.FogDensity, Fog.EnableFogDensity ? TEXT("") : PF_TR(TEXT(" (non réglée)"), TEXT(" (not set)")), Fog.EnableFogDensity ? PF_TR(TEXT("réglée"), TEXT("set")) : PF_TR(TEXT("défaut"), TEXT("default")),
			Fog.FogHeight, Box.Min.X, Box.Max.X, Box.Min.Y, Box.Max.Y, Box.Min.Z, Box.Max.Z);
		UE_LOG(LogProjetFusion, Display, TEXT("[Zone] %s"), *Line);
		if (bInside) { Sender->SendChatMessage(Line); }
		++Count;
	}
	Sender->SendChatMessage(PF_PRINTF(TEXT("%d volume(s) d'atmosphère sur la carte, relevé dans le log ([Zone])."), TEXT("%d atmosphere volume(s) on the map, listed in the log ([Zone])."), Count));
	return EExecutionStatus::COMPLETED;
}

APFCommand_Phases::APFCommand_Phases()
{
	CommandName = TEXT("pf_phases");
	Usage = LOCTEXT("Usage_Phases", "/pf_phases : phases de l'ascenseur spatial ; /pf_phases <numéro> : passer à cette phase (sauvegarde de test seulement)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Phases::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGGamePhaseManager* Manager = AFGGamePhaseManager::Get(this);
	if (!Manager) { Sender->SendChatMessage(TEXT("Gestionnaire de phases introuvable")); return EExecutionStatus::UNCOMPLETED; }
	if (Arguments.Num() > 0)
	{
		if (!Arguments[0].IsNumeric()) { return EExecutionStatus::BAD_ARGUMENTS; }
		const int32 Index = FCString::Atoi(*Arguments[0]);
		const bool bDone = Manager->SetGamePhaseFromGamePhaseIndex(Index);
		Sender->SendChatMessage(FString::Printf(TEXT("Passage à la phase %d : %s"), Index, bDone ? TEXT("fait") : TEXT("refusé par le jeu")));
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] /pf_phases %d : %s"), Index, bDone ? TEXT("fait") : TEXT("refusé"));
	}
	for (const FString& Line : PFArche::Describe(Manager))
	{
		Sender->SendChatMessage(Line);
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] %s"), *Line);
	}
	return EExecutionStatus::COMPLETED;
}

APFCommand_Arche::APFCommand_Arche()
{
	CommandName = TEXT("pf_arche");
	Usage = LOCTEXT("Usage_Arche", "/pf_arche : état de l'Arche ; montage | depart : aperçu ; faille [1 à 4 | tout] : ouverture de la faille ; fin : arrête l'aperçu ; lumiere <x> : luminosité");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Arche::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APFArcheSubsystem* Arche = APFArcheSubsystem::Trouver(this);
	if (!Arche) { Sender->SendChatMessage(TEXT("Sous-système de l'Arche introuvable")); return EExecutionStatus::UNCOMPLETED; }
	const FString Action = Arguments.Num() > 0 ? Arguments[0].ToLower() : FString();
	if (Action == TEXT("montage") || Action == TEXT("depart"))
	{
		const bool bDepart = Action == TEXT("depart");
		if (!Arche->LancerApercu(bDepart ? EPFArcheApercu::Depart : EPFArcheApercu::Montage))
		{
			Sender->SendChatMessage(TEXT("Aperçu impossible :"));
			for (const FString& Line : Arche->Decrire()) { Sender->SendChatMessage(Line); }
			return EExecutionStatus::UNCOMPLETED;
		}
		Sender->SendChatMessage(bDepart ? TEXT("Aperçu du départ (2 min, sans le vaisseau) : visée et porte, tir vers 50 s, faille vers 62 s, onde de choc vers 104 s.")
			: TEXT("Aperçu du montage (50 s) : regarde au-dessus de l'ascenseur spatial."));
		FVector Faille;
		const APawn* Pawn = GetSenderPawn(Sender);
		if (bDepart && Pawn && Arche->GetFaille(Faille))
		{
			static const TCHAR* Caps[8] = { TEXT("nord"), TEXT("nord-est"), TEXT("est"), TEXT("sud-est"), TEXT("sud"), TEXT("sud-ouest"), TEXT("ouest"), TEXT("nord-ouest") };
			const FVector Vers = Faille - Pawn->GetActorLocation();
			const double Cap = FMath::RadiansToDegrees(FMath::Atan2(Vers.X, -Vers.Y)); // nord du jeu = -Y
			const int32 Secteur = ((FMath::RoundToInt32(Cap / 45.0) % 8) + 8) % 8;
			Sender->SendChatMessage(FString::Printf(TEXT("La faille s'ouvre au %s, à %.0f degrés au-dessus de l'horizon."), Caps[Secteur],
				FMath::RadiansToDegrees(FMath::Atan2(Vers.Z, Vers.Size2D()))));
		}
		return EExecutionStatus::COMPLETED;
	}
	if (Action == TEXT("faille"))
	{
		static const TCHAR* Noms[] = { TEXT("ancienne"), TEXT("naissance"), TEXT("déchirure"), TEXT("implosion"), TEXT("tourbillon") };
		const bool bTous = Arguments.Num() < 2 || Arguments[1].ToLower() == TEXT("tout");
		if (!bTous)
		{
			if (!Arguments[1].IsNumeric()) { return EExecutionStatus::BAD_ARGUMENTS; }
			const int32 Style = FCString::Atoi(*Arguments[1]);
			if (Style < 0 || Style > FPFArcheOuverture::NbStyles) { return EExecutionStatus::BAD_ARGUMENTS; }
			Arche->SetOuverture(Style);
		}
		if (!Arche->LancerOuverture(bTous))
		{
			Sender->SendChatMessage(TEXT("Aperçu impossible :"));
			for (const FString& Line : Arche->Decrire()) { Sender->SendChatMessage(Line); }
			return EExecutionStatus::UNCOMPLETED;
		}
		Sender->SendChatMessage(bTous ? FString(TEXT("Ouverture de la faille, 20 s chacune : 1 naissance, 2 déchirure, 3 implosion, 4 tourbillon. Pour en choisir une : /pf_arche faille 3"))
			: FString::Printf(TEXT("Ouverture %d (%s), 20 s. Elle servira aussi au vrai lancement, jusqu'à la fin de la partie."), Arche->GetOuverture(), Noms[Arche->GetOuverture()]));
		return EExecutionStatus::COMPLETED;
	}
	if (Action == TEXT("fin")) { Arche->LancerApercu(EPFArcheApercu::Aucun); Sender->SendChatMessage(TEXT("Aperçu arrêté.")); return EExecutionStatus::COMPLETED; }
	if (Action == TEXT("lumiere"))
	{
		if (Arguments.Num() < 2) { return EExecutionStatus::BAD_ARGUMENTS; }
		Arche->SetLumiere(FCString::Atof(*Arguments[1]));
		Sender->SendChatMessage(FString::Printf(TEXT("Lumière de l'Arche x%.2f (jusqu'à la fin de la partie)"), Arche->GetLumiere()));
		return EExecutionStatus::COMPLETED;
	}
	if (!Action.IsEmpty()) { return EExecutionStatus::BAD_ARGUMENTS; }
	for (const FString& Line : Arche->Decrire())
	{
		Sender->SendChatMessage(Line);
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] %s"), *Line);
	}
	return EExecutionStatus::COMPLETED;
}

#undef LOCTEXT_NAMESPACE
