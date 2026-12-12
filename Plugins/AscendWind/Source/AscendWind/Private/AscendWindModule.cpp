#include "Modules/ModuleManager.h"
#include "Interfaces/IPluginManager.h"
#include "ShaderCore.h"

class FAscendWindModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("AscendWind"));
        if (Plugin.IsValid())
        {
            AddShaderSourceDirectoryMapping(TEXT("/AscendWind"), Plugin->GetBaseDir() / TEXT("Shaders"));
        }
    }
};

IMPLEMENT_MODULE(FAscendWindModule, AscendWind)
