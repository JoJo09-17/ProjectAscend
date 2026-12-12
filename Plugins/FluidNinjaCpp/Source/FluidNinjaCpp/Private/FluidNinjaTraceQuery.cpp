#include "FluidNinjaTraceQuery.h"
#include "FluidNinjaCppComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

CSV_DEFINE_CATEGORY(FluidNinjaOptimization, true);
static TAutoConsoleVariable<int32> CVarOptimizeTraceQueries(
    TEXT("FluidNinja.OptimizeTraceQueries"), 1,
    TEXT("0: original per-point world scan. 1: skip surface-only scans and reuse world exclusions within a synchronous input sample."));

FFluidNinjaTraceQueryScope* FFluidNinjaTraceQueryScope::Active = nullptr;

FFluidNinjaTraceQueryScope::FFluidNinjaTraceQueryScope(const UFluidNinjaCppComponent* InComponent)
    : Component(InComponent), Previous(Active)
{
    check(IsInGameThread());
    Active = this;
}

FFluidNinjaTraceQueryScope::~FFluidNinjaTraceQueryScope()
{
    check(IsInGameThread() && Active == this);
    Active = Previous;
}

namespace
{
template <typename AddActorType>
void Collect(const UFluidNinjaCppComponent* Component, AddActorType&& AddActor)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_WorldActorScan);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, WorldActorScanMs);
    int32 Visited = 0;
    for (TActorIterator<AActor> It(Component->GetWorld()); It; ++It)
    {
        ++Visited;
        if (*It != Component->GetOwner() && It->FindComponentByClass<UFluidNinjaCppComponent>()) AddActor(*It);
    }
    CSV_CUSTOM_STAT(FluidNinjaOptimization, WorldScans, 1, ECsvCustomStatOp::Accumulate);
    CSV_CUSTOM_STAT(FluidNinjaOptimization, ActorsVisited, Visited, ECsvCustomStatOp::Accumulate);
}
}

void FFluidNinjaTraceQueryScope::AddIgnoredContainers(const UFluidNinjaCppComponent* InComponent, bool TraceOnlySurface, FCollisionQueryParams& Query)
{
    check(IsInGameThread());
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_TraceExclusions);
    const bool Optimized = CVarOptimizeTraceQueries.GetValueOnGameThread() != 0;
    // UPrimitiveComponent::LineTraceComponent forwards only the complex/material
    // flags to its body raycast; world actor exclusions are not consulted.
    if (Optimized && TraceOnlySurface) return;
    if (Optimized && Active && Active->Component == InComponent)
    {
        if (!Active->Built)
        {
            Collect(InComponent, [](const AActor* Actor) { Active->Ignored.Add(Actor); });
            Active->Built = true;
        }
        Query.AddIgnoredActors(Active->Ignored);
    }
    else
    {
        Collect(InComponent, [&Query](const AActor* Actor) { Query.AddIgnoredActor(Actor); });
    }
}
