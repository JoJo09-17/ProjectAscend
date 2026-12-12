#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendMagicProjectile.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/Magic/AscendMagicField.h"
#include "Combat/Magic/AscendMagicPulseVisual.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "TimerManager.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "UI/AscendCombatHUDData.h"
#include "AscendGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "Combat/AscendRangedProjectile.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "Materials/Material.h"
#include "HAL/IConsoleManager.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicCastingTest, "Ascend.Combat.Magic.Casting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMagicCastingTest::RunTest(const FString&)
{
    const FString SaveSlot = TEXT("AscendMagicCasting_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    TStrongObjectPtr<UGameInstance> Session(NewObject<UGameInstance>(GEngine));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book(NewObject<UAscendSpellbookSubsystem>(Session.Get()));
    auto* Catalog = NewObject<UAscendMagicScrollCatalog>(Book.Get());
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Spell = NewObject<UAscendMagicScrollDefinition>(Catalog);
        Spell->SpellId = FName(*FString::Printf(TEXT("MagicTest%d"), I));
        Spell->DisplayName = FText::FromString(Spell->SpellId.ToString());
        Spell->Element = I < 2 ? EAscendElement::Wind : EAscendElement::Fire;
        Spell->EnergyCost = 15.f; Spell->CooldownSeconds = 3600.f; Spell->Power = 20.f;
        Catalog->Scrolls.Add(Spell); Catalog->StarterSpells.Add(Spell->SpellId); Catalog->StarterSlots.Add(Spell->SpellId);
    }
    Book->SetSaveSlotName(SaveSlot);
    if (!TestTrue(TEXT("Create isolated spellbook"), Book->InitializeBook(Catalog))) { return false; }
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MagicCastingWorld")));
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto Cleanup = [&]() { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); UGameplayStatics::DeleteGameInSlot(SaveSlot, 0); };
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto MakeBox = [&](FVector Position, FVector Extent)
    {
        auto* Actor = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Actor); Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent); Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionObjectType(ECC_WorldStatic); Box->RegisterComponent(); Actor->SetActorLocation(Position);
        return Actor;
    };
    MakeBox(FVector(0,0,-20), FVector(10000,10000,20));
    auto* Hero = World->SpawnActor<AAscendCharacterBase>(FVector(0,0,100), FRotator::ZeroRotator, Spawn);
    auto* PS = World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(PS);
    auto* PC = World->SpawnActor<AAscendPlayerController>(); PS->SetOwner(PC);
    auto* SavedProfile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!SavedProfile || !Mesh) { AddError(TEXT("Melee cancellation fixtures missing")); Cleanup(); return false; }
    Hero->MeleeCombat->Profile = DuplicateObject<UAscendMeleeProfile>(SavedProfile, Hero);
    Hero->GetMesh()->SetSkeletalMesh(Mesh);
    auto* Magic = NewObject<UAscendMagicScrollComponent>(Hero);
    Magic->Catalog = Catalog; Magic->Book = Book.Get(); Magic->bAllowConfigurationAnywhere = true;
    Hero->AddInstanceComponent(Magic); Magic->RegisterComponent();
    Hero->DispatchBeginPlay(); PC->Possess(Hero);
    auto* Move = Hero->GetCharacterMovement(); Move->SetMovementMode(MOVE_Walking);
    auto* ASC = CastChecked<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(), 100.f);
    auto Energy = [&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); };
    auto SetEnergy = [&](float Value) { ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), Value); };
    SetEnergy(100.f);
    FText Reason;
    TestEqual(TEXT("Unselected player starts with no element"), Magic->GetCurrentElement(), EAscendElement::None);
    TestNull(TEXT("Neutral startup hides every element loadout until selection restores"), Book->GetScrollForSlot(1));
    TestNull(TEXT("Neutral player hides an old active slot"), Magic->GetEquippedSpell(1));
    TestFalse(TEXT("Neutral player cannot equip an active scroll"), Magic->EquipScroll(1, Catalog->Scrolls[0]->SpellId));
    TestFalse(TEXT("Neutral player cannot cast an old active slot"), Magic->RequestCastSlot(1));
    TestEqual(TEXT("Neutral rejection never pays energy"), Energy(), 100.f);
    TestTrue(TEXT("Select wind before casting"), Hero->Elements->SetElement(EAscendElement::Wind));
    TestEqual(TEXT("Wind selection restores its original slot"), Book->GetScrollForSlot(1), Catalog->Scrolls[0].Get());
    Hero->Elements->SetAffinity(EAscendElement::Wind, 0.f);
    TestNull(TEXT("Selecting wind clears foreign saved slot"), Book->GetScrollForSlot(3));
    TestTrue(TEXT("Clearing foreign slot preserves collection"), Book->IsLearned(Catalog->Scrolls[2]->SpellId));
    TestFalse(TEXT("Wind player cannot equip fire spell"), Magic->EquipScroll(3, Catalog->Scrolls[2]->SpellId));
    TestFalse(TEXT("Element gate rejects foreign scroll"), Magic->CanEquipElement(Catalog->Scrolls[2], Reason));
    TestTrue(TEXT("Element gate accepts matching scroll"), Magic->CanEquipElement(Catalog->Scrolls[0], Reason));
    TestTrue(TEXT("Cast is ready while standing"), Magic->CanCastSlot(1, Reason));
    TestFalse(TEXT("Invalid slot rejected"), Magic->RequestCastSlot(0));
    TestEqual(TEXT("Invalid slot does not pay"), Energy(), 100.f);
    Move->SetMovementMode(MOVE_Falling);
    TestFalse(TEXT("Airborne cast rejected"), Magic->RequestCastSlot(1));
    Move->SetMovementMode(MOVE_Walking);
    ASC->AddLooseGameplayTag(AscendGameplayTags::State_InputBlocked_Ability);
    TestFalse(TEXT("Input-blocking state rejects magic"), Magic->RequestCastSlot(1));
    ASC->RemoveLooseGameplayTag(AscendGameplayTags::State_InputBlocked_Ability);
    auto Dodge = MakeShared<FRootMotionSource_ConstantForce>();
    Dodge->InstanceName = TEXT("GamepadDodge"); Dodge->Duration = 1.f; Dodge->Force = FVector(100,0,0);
    Move->ApplyRootMotionSource(Dodge);
    TestFalse(TEXT("Cannot cast during dodge displacement"), Magic->RequestCastSlot(1));
    Move->RemoveRootMotionSource(TEXT("GamepadDodge"));
    // Removed root motion sources are retired by movement; a zero-time update removes its stale entry.
    Move->CurrentRootMotion.CleanUpInvalidRootMotion(0.f, *Hero, *Move);
    TestTrue(TEXT("Heavy fixture starts"), Hero->MeleeCombat->RequestAttack(true));
    TestFalse(TEXT("Magic does not interrupt a heavy attack"), Magic->RequestCastSlot(1));
    TestTrue(TEXT("Rejected magic preserves heavy action"), Hero->MeleeCombat->IsHeavyAttacking());
    Hero->MeleeCombat->CancelAttack();
    Hero->CrowdControl->ApplyStagger(.5f, FVector::ZeroVector);
    TestFalse(TEXT("Stagger blocks casting"), Magic->RequestCastSlot(1));
    Hero->CrowdControl->ClearStagger(); Move->SetMovementMode(MOVE_Walking);
    TestEqual(TEXT("All rejected requests leave resource unchanged"), Energy(), 100.f);
    TestEqual(TEXT("Rejected requests never start cooldown"), Book->GetCooldownRemaining(Catalog->Scrolls[0]->SpellId), 0.f);
    TestTrue(TEXT("Light fixture starts"), Hero->MeleeCombat->RequestAttack(false));
    Hero->MeleeCombat->RequestAttack(false); // Early buffered next attack.
    auto* Window = NewObject<UAscendMeleeWindow>(Hero);
    Hero->MeleeCombat->BeginDamageWindow(Window);
    TestTrue(TEXT("Light fixture owns a damage window"), Hero->MeleeCombat->IsDamageWindowOpen());
    SetEnergy(0.f);
    TestFalse(TEXT("Insufficient resource rejects without cancelling light"), Magic->RequestCastSlot(1));
    TestTrue(TEXT("Rejected magic keeps current attack and window"), Hero->MeleeCombat->IsAttacking() && Hero->MeleeCombat->IsDamageWindowOpen());
    SetEnergy(100.f);
    const auto StateBefore = UAscendCombatHUDData::QuerySkill(Hero, 1);
    TestTrue(TEXT("HUD resolves scroll over weapon skill"), StateBefore.SourceAsset == Catalog->Scrolls[0] && StateBefore.bAvailable);
    PC->Input_AbilityInputTagPressed(AscendGameplayTags::InputTag_Ability_Slot1);
    TestEqual(TEXT("Controller casts the equipped scroll exactly once"), Energy(), 85.f);
    TestFalse(TEXT("Successful spell cancels light"), Hero->MeleeCombat->IsAttacking());
    TestFalse(TEXT("Successful spell clears damage window"), Hero->MeleeCombat->IsDamageWindowOpen());
    TestFalse(TEXT("Successful spell releases attack movement lock"), Hero->MeleeCombat->IsAttackMovementLocked());
    TestTrue(TEXT("Successful cast starts cooldown"), Book->GetCooldownRemaining(Catalog->Scrolls[0]->SpellId) > 3590.f);
    PC->Input_AbilityInputTagPressed(AscendGameplayTags::InputTag_Ability_Slot1);
    TestEqual(TEXT("Rapid repeated press cannot pay twice"), Energy(), 85.f);
    TestTrue(TEXT("Move cooled spell to another slot"), Magic->EquipScroll(2, Catalog->Scrolls[0]->SpellId));
    TestFalse(TEXT("Slot move cannot bypass spell cooldown"), Magic->RequestCastSlot(2));
    TestEqual(TEXT("Slot move retains resource"), Energy(), 85.f);
    TestTrue(TEXT("HUD follows moved cooldown"), UAscendCombatHUDData::QuerySkill(Hero, 2).CooldownRemaining > 3590.f);
    World->Tick(LEVELTICK_All, .02f);
    TestFalse(TEXT("Old buffered follow-up cannot restart after cancellation"), Hero->MeleeCombat->IsAttacking());
    for (TActorIterator<AAscendMagicProjectile> It(World); It; ++It) { It->Destroy(); }

    // Independent spell power: weapon base damage and active fire affinity must not multiply it.
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetDamageAttribute(), 500.f);
    TestTrue(TEXT("Change to fire after cancelling combat"), Hero->Elements->SetElement(EAscendElement::Fire));
    Hero->Elements->SetAffinity(EAscendElement::Fire, 100.f);
    TestNull(TEXT("Element change immediately clears active wind spell"), Book->GetScrollForSlot(2));
    TestFalse(TEXT("Cleared foreign slot cannot cast"), Magic->RequestCastSlot(2));
    TestTrue(TEXT("Element change preserves existing spell cooldown"), Book->GetCooldownRemaining(Catalog->Scrolls[0]->SpellId) > 3590.f);
    TestTrue(TEXT("Fire player can equip a learned fire spell"), Magic->EquipScroll(3, Catalog->Scrolls[2]->SpellId));
    auto* Enemy = World->SpawnActor<AAscendEnemyCharacter>(FVector(150,0,100), FRotator::ZeroRotator, Spawn);
    auto* EnemyASC = Enemy->GetAbilitySystemComponent();
    EnemyASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy));
    EnemyASC->InitAbilityActorInfo(Enemy, Enemy);
    EnemyASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 1000.f);
    EnemyASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 1000.f);
    Enemy->Elements->SetElement(EAscendElement::None);
    FHitResult Hit(Enemy, Enemy->GetRootComponent() ? Cast<UPrimitiveComponent>(Enemy->GetRootComponent()) : nullptr, Enemy->GetActorLocation(), FVector::BackwardVector);
    TestTrue(TEXT("Magic damage reaches enemy"), FAscendMagicDamage::Apply(Hero, Enemy, Catalog->Scrolls[0], 20.f, Hit));
    TestEqual(TEXT("Magic ignores source weapon damage and elemental multiplier"), EnemyASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 980.f);
    TestFalse(TEXT("Magic never damages its own caster"), FAscendMagicDamage::Apply(Hero, Hero, Catalog->Scrolls[0], 20.f, Hit));
    auto* ReturnSpell = DuplicateObject<UAscendMagicScrollDefinition>(Catalog->Scrolls[0], Hero);
    ReturnSpell->Range = 300.f; ReturnSpell->ProjectileSpeed = 600.f; ReturnSpell->Radius = 20.f;
    ReturnSpell->bPierceEnemies = true; ReturnSpell->bReturnsToCaster = true; ReturnSpell->ArcWidth = 0.f;
    Hero->SetActorLocation(FVector(0,0,100));
    auto Launch = [&]()
    {
        auto* Shot = World->SpawnActorDeferred<AAscendMagicProjectile>(AAscendMagicProjectile::StaticClass(),
            FTransform(FRotator::ZeroRotator, FVector(0,0,135)), Hero, Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Shot->InitializeSpell(ReturnSpell, FVector::ForwardVector);
        Shot->FinishSpawning(FTransform(FRotator::ZeroRotator, FVector(0,0,135)));
        if (!Shot->HasActorBegunPlay()) { Shot->DispatchBeginPlay(); }
        return Shot;
    };
    auto* Returning = Launch();
    Returning->Tick(.5f);
    TestEqual(TEXT("Wind blade hits only once along outbound sweep"), EnemyASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 960.f);
    Returning->Tick(.5f);
    TestEqual(TEXT("Wind blade can hit exactly once on its return"), EnemyASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 940.f);
    MakeBox(FVector(80,0,135), FVector(5,100,100));
    auto* Blocked = Launch(); Blocked->Tick(.5f);
    TestEqual(TEXT("Solid wall blocks projectile before enemy"), EnemyASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 940.f);
    Hero->Die();
    TestFalse(TEXT("Dead player cannot cast another equipped spell"), Magic->RequestCastSlot(3));
    TestTrue(TEXT("Death keeps spell cooldown in the permanent session"), Book->GetCooldownRemaining(Catalog->Scrolls[0]->SpellId) > 3590.f);
    Cleanup();
    return true;
}

/** Real actors/ASC and one GUID save per case; no changes to the player's spellbook. */
struct FAscendMagicCastingFixture
{
    FString SaveSlot = TEXT("AscendMagicPatterns_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book{NewObject<UAscendSpellbookSubsystem>(Session.Get())};
    UAscendMagicScrollCatalog* Catalog = NewObject<UAscendMagicScrollCatalog>(Book.Get());
    UAscendMagicScrollDefinition* Spell = NewObject<UAscendMagicScrollDefinition>(Catalog);
    UWorld* World = nullptr;
    AAscendCharacterBase* Hero = nullptr;
    UAscendMagicScrollComponent* Magic = nullptr;
    UAscendAbilitySystemComponent* ASC = nullptr;
    AActor* Floor = nullptr;

    FAscendMagicCastingFixture()
    {
        Spell->SpellId = TEXT("PatternSpell"); Spell->DisplayName = FText::FromString(TEXT("Pattern spell"));
        Spell->Element = EAscendElement::Wind; Spell->EnergyCost = 15.f; Spell->CooldownSeconds = 10.f;
        Spell->Power = 20.f; Spell->Range = 1000.f; Spell->Radius = 12.f; Spell->ProjectileSpeed = 1000.f;
        Catalog->Scrolls.Add(Spell); Catalog->StarterSpells.Add(Spell->SpellId); Catalog->StarterSlots.Add(Spell->SpellId);
    }
    ~FAscendMagicCastingFixture()
    {
        if (World) { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
        UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
    }
    AActor* MakeBox(FVector Position, FVector Extent)
    {
        auto* Actor = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Actor); Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent); Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionObjectType(ECC_WorldStatic); Box->RegisterComponent(); Actor->SetActorLocation(Position);
        return Actor;
    }
    bool Initialize()
    {
        Book->SetSaveSlotName(SaveSlot);
        if (!Book->InitializeBook(Catalog)) { return false; }
        World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MagicPatternWorld")));
        auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
        Floor = MakeBox(FVector(0,0,-20), FVector(5000,5000,20));
        FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Hero = World->SpawnActor<AAscendCharacterBase>(FVector(0,0,100), FRotator::ZeroRotator, Spawn);
        auto* PS = World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(PS);
        auto* PC = World->SpawnActor<AAscendPlayerController>(); PS->SetOwner(PC);
        auto* Profile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
        auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
        if (!Profile || !Mesh) { return false; }
        Hero->MeleeCombat->Profile = DuplicateObject<UAscendMeleeProfile>(Profile, Hero);
        Hero->GetMesh()->SetSkeletalMesh(Mesh);
        Magic = NewObject<UAscendMagicScrollComponent>(Hero);
        Magic->Catalog = Catalog; Magic->Book = Book.Get(); Magic->bAllowConfigurationAnywhere = true;
        Hero->AddInstanceComponent(Magic); Magic->RegisterComponent();
        Hero->DispatchBeginPlay(); PC->Possess(Hero); Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        ASC = CastChecked<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
        if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
        { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(), 100.f);
        SetMana(100.f);
        if (!Hero->Elements->SetElement(EAscendElement::Wind)) { return false; }
        Hero->Elements->SetAffinity(EAscendElement::Wind, 0.f);
        return true;
    }
    float Mana() const { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); }
    void SetMana(float Value) { ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), Value); }
    TArray<AAscendMagicProjectile*> Projectiles() const
    {
        TArray<AAscendMagicProjectile*> Result;
        for (TActorIterator<AAscendMagicProjectile> It(World); It; ++It)
            if (IsValid(*It) && !It->IsActorBeingDestroyed()) { Result.Add(*It); }
        return Result;
    }
    AAscendEnemyCharacter* Enemy(FVector Position)
    {
        FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Target = World->SpawnActor<AAscendEnemyCharacter>(Position, FRotator::ZeroRotator, Spawn);
        auto* TargetASC = Target->GetAbilitySystemComponent();
        if (!TargetASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
        { TargetASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Target)); }
        TargetASC->InitAbilityActorInfo(Target, Target);
        TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 1000.f);
        TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 1000.f);
        return Target;
    }
    static float Health(AAscendCharacterBase* Target)
    { return Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()); }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicFanCastingTest, "Ascend.Combat.Magic.FanCasting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicFanCastingTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    F.Spell->ProjectileCount = 3; F.Spell->ProjectileSpreadDegrees = 30.f;
    if (!TestTrue(TEXT("Isolated fan fixture initializes"), F.Initialize())) { return false; }
    F.SetMana(14.f);
    TestFalse(TEXT("Insufficient energy rejects the entire fan"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Insufficient energy creates no projectile"), F.Projectiles().Num(), 0);
    TestEqual(TEXT("Rejected fan preserves energy"), F.Mana(), 14.f);
    F.SetMana(100.f);
    TestTrue(TEXT("Light attack starts before partial spawn failure"), F.Hero->MeleeCombat->RequestAttack(false));
    auto* Window = NewObject<UAscendMeleeWindow>(F.Hero); F.Hero->MeleeCombat->BeginDamageWindow(Window);
    int32 Prepared = 0;
    // Request the engine's pre-FinishSpawning notification for this one failure-injection attempt.
    // Restore its value and priority immediately afterwards; no runtime testing hook is needed.
    auto* DeferredSpawnNotification = IConsoleManager::Get().FindConsoleVariable(TEXT("s.DelayOnActorSpawnedUntilFinishedSpawning"));
    const int32 PreviousSpawnNotification = DeferredSpawnNotification ? DeferredSpawnNotification->GetInt() : 0;
    if (DeferredSpawnNotification) { DeferredSpawnNotification->SetWithCurrentPriority(0); }
    const FDelegateHandle SpawnHandler = F.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([&](AActor* Actor)
    {
        if (Actor->IsA<AAscendMagicProjectile>() && ++Prepared == 3) { Actor->Destroy(); }
    }));
    TestFalse(TEXT("An unavailable third projectile rejects the whole fan"), F.Magic->RequestCastSlot(1));
    F.World->RemoveOnActorSpawnedHandler(SpawnHandler);
    if (DeferredSpawnNotification) { DeferredSpawnNotification->SetWithCurrentPriority(PreviousSpawnNotification); }
    TestEqual(TEXT("Failure was injected during preparation of the third projectile"), Prepared, 3);
    TestEqual(TEXT("All successfully prepared projectiles are rolled back"), F.Projectiles().Num(), 0);
    TestEqual(TEXT("Spawn failure never charges"), F.Mana(), 100.f);
    TestEqual(TEXT("Spawn failure never starts cooldown"), F.Book->GetCooldownRemaining(F.Spell->SpellId), 0.f);
    TestTrue(TEXT("Spawn failure preserves light attack and damage window"), F.Hero->MeleeCombat->IsAttacking() && F.Hero->MeleeCombat->IsDamageWindowOpen());
    TArray<AAscendEnemyCharacter*> Targets;
    for (const float Yaw : {-15.f, 0.f, 15.f})
    { Targets.Add(F.Enemy(FVector::ForwardVector.RotateAngleAxis(Yaw, FVector::UpVector) * 500.f + FVector(0,0,100))); }
    TestTrue(TEXT("Prepared fan casts"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Three projectiles pay the cost exactly once"), F.Mana(), 85.f);
    TestEqual(TEXT("Fan starts one spell cooldown"), F.Book->GetCooldownRemaining(F.Spell->SpellId), 10.f);
    TestFalse(TEXT("Successful fan clears old damage window"), F.Hero->MeleeCombat->IsDamageWindowOpen());
    const auto Shots = F.Projectiles();
    TestEqual(TEXT("Fan emits all three projectiles"), Shots.Num(), 3);
    TArray<float> Yaws;
    for (auto* Shot : Shots)
    {
        Yaws.Add(Shot->GetActorRotation().Yaw);
        if (!Shot->HasActorBegunPlay()) { Shot->DispatchBeginPlay(); }
        Shot->Tick(.6f);
    }
    Yaws.Sort();
    if (Yaws.Num() == 3)
    {
        TestTrue(TEXT("Fan spans authored angle symmetrically"), FMath::IsNearlyEqual(Yaws[0], -15.f, .001f) &&
            FMath::IsNearlyZero(Yaws[1], .001f) && FMath::IsNearlyEqual(Yaws[2], 15.f, .001f));
    }
    for (auto* Target : Targets) { TestEqual(TEXT("Each fan projectile deals its full authored power"), FAscendMagicCastingFixture::Health(Target), 980.f); }
    TestFalse(TEXT("Rapid repetition cannot pay a second time"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Rapid repetition preserves remaining energy"), F.Mana(), 85.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicForwardPulseTest, "Ascend.Combat.Magic.ForwardPulse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicForwardPulseTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    F.Spell->Execution = EAscendScrollExecution::Pulse; F.Spell->PulseForwardOffset = 500.f; F.Spell->Radius = 120.f;
    F.Spell->SpellMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
    if (!TestTrue(TEXT("Isolated forward-pulse fixture initializes"), F.Initialize())) { return false; }
    TestTrue(TEXT("Light attack starts before placement rejection"), F.Hero->MeleeCombat->RequestAttack(false));
    auto* Window = NewObject<UAscendMeleeWindow>(F.Hero); F.Hero->MeleeCombat->BeginDamageWindow(Window);
    FText Reason;
    F.Floor->SetActorEnableCollision(false);
    TestFalse(TEXT("HUD readiness rejects missing ground"), F.Magic->CanCastSlot(1, Reason));
    TestFalse(TEXT("Missing ground rejects cast"), F.Magic->RequestCastSlot(1));
    F.Floor->SetActorEnableCollision(true);
    auto* HighPlatform = F.MakeBox(FVector(500,0,50), FVector(80,80,50));
    TestFalse(TEXT("Visible but unwalkably high platform is not a valid landing point"), F.Magic->CanCastSlot(1, Reason));
    TestFalse(TEXT("High-platform rejection does not commit a cast"), F.Magic->RequestCastSlot(1));
    HighPlatform->Destroy();
    auto* PlacementWall = F.MakeBox(FVector(250,0,120), FVector(8,160,180));
    TestFalse(TEXT("HUD readiness rejects blocked ground"), F.Magic->CanCastSlot(1, Reason));
    TestFalse(TEXT("Wall prevents casting through it"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Invalid placement spends no energy"), F.Mana(), 100.f);
    TestEqual(TEXT("Invalid placement starts no cooldown"), F.Book->GetCooldownRemaining(F.Spell->SpellId), 0.f);
    TestTrue(TEXT("Invalid placement preserves attack and damage window"), F.Hero->MeleeCombat->IsAttacking() && F.Hero->MeleeCombat->IsDamageWindowOpen());
    PlacementWall->Destroy();
    auto* AtVisibleEdge = F.Enemy(FVector(620,0,100));
    auto* BehindCover = F.Enemy(FVector(500,100,100));
    auto* NearCaster = F.Enemy(FVector(60,0,100));
    F.MakeBox(FVector(500,50,80), FVector(35,6,80));
    TestTrue(TEXT("Reachable forward ground is ready"), F.Magic->CanCastSlot(1, Reason));
    TestTrue(TEXT("Forward pulse casts"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Forward pulse charges once"), F.Mana(), 85.f);
    TestEqual(TEXT("Standard enemy at the visible radius takes damage"), FAscendMagicCastingFixture::Health(AtVisibleEdge), 980.f);
    TestEqual(TEXT("Cover is tested from the new center"), FAscendMagicCastingFixture::Health(BehindCover), 1000.f);
    TestEqual(TEXT("Forward blast does not damage an enemy near the caster"), FAscendMagicCastingFixture::Health(NearCaster), 1000.f);
    TestFalse(TEXT("Valid pulse clears cancelled attack window"), F.Hero->MeleeCombat->IsDamageWindowOpen());
    int32 VisualCount = 0;
    for (TActorIterator<AAscendMagicPulseVisual> It(F.World); It; ++It)
    {
        ++VisualCount;
        TestTrue(TEXT("Pulse visual uses the resolved ground center"), It->GetActorLocation().Equals(FVector(500,0,5), .1f));
    }
    TestEqual(TEXT("Only the successful pulse creates a visual"), VisualCount, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicHealingCostTest, "Ascend.Combat.Magic.HealingCost",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicHealingCostTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    F.Spell->Execution = EAscendScrollExecution::Heal; F.Spell->Power = 18.f; F.Spell->EnergyCost = 10.f;
    if (!TestTrue(TEXT("Isolated healing fixture initializes"), F.Initialize())) { return false; }
    TestFalse(TEXT("Full-health healing is rejected"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Full-health rejection spends no energy"), F.Mana(), 100.f);
    TestEqual(TEXT("Full-health rejection starts no cooldown"), F.Book->GetCooldownRemaining(F.Spell->SpellId), 0.f);
    F.ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 90.f);
    TestTrue(TEXT("Healing an injured caster succeeds"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Healing pays the authored energy cost"), F.Mana(), 90.f);
    TestEqual(TEXT("Healing is clamped to maximum health"), FAscendMagicCastingFixture::Health(F.Hero), 100.f);
    TestEqual(TEXT("Healing cannot accidentally emit projectiles"), F.Projectiles().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicPatternValidationTest, "Ascend.Combat.Magic.PatternValidation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicPatternValidationTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    const float NaN = std::numeric_limits<float>::quiet_NaN();
    TestTrue(TEXT("Original spell defaults remain valid"), F.Spell->IsValidDefinition());
    for (const float Cost : {0.f, -1.f, NaN})
    { F.Spell->EnergyCost = Cost; TestFalse(TEXT("Active spells require finite positive energy cost"), F.Spell->IsValidDefinition()); }
    F.Spell->EnergyCost = 15.f;
    for (const int32 Count : {0, 8})
    { F.Spell->ProjectileCount = Count; TestFalse(TEXT("Projectile count is bounded"), F.Spell->IsValidDefinition()); }
    F.Spell->ProjectileCount = 7;
    for (const float Spread : {-1.f, 91.f, NaN})
    { F.Spell->ProjectileSpreadDegrees = Spread; TestFalse(TEXT("Fan angle must be finite and bounded"), F.Spell->IsValidDefinition()); }
    F.Spell->ProjectileSpreadDegrees = 90.f;
    for (const float Offset : {-1.f, 1001.f, NaN})
    { F.Spell->PulseForwardOffset = Offset; TestFalse(TEXT("Forward offset must be finite and within range"), F.Spell->IsValidDefinition()); }
    F.Spell->PulseForwardOffset = F.Spell->Range;
    TestTrue(TEXT("Documented maximum pattern values remain valid"), F.Spell->IsValidDefinition());
    F.Spell->ProjectileCount = 1; F.Spell->ProjectileSpreadDegrees = 0.f; F.Spell->PulseForwardOffset = 0.f;
    if (!TestTrue(TEXT("Isolated cost-validation fixture initializes"), F.Initialize())) { return false; }
    F.Spell->EnergyCost = 0.f;
    TestFalse(TEXT("Runtime rejects an accidentally zero-cost active asset"), F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Invalid zero-cost asset creates no projectile"), F.Projectiles().Num(), 0);
    TestEqual(TEXT("Invalid zero-cost asset starts no cooldown"), F.Book->GetCooldownRemaining(F.Spell->SpellId), 0.f);
    F.Spell->EnergyCost = 15.f;
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicFieldTest, "Ascend.Combat.Magic.Mechanics.DelayedFieldAndExit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicFieldTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    F.Spell->Execution = EAscendScrollExecution::Pulse; F.Spell->Radius = 350.f;
    F.Spell->InitialDelay = .5f; F.Spell->PulseCount = 3; F.Spell->PulseInterval = 1.f;
    if (!TestTrue(TEXT("Field fixture ready"), F.Initialize())) { return false; }
    auto* Enemy = F.Enemy(FVector(200,0,100));
    TestTrue(TEXT("Delayed field casts"), F.Magic->RequestCastSlot(1));
    AAscendMagicField* Field = nullptr;
    for (TActorIterator<AAscendMagicField> It(F.World); It; ++It) { Field = *It; }
    if (!TestNotNull(TEXT("Ground field exists"), Field)) { return false; }
    if (!Field->HasActorBegunPlay()) { Field->DispatchBeginPlay(); }
    TestEqual(TEXT("Warning does no early damage"), F.Health(Enemy), 1000.f);
    Field->Tick(.49f); TestEqual(TEXT("Delay is honored"), F.Health(Enemy), 1000.f);
    Field->Tick(.02f); TestEqual(TEXT("First scheduled impact"), F.Health(Enemy), 980.f);
    Enemy->SetActorLocation(FVector(1200,0,100));
    Field->Tick(1.f); TestEqual(TEXT("Leaving the zone avoids the next tick"), F.Health(Enemy), 980.f);
    Enemy->SetActorLocation(FVector(200,0,100));
    Field->Tick(1.f); TestEqual(TEXT("Reentering is evaluated at impact time"), F.Health(Enemy), 960.f);
    TestTrue(TEXT("Final pulse retires actor"), Field->IsActorBeingDestroyed());
    TestEqual(TEXT("Whole field pays once"), F.Mana(), 85.f);
    TestFalse(TEXT("Repeat cast is cooldown gated"), F.Magic->RequestCastSlot(1));
    TestFalse(TEXT("Persistent spell never holds attack movement lock"), F.Hero->MeleeCombat->IsAttackMovementLocked());
    // A second, independent field must stop when its caster dies.
    auto* Orphan = F.World->SpawnActorDeferred<AAscendMagicField>(AAscendMagicField::StaticClass(),
        FTransform(F.Hero->GetActorLocation()), F.Hero, F.Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    Orphan->Initialize(F.Spell, F.Hero->GetActorLocation(), FVector::ZeroVector, F.Hero->GetActorLocation());
    Orphan->FinishSpawning(Orphan->GetActorTransform());
    F.Hero->Die(); Orphan->Tick(2.f);
    TestTrue(TEXT("Caster death removes outstanding field"), Orphan->IsActorBeingDestroyed());
    TestEqual(TEXT("Death cannot leave a damaging callback"), F.Health(Enemy), 960.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberCastAnimationTest, "Ascend.Combat.Magic.Mechanics.EmberCastAnimation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendEmberCastAnimationTest::RunTest(const FString&)
{
    auto* Asset = LoadObject<UAscendMagicScrollDefinition>(nullptr, TEXT("/Game/Combat/Magic/DA_ArcherPassive_EmberVortex"));
    if (!Asset || !TestNotNull(TEXT("Authored cast montage"), Asset->FieldCastMontage.Get())) return false;
    for (bool bInterrupt : {false, true})
    {
        FAscendMagicCastingFixture F;
        F.Spell->Execution = EAscendScrollExecution::Pulse;
        F.Spell->PulseCount = 2;
        F.Spell->FieldCastMontage = Asset->FieldCastMontage;
        if (!F.Initialize()) return false;
        auto* Mesh = F.Hero->GetMesh();
        auto* Role = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Configuration/DA_Archer_AzureDemonGirl"));
        if (!Role) return false;
        Mesh->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ArtAsset/Character/AzureDemonGirl/Gameplay/Mesh/SK_AzureDemonGirl_Archer")));
        Mesh->SetAnimInstanceClass(Role->LocomotionAnimClass);
        auto* Anim = Mesh->GetAnimInstance();
        if (!TestNotNull(TEXT("Archer anim instance"), Anim) || !TestTrue(TEXT("Active slot starts cast"), F.Magic->RequestCastSlot(1))) return false;
        TestTrue(TEXT("Skill montage playing"), Anim->Montage_IsPlaying(Asset->FieldCastMontage));
        TestTrue(TEXT("Cast locks movement"), F.Hero->IsPlayingBowSkill());
        TestTrue(TEXT("Windup requests the bow camera"), F.Hero->IsChargingBowSkill());
        const FVector Travel = Asset->FieldCastMontage->ExtractRootMotionFromTrackRange(0.f, Asset->FieldCastMontage->GetPlayLength()).GetTranslation();
        TestTrue(TEXT("Montage carries backward displacement after recovery"), Travel.Y < -200.f);
        TActorIterator<AAscendMagicField> It(F.World);
        if (!It) return false;
        AAscendMagicField* Field = *It;
        TestFalse(TEXT("Field waits for release"), Field->IsActorInitialized());
        if (bInterrupt) Anim->Montage_Stop(0.f, Asset->FieldCastMontage);
        const int32 ReleaseFrames = FMath::CeilToInt(Asset->FieldCastMontage->Notifies[0].GetTime() * 30.f) + 4;
        for (int32 Frame = 0; Frame < ReleaseFrames; ++Frame)
        {
            Mesh->TickAnimation(1.f/30.f, false);
            Mesh->ConditionallyDispatchQueuedAnimEvents();
        }
        TestEqual(TEXT("Interrupt cancels the prepared field"), Field->IsActorBeingDestroyed(), bInterrupt);
        TestFalse(TEXT("Windup camera and rumble are cleared"), F.Hero->IsChargingBowSkill());
        if (!bInterrupt)
        {
            TestFalse(TEXT("Release does not activate the field early"), Field->IsActorInitialized());
            TActorIterator<AAscendRangedProjectile> Arrows(F.World);
            if (!TestTrue(TEXT("Release spawns one arrow"), static_cast<bool>(Arrows))) return false;
            AAscendRangedProjectile* Arrow = *Arrows;
            ++Arrows;
            TestFalse(TEXT("Only one delivery arrow"), static_cast<bool>(Arrows));
            Arrow->Tick(.001f);
            TestFalse(TEXT("Field waits while arrow travels"), Field->IsActorInitialized());
            Arrow->Tick(2.f);
            TestTrue(TEXT("Arrival activates the field"), Field->IsActorInitialized());
            TestTrue(TEXT("Delivery arrow retires"), Arrow->IsActorBeingDestroyed());
            TestTrue(TEXT("Release camera kick"), F.Hero->GetBowSkillReleaseKick() > 0.f);
            TestTrue(TEXT("Recovery still locks movement"), F.Hero->IsPlayingBowSkill());
        }
        for (int32 Frame = 0; Frame < 60; ++Frame)
        {
            Mesh->TickAnimation(1.f/30.f, false);
            Mesh->ConditionallyDispatchQueuedAnimEvents();
        }
        TestFalse(TEXT("Movement unlocks at montage end"), F.Hero->IsPlayingBowSkill());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberVortexRanksTest, "Ascend.Combat.Magic.Mechanics.EmberVortexRanks",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendEmberVortexRanksTest::RunTest(const FString&)
{
    auto* Asset = LoadObject<UAscendMagicScrollDefinition>(nullptr, TEXT("/Game/Combat/Magic/DA_ArcherPassive_EmberVortex.DA_ArcherPassive_EmberVortex"));
    if (!TestNotNull(TEXT("Ember vortex scroll"), Asset)) return false;
    TestFalse(TEXT("Vortex uses active slots"), Asset->IsPassive());
    TestEqual(TEXT("Three available ranks"), Asset->MaxRank, 3);
    for (int32 Rank = 1; Rank <= 3; ++Rank)
    {
        FAscendMagicCastingFixture F;
        if (!TestTrue(TEXT("Field fixture"), F.Initialize())) return false;
        auto* Spell = DuplicateObject<UAscendMagicScrollDefinition>(Asset, F.Hero);
        Spell->CastNiagara = nullptr;
        Spell->FieldNiagara = nullptr;
        Spell->FinalExplosionFX = nullptr;
        const FVector Center(150,0,100);
        auto* Victim = F.Enemy(Center + FVector(80,0,0));
        const FTransform Pose(Center);
        auto* Field = F.World->SpawnActorDeferred<AAscendMagicField>(AAscendMagicField::StaticClass(), Pose,
            F.Hero, F.Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Field->Initialize(Spell, Center, Center, Center, Rank);
        Field->FinishSpawning(Pose);
        if (!Field->HasActorBegunPlay()) Field->DispatchBeginPlay();
        Field->Tick(Spell->InitialDelay + .001f);
        TestEqual(TEXT("First pulse only"), F.Health(Victim), 1000.f - Spell->Power);
        TestEqual(TEXT("Control starts at rank two"), Victim->FindComponentByClass<UAscendCrowdControlComponent>()->IsStaggered(), Rank >= 2);
        Field->Tick(Spell->PulseInterval * Spell->PulseCount);
        TestEqual(TEXT("Final damage includes one blast at rank three"), F.Health(Victim),
            1000.f - Spell->Power * Spell->PulseCount - (Rank == 3 ? Spell->FinalExplosionPower : 0.f));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicWaterTest, "Ascend.Combat.Magic.Mechanics.DrainAndHealingZone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicWaterTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    if (!TestTrue(TEXT("Water fixture ready"), F.Initialize())) { return false; }
    F.ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 40.f);
    auto* Enemy = F.Enemy(FVector(200,0,100));
    Enemy->GetAbilitySystemComponent()->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 8.f);
    F.Spell->DrainFraction = .5f; F.Spell->Power = 100.f;
    AAscendMagicField::Hit(F.Hero, Enemy, F.Spell, FHitResult(), F.Hero->GetActorLocation());
    TestEqual(TEXT("Drain uses actual health lost, not 100 points of overkill"), F.Health(F.Hero), 44.f);
    AAscendMagicField::Hit(F.Hero, Enemy, F.Spell, FHitResult(), F.Hero->GetActorLocation());
    TestEqual(TEXT("Dead targets cannot be farmed for healing"), F.Health(F.Hero), 44.f);
    F.Spell->Execution = EAscendScrollExecution::Pulse; F.Spell->DrainFraction = 0.f;
    F.Spell->bAreaDealsDamage = false; F.Spell->AreaHealing = 6.f; F.Spell->Radius = 350.f;
    F.Spell->PulseCount = 3; F.Spell->PulseInterval = 1.f;
    auto* Bystander = F.Enemy(FVector(200,100,100));
    TestTrue(TEXT("Healing zone casts"), F.Magic->RequestCastSlot(1));
    AAscendMagicField* Field = nullptr;
    for (TActorIterator<AAscendMagicField> It(F.World); It; ++It) { Field = *It; }
    if (!TestNotNull(TEXT("Healing field exists"), Field)) { return false; }
    if (!Field->HasActorBegunPlay()) { Field->DispatchBeginPlay(); }
    TestEqual(TEXT("Healing zone starts immediately"), F.Health(F.Hero), 50.f);
    F.Hero->SetActorLocation(FVector(1000,0,100)); Field->Tick(1.f);
    TestEqual(TEXT("Leaving the spring stops healing"), F.Health(F.Hero), 50.f);
    F.Hero->SetActorLocation(FVector(0,0,100)); Field->Tick(1.f);
    TestEqual(TEXT("Returning to spring heals again"), F.Health(F.Hero), 56.f);
    TestEqual(TEXT("Healing-only field never damages nearby enemies"), F.Health(Bystander), 1000.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicChainControlTest, "Ascend.Combat.Magic.Mechanics.ChainCoverAndControl",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendMagicChainControlTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    if (!TestTrue(TEXT("Chain fixture ready"), F.Initialize())) { return false; }
    auto* A = F.Enemy(FVector(200,0,100));
    auto* B = F.Enemy(FVector(400,0,100));
    auto* C = F.Enemy(FVector(600,0,100));
    F.Spell->ChainTargets = 4; F.Spell->ChainRadius = 250.f; F.Spell->ChainFalloff = .5f;
    AAscendMagicField::Hit(F.Hero, A, F.Spell, FHitResult(), FVector::ZeroVector);
    TestEqual(TEXT("First target takes full power"), F.Health(A), 980.f);
    TestEqual(TEXT("Nearest second target takes falloff"), F.Health(B), 990.f);
    TestEqual(TEXT("Third target takes cumulative falloff"), F.Health(C), 995.f);
    TestEqual(TEXT("Chain never circles back to first target"), F.Health(A), 980.f);
    F.MakeBox(FVector(300,0,100), FVector(5,100,100));
    AAscendMagicField::Hit(F.Hero, A, F.Spell, FHitResult(), FVector::ZeroVector);
    TestEqual(TEXT("Wall blocks the jump"), F.Health(B), 990.f);
    F.Spell->ChainTargets = 0; F.Spell->StaggerSeconds = .3f; F.Spell->RadialVelocity = -300.f;
    AAscendMagicField::Hit(F.Hero, A, F.Spell, FHitResult(), FVector::ZeroVector);
    TestTrue(TEXT("Control applies bounded stagger"), A->CrowdControl->IsStaggered());
    TestTrue(TEXT("Wind suction launches toward center"), A->GetCharacterMovement()->PendingLaunchVelocity.X < 0.f);
    F.World->Tick(LEVELTICK_All, .4f);
    A->CrowdControl->TickComponent(.4f, LEVELTICK_All, nullptr);
    TestFalse(TEXT("Stagger expires and restores control"), A->CrowdControl->IsStaggered());
    TestFalse(TEXT("No stale attack movement lock remains"), A->MeleeCombat->IsAttackMovementLocked());
    F.Spell->RadialVelocity = 300.f;
    AAscendMagicField::Hit(F.Hero, A, F.Spell, FHitResult(), FVector::ZeroVector);
    TestTrue(TEXT("Repulsion launches away from center"), A->GetCharacterMovement()->PendingLaunchVelocity.X > 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendProfessionWeaponTest,"Ascend.Combat.Magic.Profession.WeaponContactAndFeedback",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendProfessionWeaponTest::RunTest(const FString&)
{
    FAscendMagicCastingFixture F;
    F.Spell->Profession=EAscendScrollProfession::Fighter; F.Spell->Execution=EAscendScrollExecution::WeaponAttack;
    F.Spell->HitStopSeconds=.05f; F.Spell->HitFeedbackScale=2.f; F.Spell->ComboPowerPercent=20.f;
    if (!TestTrue(TEXT("Initialize isolated weapon fixture"),F.Initialize())) return false;
    FText Reason;
    TestFalse(TEXT("Saber cannot equip Fighter spell"),F.Magic->CanEquipElement(F.Spell,Reason));
    auto* Profile=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Configuration/DA_Fighter_MuscularHornedGirl"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter"));
    if (!Profile || !Mesh) return false;
    auto* Combat=F.Hero->MeleeCombat.Get(); Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Profile,F.Hero);
    F.Hero->GetMesh()->SetSkeletalMesh(Mesh); F.Hero->GetMesh()->SetAnimInstanceClass(Profile->LocomotionAnimClass);
    F.Magic->RefreshPassiveBonuses();
    TestTrue(TEXT("Fighter restores its own starter skill"),F.Magic->CanCastSlot(1,Reason));
    TestTrue(TEXT("Start a normal punch before the weapon skill"),Combat->RequestAttack(false));
    TestTrue(TEXT("Weapon scroll replaces the normal attack"),F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Charge exactly once at successful animation start"),F.Mana(),85.f);
    TestFalse(TEXT("Repeated cast while executing is rejected"),F.Magic->RequestCastSlot(1));
    TestEqual(TEXT("Rejected repeat costs nothing"),F.Mana(),85.f);
    TestTrue(TEXT("Weapon skill holds the attack movement lock"),Combat->IsAttackMovementLocked());
    TestFalse(TEXT("No contact damage on startup"),Combat->IsDamageWindowOpen());
    TestEqual(TEXT("Whiff never pauses the actor"),F.Hero->CustomTimeDilation,1.f);
    Combat->CancelAttack();
    TestTrue(TEXT("Cancel keeps paid cooldown"),F.Book->GetCooldownRemaining(F.Spell->SpellId)>0);
    TestFalse(TEXT("Cancel releases contact and movement"),Combat->IsAttackMovementLocked() || Combat->IsDamageWindowOpen());
    // Exercise confirmed-hit feedback and restoration independently of pose sampling.
    auto* Target=F.Enemy(FVector(100,0,100));
    AAscendMagicField::Hit(F.Hero,Target,F.Spell,FHitResult(),F.Hero->GetActorLocation());
    TestEqual(TEXT("Actual contact changes health"),F.Health(Target),980.f);
    TestTrue(TEXT("Confirmed Fighter contact pauses attacker and target"),F.Hero->CustomTimeDilation<.1f && Target->CustomTimeDilation<.1f);
    F.Hero->TryInterruptNormalAttack();
    TestEqual(TEXT("Dodge removes impact pause immediately"),F.Hero->CustomTimeDilation,1.f);
    // Pending timers activate at the end of their first tick; advance a separate engine frame.
    F.World->GetTimerManager().Tick(.001f);
    { TGuardValue<uint64> Frame(GFrameCounter,GFrameCounter+1); F.World->GetTimerManager().Tick(.1f); }
    TestEqual(TEXT("World-time expiry restores target"),Target->CustomTimeDilation,1.f);
    F.Spell->HitStopSeconds=0; F.Spell->LongRangeThreshold=700; F.Spell->LongRangePowerPercent=30;
    Target->SetActorLocation(FVector(900,0,100));
    AAscendMagicField::Hit(F.Hero,Target,F.Spell,FHitResult(),F.Hero->GetActorLocation());
    TestEqual(TEXT("Long-range contact gains the authored 30 percent"),F.Health(Target),954.f);
    return true;
}
#endif
