#include "Scrapheart.h"
#include "Modules/ModuleManager.h"
#include "ScrapPad.h"

DEFINE_LOG_CATEGORY(LogScrap);

class FScrapheartModule : public FDefaultGameModuleImpl
{
	virtual void ShutdownModule() override { ScrapPad::Stop(); }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FScrapheartModule, Scrapheart, "Scrapheart");
