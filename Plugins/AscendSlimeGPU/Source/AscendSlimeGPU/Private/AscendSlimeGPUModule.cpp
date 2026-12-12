#include "Modules/ModuleManager.h"
#include "Interfaces/IPluginManager.h"
#include "ShaderCore.h"

void StartAscendSlimeSurfaceRendering();
void StopAscendSlimeSurfaceRendering();

class FAscendSlimeGPUModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("AscendSlimeGPU"));
        if (Plugin) { AddShaderSourceDirectoryMapping(TEXT("/Plugin/AscendSlimeGPU"), Plugin->GetBaseDir() / TEXT("Shaders")); }
        StartAscendSlimeSurfaceRendering();
    }
    virtual void ShutdownModule() override { StopAscendSlimeSurfaceRendering(); }
};
IMPLEMENT_MODULE(FAscendSlimeGPUModule, AscendSlimeGPU)
