#include "Thermal/PFSupportPlacement.h"
#include "Hologram/FGWallAttachmentHologram.h"
#include "Patching/NativeHookManager.h"

void PFSupportPlacement::InstallHooks()
{
	AFGWallAttachmentHologram* Sample = GetMutableDefault<AFGWallAttachmentHologram>();
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGWallAttachmentHologram::CheckValidPlacement, Sample,
		[](AFGWallAttachmentHologram* Self)
		{
			const UClass* Built = Self ? Self->GetBuildClass().Get() : nullptr;
			if (!Built) { return; }
			const FString Name = Built->GetName();
			const bool bCeilingSupport = Name.StartsWith(TEXT("Build_SupportCablePlafond"));
			if (!bCeilingSupport && !Name.StartsWith(TEXT("Build_SupportCableMural"))) { return; }
			// L'axe X du support s'éloigne de la surface : vers le bas sous un plafond, à peu près horizontal contre un mur.
			const bool bOnCeiling = Self->GetActorForwardVector().Z < -0.7;
			if (bCeilingSupport && !bOnCeiling) { Self->AddConstructDisqualifier(UPFCDCeilingOnly::StaticClass()); }
			if (!bCeilingSupport && bOnCeiling) { Self->AddConstructDisqualifier(UPFCDWallOnly::StaticClass()); }
		});
}
