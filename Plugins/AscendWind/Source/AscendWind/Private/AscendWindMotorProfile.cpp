#include "AscendWindMotorProfile.h"

UAscendWindMotorProfile::UAscendWindMotorProfile()
{
    StrengthOverLife.EditorCurveData.AddKey(0.f,1.f);
    StrengthOverLife.EditorCurveData.AddKey(1.f,1.f);
}

void UAscendWindMotorProfile::PostLoad()
{
    Super::PostLoad();
    if (StrengthCurve_DEPRECATED)
    {
        StrengthOverLife.EditorCurveData = StrengthCurve_DEPRECATED->FloatCurve;
        StrengthOverLife.ExternalCurve = nullptr;
        StrengthCurve_DEPRECATED = nullptr;
    }
}
