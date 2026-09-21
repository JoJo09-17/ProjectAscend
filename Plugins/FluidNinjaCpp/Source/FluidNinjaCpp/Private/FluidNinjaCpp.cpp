#include "FluidNinjaCpp.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FFluidNinjaCppModule, FluidNinjaCpp)

// Production integration deliberately excludes benchmark/smoke automation.
#if WITH_EDITOR
void StartFluidNinjaEditorPreview();
void StopFluidNinjaEditorPreview();
#endif
void FFluidNinjaCppModule::StartupModule()
{
#if WITH_EDITOR
    StartFluidNinjaEditorPreview();
#endif
}
void FFluidNinjaCppModule::ShutdownModule()
{
#if WITH_EDITOR
    StopFluidNinjaEditorPreview();
#endif
}
