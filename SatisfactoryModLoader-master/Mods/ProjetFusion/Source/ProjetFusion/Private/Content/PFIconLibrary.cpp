#include "Content/PFIconLibrary.h"
#include "Content/PFContentBase.h"
#include "Content/PFItems.h"
#include "Core/PFBalance.h"
#include "Engine/Texture2D.h"
#include "FGIconDatabaseSubsystem.h"
#include "FGIconLibrary.h"
#include "Misc/Crc.h"
#include "Patching/NativeHookManager.h"
#include "Resources/FGBuildDescriptor.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "Resources/FGResourceDescriptor.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"
#include "World/PFZoneBeacon.h"

namespace
{
	TObjectPtr<UFGIconLibrary>& Library()
	{
		static TObjectPtr<UFGIconLibrary> Object = nullptr;
		return Object;
	}

	/** Numéro tiré du nom : il reste le même d'une version à l'autre (il est enregistré avec les panneaux et les repères de la partie). */
	int32 StableId(const FString& Name, TSet<int32>& Used)
	{
		int32 Id = static_cast<int32>(FCrc::StrCrc32(*Name) % 30000u) + 1;
		while (Used.Contains(Id)) { Id = Id % 30000 + 1; }
		Used.Add(Id);
		return Id;
	}

	struct FPFIconDatabaseHook : public AFGIconDatabaseSubsystem
	{
		static void Install()
		{
			SUBSCRIBE_METHOD_AFTER(FPFIconDatabaseHook::ScanForIconLibraries, [](AFGIconDatabaseSubsystem* Self)
			{
				if (!Self || !Library()) { return; }
				(Self->*(&FPFIconDatabaseHook::mDiscoveredIconLibraries)).AddUnique(Library());
				(Self->*(&FPFIconDatabaseHook::mGlobalIconLibraries)).AddUnique(TSoftObjectPtr<UFGIconLibrary>(Library().Get()));
				UE_LOG(LogProjetFusion, Display, TEXT("[Icônes] %d icônes du mod ajoutées à celles du jeu"), Library()->mIconData.Num());
			});
		}
	};
}

void PFIconLibrary::Build()
{
	if (Library()) { return; }
	UPackage* Package = CreatePackage(TEXT("/ProjetFusion/PFIconLibrary"));
	UFGIconLibrary* Object = NewObject<UFGIconLibrary>(Package, FName(TEXT("PFIconLibrary")), RF_Public | RF_Standalone);
	PFKeepAlive(Object);
	Library() = Object;

	TArray<UClass*> Classes;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf(UFGItemDescriptor::StaticClass()) && !It->HasAnyClassFlags(CLASS_Abstract) && It->GetOutermost()->GetName() == TEXT("/Script/ProjetFusion")) { Classes.Add(*It); }
	}
	Classes.Sort([](const UClass& A, const UClass& B) { return A.GetName() < B.GetName(); });

	const TSet<UClass*> OnMap = { UPFDesc_Lithium::StaticClass(), UPFDesc_TerresRares::StaticClass(), UPFDesc_ZoneToxique::StaticClass(), UPFDesc_ZoneHelium::StaticClass() };
	TSet<int32> Used;
	for (UClass* Class : Classes)
	{
		const TSubclassOf<UFGItemDescriptor> Item(Class);
		UTexture2D* Texture = UFGItemDescriptor::GetBigIcon(Item);
		if (!Texture) { Texture = UFGItemDescriptor::GetSmallIcon(Item); }
		const FText Name = UFGItemDescriptor::GetItemName(Item);
		if (!Texture || Name.IsEmpty()) { continue; }
		FIconData Data;
		Data.Texture = TSoftObjectPtr<UObject>(Texture);
		Data.ItemDescriptor = TSoftClassPtr<UFGItemDescriptor>(Class);
		Data.IconName = Name;
		Data.DisplayNameOverride = true;
		if (OnMap.Contains(Class))
		{
			FIconData Stamp = Data;
			Stamp.ItemDescriptor.Reset();
			Stamp.IconType = EIconType::ESIT_MapStamp;
			Stamp.ID = StableId(TEXT("Carte_") + Class->GetName(), Used);
			Object->mIconData.Add(Stamp);
			if (!Class->IsChildOf(UFGResourceDescriptor::StaticClass())) { continue; }      // les zones ne sont pas des objets
		}
		Data.IconType = Class->IsChildOf(UFGBuildDescriptor::StaticClass()) ? EIconType::ESIT_Building
			: (Class->IsChildOf(UFGEquipmentDescriptor::StaticClass()) ? EIconType::ESIT_Equipment : EIconType::ESIT_Part);
		Data.ID = StableId(Class->GetName(), Used);
		Object->mIconData.Add(Data);
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Icônes] bibliothèque du mod : %d icônes"), Object->mIconData.Num());
}

void PFIconLibrary::InstallHooks()
{
	FPFIconDatabaseHook::Install();
}
