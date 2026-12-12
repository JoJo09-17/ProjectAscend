#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"
#include "Combat/AscendDummyEnemy.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"

namespace AscendCharacterRewardIntegrationTests
{
/** This GI is never initialized or attached to the world: default player saves cannot be loaded. */
struct FScope
{
    FString SaveSlot = TEXT("AscendCharacterRewardRoute_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book{NewObject<UAscendSpellbookSubsystem>(Session.Get())};
    UWorld* World = nullptr;
    ~FScope()
    {
        if (World) { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
        UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterRewardIntegrationTest,
    "Ascend.Combat.Progression.RealGASPlayerKillRewards",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCharacterRewardIntegrationTest::RunTest(const FString&)
{
    using namespace AscendCharacterRewardIntegrationTests;
    FScope S;
    auto* Catalog = NewObject<UAscendMagicScrollCatalog>(S.Book.Get());
    Catalog->bUnlockByLevelDrops = true;
    auto* Profile = NewObject<UAscendCharacterProgressionDefinition>(Catalog);
    Profile->NormalDropChance = Profile->EliteDropChance = Profile->BossDropChance = 0.f;
    Catalog->ProgressionProfile = Profile;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto* Scroll = NewObject<UAscendMagicScrollDefinition>(Catalog);
        Scroll->SpellId = FName(*FString::Printf(TEXT("RewardRoute.Spell%d"), Index));
        Scroll->DisplayName = FText::FromName(Scroll->SpellId);
        Scroll->Element = EAscendElement::Wind;
        Scroll->RequiredLevel = Index == 2 ? 8 : 1;
        Catalog->Scrolls.Add(Scroll);
        if (Index == 0) { Catalog->StarterSpells.Add(Scroll->SpellId); }
    }
    if (!TestTrue(TEXT("GUID-only reward book initializes"), S.Book->SetSaveSlotName(S.SaveSlot) && S.Book->InitializeBook(Catalog)) ||
        !TestTrue(TEXT("Synthetic journey identity is synchronized explicitly"), S.Book->SynchronizeJourney(FGuid::NewGuid(), 0))) { return false; }
    S.World = UWorld::CreateWorld(EWorldType::Game, false,
        MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("CharacterRewardIntegrationWorld")));
    if (!TestNotNull(TEXT("Isolated real-actor world exists"), S.World)) { return false; }
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(S.World); S.World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero = S.World->SpawnActor<AAscendCharacterBase>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* PS = S.World->SpawnActor<AAscendPlayerState>();
    auto* PC = S.World->SpawnActor<AAscendPlayerController>();
    if (!TestNotNull(TEXT("Player pawn exists"), Hero) || !TestNotNull(TEXT("Player ASC owner exists"), PS) ||
        !TestNotNull(TEXT("Player controller exists"), PC)) { return false; }
    // This isolated world has no viewport login to mark its manually spawned PC local.
    // Use the same engine setup as the player 3C fixture, keeping production ownership gates intact.
    PC->SetAsLocalPlayerController();
    Hero->SetPlayerState(PS); PS->SetOwner(PC);
    auto* Magic = NewObject<UAscendMagicScrollComponent>(Hero);
    Magic->Catalog = Catalog; Magic->Book = S.Book.Get();
    Hero->AddInstanceComponent(Magic); Magic->RegisterComponent();
    Hero->DispatchBeginPlay(); PC->Possess(Hero);
    Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto* PlayerASC = Hero->GetAbilitySystemComponent();
    if (!TestNotNull(TEXT("Possession resolves the player's ASC"), PlayerASC)) { return false; }
    if (!PlayerASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
        { PlayerASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
    PlayerASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 100.f);
    PlayerASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
    if (!TestTrue(TEXT("The locally controlled player selects wind"), Hero->Elements->SetElement(EAscendElement::Wind))) { return false; }
    if (!TestTrue(TEXT("Fixture exercises the standalone local-player route"),
        PC->IsLocalController() && S.World->GetNetMode() == NM_Standalone)) { return false; }

    auto PrepareEnemy = [&](AAscendEnemyCharacter* Enemy)
    {
        if (!Enemy) { return false; }
        Enemy->DispatchBeginPlay();
        auto* ASC = Enemy->GetAbilitySystemComponent();
        if (!ASC) { return false; }
        if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
            { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy)); }
        ASC->InitAbilityActorInfo(Enemy, Enemy);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 30.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 30.f);
        Enemy->Elements->SetElement(EAscendElement::None);
        Enemy->CharacterRewardKind = EAscendProgressionRewardKind::Normal;
        return true;
    };
    int32 Position = 0;
    auto SpawnEnemy = [&]()
    {
        auto* Enemy = S.World->SpawnActor<AAscendEnemyCharacter>(FVector(400 + 250 * Position++, 0, 100), FRotator::ZeroRotator, Spawn);
        return PrepareEnemy(Enemy) ? Enemy : nullptr;
    };
    auto Damage = [&](UAbilitySystemComponent* SourceASC, AAscendEnemyCharacter* Target, AActor* EffectCauser, float Amount)
    {
        if (!SourceASC || !Target || !Target->GetAbilitySystemComponent()) { return false; }
        auto EffectContext = SourceASC->MakeEffectContext();
        EffectContext.AddInstigator(SourceASC->GetAvatarActor(), EffectCauser);
        auto Spec = SourceASC->MakeOutgoingSpec(UAscendMagicDamageEffect::StaticClass(), 1.f, EffectContext);
        if (!Spec.IsValid()) { return false; }
        Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Amount);
        SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target->GetAbilitySystemComponent());
        return true;
    };

    auto* Victim = SpawnEnemy();
    if (!TestNotNull(TEXT("Normal enemy initialized"), Victim)) { return false; }
    Victim->MeleeCombat->LockAttackMovement();
    TestTrue(TEXT("Victim owns a movement lock before lethal damage"), Victim->MeleeCombat->IsAttackMovementLocked());
    TestTrue(TEXT("Real GAS incoming damage is applied"), Damage(PlayerASC, Victim, Hero, 100.f));
    TestTrue(TEXT("Incoming damage executes normal enemy death"), Victim->IsDead());
    TestEqual(TEXT("Player-attributed normal kill grants twenty XP"), S.Book->GetTotalExperience(), int64(20));
    TestFalse(TEXT("Shared death path releases attack movement lock"), Victim->MeleeCombat->IsAttackMovementLocked());
    TestFalse(TEXT("Shared death path leaves no active damage window"), Victim->MeleeCombat->IsDamageWindowOpen());
    Victim->Die();
    TestTrue(TEXT("A second GAS hit can reach the corpse without another reward"), Damage(PlayerASC, Victim, Hero, 100.f));
    TestEqual(TEXT("Repeated death and damage callbacks never duplicate XP"), S.Book->GetTotalExperience(), int64(20));

    auto* Scripted = SpawnEnemy();
    if (!TestNotNull(TEXT("Direct-death fixture initialized"), Scripted)) { return false; }
    Scripted->Die();
    TestTrue(TEXT("Direct Die still uses the common death path"), Scripted->IsDead());
    TestEqual(TEXT("Direct Die without a source earns no player XP"), S.Book->GetTotalExperience(), int64(20));

    auto* AIAttacker = SpawnEnemy();
    auto* AIVictim = SpawnEnemy();
    if (!TestNotNull(TEXT("AI source exists"), AIAttacker) || !TestNotNull(TEXT("AI victim exists"), AIVictim)) { return false; }
    TestTrue(TEXT("An AI-origin GAS effect can exercise lethal attribution"), Damage(AIAttacker->GetAbilitySystemComponent(), AIVictim, AIAttacker, 100.f));
    TestTrue(TEXT("AI-origin hit was actually lethal"), AIVictim->IsDead());
    TestEqual(TEXT("AI versus AI death cannot credit the nearby player's book"), S.Book->GetTotalExperience(), int64(20));

    auto* Dummy = S.World->SpawnActor<AAscendDummyEnemy>(FVector(2000, 0, 100), FRotator::ZeroRotator, Spawn);
    if (!TestNotNull(TEXT("Training dummy exists"), Dummy)) { return false; }
    Dummy->DummyProfile = NewObject<UAscendDummyProfile>(Dummy);
    Dummy->DummyProfile->MaxHealth = 30.f;
    Dummy->DummyProfile->DamagePerOrb = 100000.f;
    if (!TestTrue(TEXT("Training dummy GAS initializes"), PrepareEnemy(Dummy))) { return false; }
    Dummy->bGrantsCharacterRewards = true; // The dummy's virtual exclusion must override actor tuning.
    TestTrue(TEXT("The player's real damage kills the training dummy"), Damage(PlayerASC, Dummy, Hero, 100.f));
    TestTrue(TEXT("Dummy reached the shared lethal path"), Dummy->IsDead());
    TestEqual(TEXT("Even a lethal player hit on a dummy grants no character XP"), S.Book->GetTotalExperience(), int64(20));

    auto* ProjectileVictim = SpawnEnemy();
    auto* ProjectileCauser = S.World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Projectile target exists"), ProjectileVictim) || !TestNotNull(TEXT("Ordinary projectile causer exists"), ProjectileCauser)) { return false; }
    TestNull(TEXT("Projectile actor intentionally has no pawn/controller attribution"), Cast<APawn>(ProjectileCauser));
    TestTrue(TEXT("Player ASC applies damage through a separate projectile causer"), Damage(PlayerASC, ProjectileVictim, ProjectileCauser, 100.f));
    TestTrue(TEXT("Projectile-caused GAS damage is lethal"), ProjectileVictim->IsDead());
    TestEqual(TEXT("Source ASC avatar retains player kill credit for projectiles"), S.Book->GetTotalExperience(), int64(40));
    TestEqual(TEXT("Zero drop chance leaves only the guaranteed starter learned"), S.Book->GetLearnedScrolls().Num(), 1);
    TestFalse(TEXT("An eligible but unsuccessful drop is not automatically learned"), S.Book->IsLearned(Catalog->Scrolls[1]->SpellId));
    TestFalse(TEXT("Below-level scroll remains unavailable throughout routing checks"), S.Book->IsLearned(Catalog->Scrolls[2]->SpellId));

    TStrongObjectPtr<UAscendSpellbookSaveGame> Saved(Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromSlot(S.SaveSlot, 0)));
    if (!TestNotNull(TEXT("Only the GUID reward save is re-read"), Saved.Get())) { return false; }
    TestEqual(TEXT("Both earned kill transactions were durable"), Saved->TotalExperience, int64(40));
    TestEqual(TEXT("Only the two real player kills consumed reward receipts"), Saved->ProcessedCombatReceipts.Num(), 2);
    return true;
}
#endif
