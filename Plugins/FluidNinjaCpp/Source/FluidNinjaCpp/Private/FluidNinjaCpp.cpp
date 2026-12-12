#include "FluidNinjaCpp.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FFluidNinjaCppModule, FluidNinjaCpp)

// Capture hooks are editor-only and inert without the explicit -NinjaPerf flag.
#if WITH_EDITOR
void StartFluidNinjaPerformance();
void StopFluidNinjaPerformance();
void StartFluidNinjaEditorPreview();
void StopFluidNinjaEditorPreview();
#endif
void FFluidNinjaCppModule::StartupModule()
{
#if WITH_EDITOR
    StartFluidNinjaEditorPreview();
    StartFluidNinjaPerformance();
#endif
}
void FFluidNinjaCppModule::ShutdownModule()
{
#if WITH_EDITOR
    StopFluidNinjaEditorPreview();
    StopFluidNinjaPerformance();
#endif
}
