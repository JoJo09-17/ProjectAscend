#include "Environment/AscendEnvironmentProfile.h"
UAscendEnvironmentProfile::UAscendEnvironmentProfile()
{
 FireActorClass = FSoftObjectPath(TEXT("/Game/Environment/BP_SceneFire.BP_SceneFire_C"));
 SmokeActorClass = FSoftObjectPath(TEXT("/Game/Environment/BP_SceneSmoke.BP_SceneSmoke_C"));
 FirePreset = FSoftObjectPath(TEXT("/Game/Environment/DA_SceneFire.DA_SceneFire"));
 FireMaterial = FSoftObjectPath(TEXT("/Game/Environment/MI_SceneFire.MI_SceneFire"));
 SmokePreset = FSoftObjectPath(TEXT("/Game/Environment/DA_SceneSmoke.DA_SceneSmoke"));
 SmokeMaterial = FSoftObjectPath(TEXT("/Game/Environment/MI_SceneSmoke.MI_SceneSmoke"));
 ParticleSystem = FSoftObjectPath(TEXT("/Game/Environment/NS_SceneCombustionSource.NS_SceneCombustionSource"));
}
