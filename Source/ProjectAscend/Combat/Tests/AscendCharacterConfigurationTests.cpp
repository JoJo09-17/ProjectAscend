#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/CharacterConfig/AscendCharacterProfile.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "Combat/AscendPlayer3CComponent.h"
#include "Combat/AscendPlayer3CProfile.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/Dragon/AscendDragonProfile.h"
#include "UObject/UnrealType.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterConfigurationTest,"Ascend.Combat.CharacterConfiguration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterConfigurationTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("ConfigWorld")));
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    auto* Hero=World->SpawnActor<AAscendPlayerCharacter>();
    auto* PS=World->SpawnActor<AAscendPlayerState>();Hero->SetPlayerState(PS);
    auto* P=NewObject<UAscendPlayerCharacterProfile>(Hero);
    P->MaxWalkSpeed=480;P->bCanAbsorbEnergy=true;P->InitialElement=EAscendElement::Fire;
    P->CameraFOV=82;P->RumbleScale=.4f;
    P->Player3CProfile=NewObject<UAscendPlayer3CProfile>(P);
    Hero->PlayerProfile=P;
    TestTrue(TEXT("Profile applies before play"),Hero->ApplyCharacterProfile());
    TArray<UAscendEnergyComponent*> EnergyComponents;Hero->GetComponents(EnergyComponents);
    TestEqual(TEXT("Exactly one element/energy component instance"),EnergyComponents.Num(),1);
    TestTrue(TEXT("Energy class lookup resolves the element system"),Hero->FindComponentByClass<UAscendEnergyComponent>()==Hero->Elements);
    TestEqual(TEXT("Movement comes from character profile"),Hero->GetCharacterMovement()->MaxWalkSpeed,480.f);
    TestEqual(TEXT("Camera comes from character profile"),Hero->GetTopDownCameraComponent()->FieldOfView,82.f);
    TestEqual(TEXT("Presentation comes from character profile"),Hero->CombatFeedback->RumbleScale,.4f);
    TestTrue(TEXT("3C profile is wired before its BeginPlay"),Hero->FindComponentByClass<UAscendPlayer3CComponent>()->Profile.Get()==P->Player3CProfile.Get());
    Hero->DispatchBeginPlay();
    TestEqual(TEXT("Player still begins without an active element"),Hero->Elements->GetElement(),EAscendElement::None);
    TestTrue(TEXT("Unified element component supports energy grant"),Hero->Elements->GrantEnergy(15));
    auto* ASC=Hero->GetAbilitySystemComponent();
    TestEqual(TEXT("Energy uses the same GAS gauge"),ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()),15.f);
    TestFalse(TEXT("Applying configuration cannot reset a running combatant"),Hero->ApplyCharacterProfile());
    TestEqual(TEXT("Refused reapply preserves energy"),ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()),15.f);
    // Asset pickers and runtime fallback must both enforce the player/enemy boundary.
    TestNull(TEXT("Player profile has no dragon field"),FindFProperty<FProperty>(UAscendPlayerCharacterProfile::StaticClass(),TEXT("DragonProfile")));
    TestNull(TEXT("Player profile has no emissary field"),FindFProperty<FProperty>(UAscendPlayerCharacterProfile::StaticClass(),TEXT("EmissaryProfile")));
    TestNull(TEXT("Enemy profile has no camera field"),FindFProperty<FProperty>(UAscendEnemyCharacterProfile::StaticClass(),TEXT("CameraFOV")));
    TestNull(TEXT("Enemy profile has no input field"),FindFProperty<FProperty>(UAscendEnemyCharacterProfile::StaticClass(),TEXT("InputMapping")));
    auto* Enemy=World->SpawnActor<AAscendEnemyCharacter>();
    auto* EnemyConfig=NewObject<UAscendEnemyCharacterProfile>(Enemy);
    EnemyConfig->MaxWalkSpeed=321.f;
    Enemy->EnemyProfile=EnemyConfig;
    Enemy->CharacterProfile=P; // Stale legacy reference cannot override the typed enemy entry.
    TestTrue(TEXT("Enemy applies only enemy configuration"),Enemy->ApplyCharacterProfile());
    TestEqual(TEXT("Enemy movement uses its own data"),Enemy->GetCharacterMovement()->MaxWalkSpeed,321.f);
    Enemy->EnemyProfile=nullptr;
    Enemy->CharacterProfile=P;
    TestNull(TEXT("Enemy rejects a legacy player asset"),Enemy->GetResolvedCharacterProfile());
    Hero->PlayerProfile=nullptr; Hero->CharacterProfile=EnemyConfig;
    TestNull(TEXT("Player rejects a legacy enemy asset"),Hero->GetResolvedCharacterProfile());
    Hero->PlayerProfile=P;
    P->CombatProfile=NewObject<UAscendDragonProfile>(P);
    TestNull(TEXT("Player rejects AI-only combat even if assigned through code"),Hero->GetResolvedCharacterProfile());
    Enemy->Destroy();
    Hero->Destroy();PS->Destroy();World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    return true;
}
#endif
