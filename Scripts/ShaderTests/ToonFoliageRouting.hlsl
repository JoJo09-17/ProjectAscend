// Standalone DXC compile-time regression: PS output must fold to (1,1,1,1).
// IDs mirror ShadingCommon.ush; no mock implementation of routing is used.
#define SHADINGMODELID_DEFAULT_LIT 1
#define SHADINGMODELID_TWOSIDED_FOLIAGE 7
#define SHADINGMODELID_JOJOTOON 13
#include "JoJoToonSurface.ush"

float4 PSMain(float4 Position : SV_Position) : SV_Target0
{
    bool Valid = JoJoToonSurfaceProfile(7u, 0.0) == 1u
        && JoJoToonSurfaceProfile(7u, 1.0) == 1u
        && JoJoToonSurfaceProfile(7u, 0.42) == 1u
        && JoJoToonSurfaceProfile(1u, 0.0) == 0u
        && JoJoToonSurfaceProfile(1u, 3.0 / 255.0) == 3u
        && JoJoToonSurfaceProfile(13u, 7.0 / 255.0) == 7u
        && JoJoToonSurfaceProfile(2u, 1.0) == 0u;
    float2 Foliage = JoJoToonSurfaceDetail(7u, float4(.9, .0, .8, .7));
    float2 DefaultLit = JoJoToonSurfaceDetail(1u, float4(1./255., .1, .25, 0));
    Valid = Valid && all(Foliage == float2(1., .02))
        && all(DefaultLit == float2(1., .25));
    return Valid ? float4(1,1,1,1) : float4(0,0,0,0);
}
