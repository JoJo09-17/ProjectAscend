#pragma once
#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "ProfilingDebugging/CsvProfiler.h"

class UFluidNinjaCppComponent;
CSV_DECLARE_CATEGORY_EXTERN(FluidNinjaOptimization);

// A synchronous input sample only. No cache survives a sample, world switch,
// external Inject call, editor teardown or PIE boundary. Nested samples restore
// their caller's cache; UObject/physics operations remain on the game thread.
class FFluidNinjaTraceQueryScope
{
public:
    explicit FFluidNinjaTraceQueryScope(const UFluidNinjaCppComponent* InComponent);
    ~FFluidNinjaTraceQueryScope();
    FFluidNinjaTraceQueryScope(const FFluidNinjaTraceQueryScope&) = delete;
    FFluidNinjaTraceQueryScope& operator=(const FFluidNinjaTraceQueryScope&) = delete;
    static void AddIgnoredContainers(const UFluidNinjaCppComponent* Component, bool TraceOnlySurface, FCollisionQueryParams& Query);
private:
    static FFluidNinjaTraceQueryScope* Active;
    const UFluidNinjaCppComponent* Component;
    FFluidNinjaTraceQueryScope* Previous;
    TArray<const AActor*> Ignored;
    bool Built = false;
};
