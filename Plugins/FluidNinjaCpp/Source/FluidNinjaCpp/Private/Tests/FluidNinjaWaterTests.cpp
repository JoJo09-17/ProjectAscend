#include "FluidNinjaWaterGrid.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFluidNinjaWaterConservationTest, "FluidNinja.Water2D.ConservationAndGravity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFluidNinjaWaterConservationTest::RunTest(const FString&)
{
    FFluidNinjaWaterGrid Grid;
    Grid.Initialize(40, 40, 2, FVector4(0.2, 0.1, 0.6, 0.35), {});
    const double Initial = Grid.TotalMass();
    auto CenterY = [&]() { double Sum = 0; for (int32 J = 0; J < Grid.Height; ++J) for (int32 I = 0; I < Grid.Width; ++I) Sum += Grid.Mass[J * Grid.Width + I] * J; return Sum / Grid.TotalMass(); };
    const double Before = CenterY();
    for (int32 I = 0; I < 360; ++I) Grid.Step(1.f / 120, 9.81f, 0.15f, 40);
    const double Error = FMath::Abs(Grid.TotalMass() - Initial) / Initial;
    TestTrue(TEXT("Closed tank conserves liquid to 0.01 percent"), Error < 0.0001);
    TestTrue(TEXT("Liquid falls under gravity"), CenterY() > Before + 5);
    for (float M : Grid.Mass) if (!FMath::IsFinite(M) || M < -0.00001 || M > 1.00001) { AddError(TEXT("Invalid liquid fraction")); break; }
    AddInfo(FString::Printf(TEXT("Mass %.8f -> %.8f; center y %.4f -> %.4f"), Initial, Grid.TotalMass(), Before, CenterY()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFluidNinjaWaterObstaclesTest, "FluidNinja.Water2D.ObstaclesAndInjection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFluidNinjaWaterObstaclesTest::RunTest(const FString&)
{
    FFluidNinjaWaterGrid Grid;
    Grid.Initialize(32, 32, 2, FVector4(0.1, 0.1, 0.4, 0.45), {FVector4(0.48, 0, 0.55, 1)});
    const double Initial = Grid.TotalMass();
    for (int32 I = 0; I < 240; ++I) Grid.Step(1.f / 120, 9.81f, 0.1f, 40);
    double RightMass = 0, SolidMass = 0;
    for (int32 J = 0; J < Grid.Height; ++J) for (int32 I = 0; I < Grid.Width; ++I)
    {
        if (I > 18) RightMass += Grid.Mass[J * Grid.Width + I];
        if (Grid.Solid[J * Grid.Width + I]) SolidMass += Grid.Mass[J * Grid.Width + I];
    }
    TestTrue(TEXT("Solid wall blocks liquid"), RightMass < 1.e-6 && SolidMass < 1.e-6);
    TestTrue(TEXT("Obstacle tank conserves volume"), FMath::Abs(Grid.TotalMass() - Initial) < Initial * 0.0001);
    Grid.Inject(FVector2D(0.8, 0.5), 0.1f, 0.7f, FVector2D(1, 0));
    TestTrue(TEXT("Explicit source adds water"), Grid.TotalMass() > Initial + 0.1);
    const double Added = Grid.TotalMass();
    Grid.Inject(FVector2D(0.8, 0.5), 0.1f, 0, FVector2D(-1, 0));
    TestEqual(TEXT("Impulse-only input preserves water"), Grid.TotalMass(), Added);
    Grid.Inject(FVector2D(0.8, 0.5), 0.1f, -1, FVector2D::ZeroVector);
    TestTrue(TEXT("Explicit drain removes water"), Grid.TotalMass() < Added);
    return true;
}
#endif
