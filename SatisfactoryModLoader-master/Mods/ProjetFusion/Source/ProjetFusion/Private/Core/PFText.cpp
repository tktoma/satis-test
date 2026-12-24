#include "Core/PFText.h"
#include "Core/PFBalance.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"

namespace PFText
{
	struct FEnglishText { const TCHAR* Key; const TCHAR* French; const TCHAR* English; };
	static const FEnglishText EnglishTexts[] = {
#include "PFEnglish.inl"
	};

	bool IsFrench()
	{
		return FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName() == TEXT("fr");
	}

	void RegisterEnglish()
	{
		// Le jeu se choisit dans une vingtaine de langues : l'anglais partout, sauf en français. Unreal cherche d'abord la langue exacte
		// (« pt-BR »), puis sa racine (« pt »).
		static const TCHAR* const Languages[] = { TEXT("en"), TEXT("de"), TEXT("es"), TEXT("it"), TEXT("pt"), TEXT("pl"), TEXT("ru"), TEXT("uk"), TEXT("tr"), TEXT("ja"), TEXT("ko"),
			TEXT("zh"), TEXT("zh-Hans"), TEXT("zh-Hant"), TEXT("nl"), TEXT("sv"), TEXT("da"), TEXT("no"), TEXT("nb"), TEXT("fi"), TEXT("cs"), TEXT("sk"), TEXT("hu"), TEXT("ro"), TEXT("bg"),
			TEXT("el"), TEXT("th"), TEXT("vi"), TEXT("ar"), TEXT("fa"), TEXT("he"), TEXT("lt"), TEXT("lv"), TEXT("et"), TEXT("hr"), TEXT("sr"), TEXT("sl"), TEXT("id"), TEXT("ca") };
		TArray<FPolyglotTextData> Texts;
		Texts.Reserve(UE_ARRAY_COUNT(EnglishTexts));
		for (const FEnglishText& Entry : EnglishTexts)
		{
			FPolyglotTextData& Text = Texts.Emplace_GetRef(ELocalizedTextSourceCategory::Game, TEXT("ProjetFusion"), Entry.Key, Entry.French, TEXT("fr"));
			Text.AddLocalizedString(TEXT("fr"), Entry.French);
			for (const TCHAR* Language : Languages) { Text.AddLocalizedString(Language, Entry.English); }
		}
		FTextLocalizationManager::Get().RegisterPolyglotTextData(MakeArrayView(Texts.GetData(), Texts.Num()));
		UE_LOG(LogProjetFusion, Display, TEXT("Textes : %d phrases en anglais données au jeu, langue actuelle « %s »"), Texts.Num(), *FInternationalization::Get().GetCurrentLanguage()->GetName());
	}
}
