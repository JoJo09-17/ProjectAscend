#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "AscendWindNinjaBridge.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendWindMotorLifecycleTest,"Ascend.Wind.MotorLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendWindMotorLifecycleTest::RunTest(const FString&)
{
    UAscendWindMotorComponent* M=NewObject<UAscendWindMotorComponent>();
    M->Strength=100.f; M->Duration=2.f; M->Playback=EAscendWindPlayback::Once;
    FRichCurve& C=M->StrengthOverLife.EditorCurveData;
    C.Reset(); C.AddKey(0.f,0.f); C.AddKey(2.f,1.f);
    FAscendWindMotorGPU A,B;
    TestTrue(TEXT("Once starts"),M->BuildGPUData(A,10.f,.016f));
    TestEqual(TEXT("First key is sampled"),A.DirectionStrength.W,0.f);
    TestTrue(TEXT("Midpoint emits"),M->BuildGPUData(A,11.f,.016f));
    TestEqual(TEXT("Seconds-based inline curve midpoint"),A.DirectionStrength.W,50.f);
    M->BuildGPUData(B,11.f,.016f);
    TestEqual(TEXT("Multiple consumers do not advance playback"),B.DirectionStrength.W,A.DirectionStrength.W);
    TestFalse(TEXT("Once stops exactly at duration"),M->BuildGPUData(A,12.f,.016f));
    TestTrue(TEXT("Completion is inspectable"),M->bPlaybackFinished);
    TestFalse(TEXT("Once remains stopped"),M->BuildGPUData(A,19.f,.016f));
    M->RestartMotor(); M->BuildGPUData(A,20.f,.016f);
    TestFalse(TEXT("Restart clears completion"),M->bPlaybackFinished);
    M->SetMotorEnabled(false); TestFalse(TEXT("Disabled emits nothing"),M->BuildGPUData(A,21.f,.016f));
    M->SetMotorEnabled(true); M->BuildGPUData(A,30.f,.016f);
    TestEqual(TEXT("Re-enable starts at first key"),A.DirectionStrength.W,0.f);
    M->Playback=EAscendWindPlayback::Loop; M->RestartMotor(); M->BuildGPUData(A,40.f,.016f);
    M->BuildGPUData(A,42.5f,.016f);
    TestEqual(TEXT("Loop wraps seconds"),A.DirectionStrength.W,25.f);
    M->BuildGPUData(A,44.f,.016f);
    TestEqual(TEXT("Loop boundary is first key"),A.DirectionStrength.W,0.f);
    M->Duration=0; M->Playback=EAscendWindPlayback::Once; M->RestartMotor(); M->BuildGPUData(A,50.f,.016f);
    TestTrue(TEXT("Zero duration is persistent"),M->BuildGPUData(A,500.f,.016f));
    C.Reset(); M->BuildGPUData(A,501.f,.016f);
    TestEqual(TEXT("Empty curve preserves strength"),A.DirectionStrength.W,100.f);
    UAscendWindMotorProfile* P=NewObject<UAscendWindMotorProfile>();
    P->Duration=1; P->Playback=EAscendWindPlayback::Once; P->Strength=200;
    P->StrengthOverLife.EditorCurveData.Reset(); P->StrengthOverLife.EditorCurveData.AddKey(0,.25f);
    M->Profile=P; M->RestartMotor(); M->BuildGPUData(A,600,.016f);
    TestEqual(TEXT("Shared DA curve applies"),A.DirectionStrength.W,50.f);
    TestFalse(TEXT("DA lifetime applies"),M->BuildGPUData(A,601,.016f));
    M->bOverrideProfilePlayback=true; M->RestartMotor(); M->BuildGPUData(A,610,.016f);
    TestTrue(TEXT("Instance can override DA lifetime"),M->BuildGPUData(A,620,.016f));
    TestEqual(TEXT("Instance empty curve overrides DA curve"),A.DirectionStrength.W,200.f);
    M->Profile=nullptr; M->MotorType=EAscendWindMotorType::Blocker;
    C.AddKey(0,.25f); M->RestartMotor(); M->BuildGPUData(A,630,.016f);
    TestEqual(TEXT("Blocker honors curve weight"),GetAscendWindMotorWeight(A,FVector::ZeroVector),.25f);
    M->MotorType=EAscendWindMotorType::Directional; M->SetMotionSample(FVector::ZeroVector,FVector(100,0,0));
    M->BuildGPUData(A,631,.016f);
    TestEqual(TEXT("Motion driven wind honors curve"),A.DirectionStrength.X,25.f);
    M->MotionResponseScale=.1f; M->BuildGPUData(B,631,.016f);
    TestTrue(TEXT("Release fades coupling without changing geometry"),FMath::IsNearlyEqual(B.ShapeAndFalloff.W,A.ShapeAndFalloff.W*.1f) && B.PositionRadius==A.PositionRadius);
    M->MotionResponseScale=0;
    TestFalse(TEXT("Released source no longer suppresses ambient wind"),M->BuildGPUData(B,631,.016f));
    M->MotionResponseScale=1;
    M->Duration=1; M->RestartMotor(); M->BuildGPUData(A,640,.016f);
    TestFalse(TEXT("Motion source obeys Once lifetime"),M->BuildGPUData(A,641,.016f));
    return true;
}
#endif
