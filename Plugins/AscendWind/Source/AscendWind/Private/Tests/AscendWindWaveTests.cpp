#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "AscendWindNinjaBridge.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendWindWaveTest,"Ascend.Wind.WaveMotor",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendWindWaveTest::RunTest(const FString&)
{
    auto* M=NewObject<UAscendWindMotorComponent>();M->MotorType=EAscendWindMotorType::Wave;
    M->Strength=300;M->Duration=0;M->WaveLength=1000;M->WaveDetailWeight=0;M->WaveSpeed=.5;M->WaveResponse=6;
    FAscendWindMotorGPU A,B;TestTrue(TEXT("Wave emits"),M->BuildGPUData(A,0,.016));
    TestEqual(TEXT("Appended enum preserves old type IDs"),A.BoxExtentType.W,4.f);
    TestEqual(TEXT("Trough has no artificial baseline wind"),GetAscendWindMotorAcceleration(A,FVector::ZeroVector).Size(),0.);
    TestTrue(TEXT("Quarter wavelength bends down through the original rotation arc"),FMath::IsNearlyEqual(GetAscendWindMotorAcceleration(A,FVector(250,0,0)).Z,-3600.,.01));
    TestTrue(TEXT("Wave swings both forward and back"),GetAscendWindMotorAcceleration(A,FVector(125,0,0)).X < -1000 && GetAscendWindMotorAcceleration(A,FVector(375,0,0)).X > 1000);
    TestTrue(TEXT("Half wavelength completes a rotation rather than holding a positive push"),GetAscendWindMotorAcceleration(A,FVector(500,0,0)).IsNearlyZero(.001));
    TestTrue(TEXT("One wavelength is periodic"),GetAscendWindMotorAcceleration(A,FVector(1000,0,0)).IsNearlyZero(.001));
    M->BuildGPUData(B,.5,.016);TestTrue(TEXT("Bending arc travels through a fixed point"),FMath::IsNearlyEqual(GetAscendWindMotorAcceleration(B,FVector::ZeroVector).Z,-3600.,.01));
    M->Duration=1;M->Playback=EAscendWindPlayback::Loop;M->RestartMotor();M->BuildGPUData(A,2.999,.016);M->BuildGPUData(B,3.001,.016);
    TestTrue(TEXT("Lifetime loops do not reset the spatial wave phase"),(GetAscendWindMotorAcceleration(A,FVector(200,0,0))-GetAscendWindMotorAcceleration(B,FVector(200,0,0))).Size()<36);
    M->SetWorldRotation(FRotator(0,90,0));M->BuildGPUData(A,4,.016);
    TestTrue(TEXT("Rotating the motor rotates the traveling wave"),GetAscendWindMotorAcceleration(A,FVector(0,125,0)).Y < -1000);
    auto* P=NewObject<UAscendWindMotorProfile>();P->MotorType=EAscendWindMotorType::Wave;P->WaveLength=800;P->WaveDetailLength=200;P->WaveSpeed=.25;P->WaveResponse=9;P->WaveDetailWeight=.8;
    M->Profile=P;M->BuildGPUData(A,8,.016);
    TestEqual(TEXT("DA coarse wavelength"),A.AxisX.W,800.f);TestEqual(TEXT("DA detail wavelength"),A.AxisY.W,200.f);
    TestEqual(TEXT("DA world phase"),A.AxisZ.W,2.f);TestEqual(TEXT("DA response"),A.DirectionStrength.W,9.f);TestEqual(TEXT("DA detail weight"),A.ShapeAndFalloff.W,.8f);
    M->SetMotorEnabled(false);TestFalse(TEXT("Disabled wave injects nothing"),M->BuildGPUData(A,10,.016));
    return true;
}
#endif

