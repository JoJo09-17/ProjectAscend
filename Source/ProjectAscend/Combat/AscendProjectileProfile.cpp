#include "Combat/AscendProjectileProfile.h"

UAscendProjectileProfile::UAscendProjectileProfile()
{
    for (const FName Parameter : {FName(TEXT("Divergence")), FName(TEXT("FlowFeedback"))})
    {
        auto& Track = TrailSolverCurves.AddDefaulted_GetRef();
        Track.Parameter = Parameter;
        const bool bDivergence = Parameter == TEXT("Divergence");
        Track.Flight.EditorCurveData.AddKey(0.f, 1.f);
        Track.Flight.EditorCurveData.AddKey(.25f, bDivergence ? 1.15f : 1.f);
        Track.DissipationDelta.EditorCurveData.AddKey(0.f, 0.f);
        Track.DissipationDelta.EditorCurveData.AddKey(1.f, bDivergence ? -.15f : -.1f);
    }
}
