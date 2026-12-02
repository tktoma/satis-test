#include "testModule.h"

DEFINE_LOG_CATEGORY(LogTestMod);

#define LOCTEXT_NAMESPACE "FtestModule"

void FtestModule::StartupModule()
{
	// Message visible dans FactoryGame.log si le mod est bien charge
	UE_LOG(LogTestMod, Warning, TEXT("=== Mod 'test' charge avec succes ! ==="));
}

void FtestModule::ShutdownModule()
{
	UE_LOG(LogTestMod, Warning, TEXT("=== Mod 'test' decharge ==="));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FtestModule, test)
