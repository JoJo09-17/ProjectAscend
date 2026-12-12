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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFluidNinjaFlipSourceTest, "FluidNinja.Water2D.FLIP.SourceMotionAndExpiry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFluidNinjaFlipSourceTest::RunTest(const FString&)
{
    FFluidNinjaWaterGrid Grid;
    Grid.Initialize(32, 24, 2, FVector4(0,0,0,0), {FVector4(.6,0,.7,1)});
    auto Step = [&]() { Grid.StepFlip(1.f/120, 0, .2f, 16, .96f, .8f); };
    Step();
    TestEqual(TEXT("Dry until input"), Grid.TotalMass(), 0.0);
    Grid.Inject(FVector2D(.35,.5), .06f, .8f, FVector2D(3,0));
    const double Initial = Grid.TotalMass();
    TestTrue(TEXT("Source creates water"), Initial > 0);
    for (int32 I=0; I<45; ++I) Step();
    TestTrue(TEXT("Mass preserved before fade"), FMath::IsNearlyEqual(Grid.TotalMass(), Initial, .0001));
    double WeightedX = 0;
    for (int32 K=0; K<Grid.Mass.Num(); ++K)
    {
        WeightedX += Grid.Mass[K] * ((K%Grid.Width)+.5);
        if (K%Grid.Width >= 19 && Grid.Mass[K] > 0) AddError(TEXT("Water crossed solid wall"));
    }
    TestTrue(TEXT("Moves after input stops"), WeightedX > Initial * .36 * Grid.Width);
    for (int32 I=0; I<80; ++I) Step();
    TestEqual(TEXT("Released water expires"), Grid.TotalMass(), 0.0);
    return true;
}
#endif
