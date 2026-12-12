#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FluidNinjaCppComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSaberWeaponNinjaTest, "Ascend.Combat.Saber.WeaponNinja",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSaberWeaponNinjaTest::RunTest(const FString&)
{
    auto* Saved = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Manny = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Saved || !Manny) { AddError(TEXT("Saber assets missing")); return false; }
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Hero = World->SpawnActor<AAscendCharacterBase>();
    auto* PS = World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(PS);
    auto* Combat = Hero->MeleeCombat.Get();
    Combat->Profile = DuplicateObject<UAscendMeleeProfile>(Saved, Hero);
    Combat->Profile->bFireWeaponNinjaTrace = true;
    Hero->GetMesh()->SetSkeletalMesh(Manny);
    Hero->DispatchBeginPlay();
    auto* Weapon = Cast<UStaticMeshComponent>(Combat->WeaponVisual);
    if (!Weapon) { AddError(TEXT("Static weapon fixture missing")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    auto* SocketMesh = DuplicateObject<UStaticMesh>(Weapon->GetStaticMesh(), Hero);
    Combat->Profile->WeaponNinjaSockets = {TEXT("TestBase"), TEXT("TestMiddle"), TEXT("TestTip")};
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Socket = NewObject<UStaticMeshSocket>(SocketMesh);
        Socket->SocketName = Combat->Profile->WeaponNinjaSockets[I];
        Socket->RelativeLocation = FVector(I * 7, I * I * 3, I * 40 + 10);
        SocketMesh->AddSocket(Socket);
    }
    Weapon->SetStaticMesh(SocketMesh);
    auto* Elements = Hero->FindComponentByClass<UAscendElementComponent>();
    auto* ASC = Hero->GetAbilitySystemComponent();
    Elements->InitializeAbilitySystem(ASC);
    auto* Canvas = NewObject<UFluidNinjaCppComponent>(Hero);
    Hero->AddInstanceComponent(Canvas);
    auto* Surface = NewObject<UStaticMeshComponent>(Hero);
    Surface->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
    Surface->SetWorldScale3D(FVector(10)); Surface->RegisterComponent();
    Canvas->TraceMeshComponent = Surface; Canvas->InitDone = true;
    Canvas->UseCustomTraceSource = true; Canvas->CustomTraceSourcePosition = FVector(10, 10, 100);
    Combat->BindWeaponNinjaCanvas();
    auto Sample = [&]() { Canvas->OnCollectExternalInputs.Broadcast(1.f / 60.f); };
    Sample(); TestEqual(TEXT("No element produces no weapon fire"), Combat->GetWeaponNinjaSampleCount(), 0);
    TestTrue(TEXT("Fire can be selected"), Elements->SetElement(EAscendElement::Fire));
    const float Energy = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
    Sample();
    TestEqual(TEXT("Fire selected while idle produces no blade input"), Combat->GetWeaponNinjaSampleCount(), 0);
    Combat->WeaponVisual->AddWorldOffset(FVector(0, 25, 0)); Sample();
    TestEqual(TEXT("Walking weapon motion does not write fire"), Combat->GetWeaponNinjaSampleCount(), 0);
    auto* Attack = NewObject<UAscendMeleeAbility>(Hero);
    Combat->ActiveAbility = Attack;
    Sample();
    TestEqual(TEXT("Each configured socket is sampled during an attack"), Combat->GetWeaponNinjaSampleCount(), 3);
    const FTransform Blade = Combat->GetBladeTransform();
    for (int32 I = 0; I < 3; ++I)
        TestTrue(TEXT("Sample matches socket world transform"), Combat->WeaponNinjaPoints[I].Equals(Weapon->GetSocketLocation(Combat->Profile->WeaponNinjaSockets[I]), .01));
    const int32 BeforeReorder = Combat->WeaponNinjaGeneration;
    Combat->Profile->WeaponNinjaSockets.Swap(0, 2); Sample();
    TestTrue(TEXT("Socket reordering resets velocity history"), BeforeReorder != Combat->WeaponNinjaGeneration);
    TestTrue(TEXT("Trace changes leave damage geometry unchanged"), Combat->GetBladeTransform().Equals(Blade));
    Combat->Profile->WeaponNinjaSockets.Add(TEXT("TestBase"));
    Combat->Profile->WeaponNinjaSockets.Add(NAME_None);
    Combat->Profile->WeaponNinjaSockets.Add(TEXT("MissingTraceSocket"));
    AddExpectedError(TEXT("socket 'MissingTraceSocket' missing"), EAutomationExpectedErrorFlags::Contains, 1);
    Sample(); Sample();
    TestEqual(TEXT("Duplicate, blank and missing sockets do not add origin stamps"), Combat->GetWeaponNinjaSampleCount(), 3);
    const auto Configured = Combat->Profile->WeaponNinjaSockets;
    Combat->Profile->WeaponNinjaSockets.Reset(); Sample();
    TestEqual(TEXT("Empty socket list disables sampling"), Combat->GetWeaponNinjaSampleCount(), 0);
    Combat->Profile->WeaponNinjaSockets = {TEXT("TestMiddle")}; Sample();
    TestEqual(TEXT("One socket is supported"), Combat->GetWeaponNinjaSampleCount(), 1);
    Combat->Profile->WeaponNinjaSockets = Configured; Sample();
    Weapon->SetRelativeScale3D(FVector(1.5, .75, 2));
    Weapon->AddLocalRotation(FRotator(12, 38, 4)); Sample();
    for (int32 I = 0; I < 3; ++I)
        TestTrue(TEXT("Socket samples follow weapon rotation and nonuniform scale"), Combat->WeaponNinjaPoints[I].Equals(Weapon->GetSocketLocation(Configured[I]), .01));
    const FVector Before = Combat->WeaponNinjaPoints.Last();
    Combat->WeaponVisual->AddWorldOffset(FVector(0, 25, 0)); Sample();
    TestTrue(TEXT("Sampling follows the actual equipped weapon"), Combat->WeaponNinjaPoints.Last().Equals(Before + FVector(0, 25, 0), .01));
    const int32 Generation = Combat->WeaponNinjaGeneration;
    Hero->SetActorLocation(FVector(1000, 0, 0)); Sample();
    TestTrue(TEXT("Teleport starts fresh trace identities"), Combat->WeaponNinjaGeneration != Generation);
    TestEqual(TEXT("Cosmetic fire consumes no energy"), ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), Energy);
    TestTrue(TEXT("Switch away from Fire"), Elements->SetElement(EAscendElement::Water));
    Sample(); TestEqual(TEXT("Other elements stop weapon fire"), Combat->GetWeaponNinjaSampleCount(), 0);
    Elements->SetElement(EAscendElement::Fire); Sample();
    TestTrue(TEXT("Reselecting Fire restores blade tracing"), Combat->GetWeaponNinjaSampleCount() > 0);
    Combat->ActiveAbility.Reset(); Sample();
    TestEqual(TEXT("Attack end clears blade input"), Combat->GetWeaponNinjaSampleCount(), 0);
    Combat->ActiveFighterSkill = Combat->Profile->SaberSkill1;
    Sample(); TestEqual(TEXT("Skill also enables socket input"), Combat->GetWeaponNinjaSampleCount(), 3);
    Combat->ActiveFighterSkill = nullptr;
    Sample(); TestEqual(TEXT("Skill end clears blade input"), Combat->GetWeaponNinjaSampleCount(), 0);
    Combat->Profile->bFireWeaponNinjaTrace = false; Sample();
    TestEqual(TEXT("DA can disable tracing"), Combat->GetWeaponNinjaSampleCount(), 0);
    Hero->Destroy();
    TestFalse(TEXT("EndPlay removes the canvas subscription"), Canvas->OnCollectExternalInputs.IsBound());
    PS->Destroy(); World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
