#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicPassiveEffect.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMagicPassiveRuntimeTest, "Ascend.Combat.Magic.PassiveRuntime",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMagicPassiveRuntimeTest::RunTest(const FString&)
{
    const FString Slot = TEXT("AscendMagicPassives_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    TStrongObjectPtr<UGameInstance> Session(NewObject<UGameInstance>(GEngine));
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book(NewObject<UAscendSpellbookSubsystem>(Session.Get()));
    auto* Catalog = NewObject<UAscendMagicScrollCatalog>(Book.Get());
    auto AddScroll = [&](const TCHAR* Id, bool bPassive)
    {
        auto* Scroll = NewObject<UAscendMagicScrollDefinition>(Catalog);
        Scroll->SpellId = Id; Scroll->DisplayName = FText::FromString(Id);
        if (bPassive) { Scroll->Execution = EAscendScrollExecution::Passive; }
        Catalog->Scrolls.Add(Scroll); Catalog->StarterSpells.Add(Scroll->SpellId);
        return Scroll;
    };
    auto* Spell = AddScroll(TEXT("TestSpell"), false);
    Spell->EnergyCost = 20.f; Spell->CooldownSeconds = 10.f; Spell->Power = 40.f;
    Spell->ProjectileCount = 3; Spell->ProjectileSpreadDegrees = 20.f;
    Catalog->StarterSlots.Add(Spell->SpellId);
    auto* Vitals = AddScroll(TEXT("TestVitalPassive"), true);
    Vitals->PassiveBonuses.MaxHealth = 20.f; Vitals->PassiveBonuses.MaxMana = 10.f;
    Vitals->PassiveBonuses.Damage = 2.f; Vitals->PassiveBonuses.AttackSpeed = .02f;
    auto* Casting = AddScroll(TEXT("TestCastingPassive"), true);
    Casting->PassiveBonuses.SpellPowerPercent = 25.f;
    Casting->PassiveBonuses.SpellCostPercent = Casting->PassiveBonuses.SpellCooldownPercent = 20.f;
    Casting->PassiveBonuses.SpellRangePercent = 15.f; Casting->PassiveBonuses.SpellRadiusPercent = 10.f;
    Casting->PassiveBonuses.ProjectileSpeedPercent = 10.f; Casting->PassiveBonuses.HealingPercent = 30.f;
    auto* Larger = AddScroll(TEXT("TestLargerVitals"), true);
    Larger->PassiveBonuses.MaxHealth = 30.f; Larger->PassiveBonuses.MaxMana = 20.f;
    auto* Discount = AddScroll(TEXT("TestDiscountCap"), true);
    Discount->PassiveBonuses.SpellCostPercent = Discount->PassiveBonuses.SpellCooldownPercent = 100.f;
    auto* Unlearned = AddScroll(TEXT("TestUnlearned"), true);
    Unlearned->PassiveBonuses.MaxHealth = 1.f; Catalog->StarterSpells.Remove(Unlearned->SpellId);
    auto* FireSpell = AddScroll(TEXT("TestFireSpell"), false); FireSpell->Element = EAscendElement::Fire;
    auto* FirePassive = AddScroll(TEXT("TestFirePassive"), true); FirePassive->Element = EAscendElement::Fire;
    FirePassive->PassiveBonuses.MaxHealth = 11.f;
    Book->SetSaveSlotName(Slot);
    if (!TestTrue(TEXT("Isolated passive book initializes"), Book->InitializeBook(Catalog))) { return false; }

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MagicPassiveWorld")));
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto Cleanup = [&]() { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); UGameplayStatics::DeleteGameInSlot(Slot, 0); };
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero = World->SpawnActor<AAscendCharacterBase>(FVector(0,0,100), FRotator::ZeroRotator, Spawn);
    auto* PS = World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(PS);
    auto* PC = World->SpawnActor<AAscendPlayerController>(); PS->SetOwner(PC);
    auto* Magic = NewObject<UAscendMagicScrollComponent>(Hero);
    Magic->Book = Book.Get(); Magic->Catalog = Catalog; Magic->bAllowConfigurationAnywhere = true;
    Hero->AddInstanceComponent(Magic); Magic->RegisterComponent();
    Hero->DispatchBeginPlay(); PC->Possess(Hero); Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto* ASC = CastChecked<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
    if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(), 100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 60.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 40.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetDamageAttribute(), 10.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetAttackSpeedAttribute(), 1.f);
    auto Health = [&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()); };
    auto Mana = [&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); };
    auto MaxHealth = [&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()); };
    auto MaxMana = [&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute()); };
    FText ElementReason;
    TestFalse(TEXT("Neutral player cannot equip any passive"), Magic->EquipPassiveScroll(1, Vitals->SpellId));
    TestTrue(TEXT("Select wind for matching passives"), Hero->Elements->SetElement(EAscendElement::Wind));
    Hero->Elements->SetAffinity(EAscendElement::Wind, 0.f);
    TestFalse(TEXT("Foreign passive is rejected before saving"), Magic->EquipPassiveScroll(3, FirePassive->SpellId));
    TestNull(TEXT("Rejected foreign passive leaves slot unchanged"), Book->GetPassiveScrollForSlot(3));
    Magic->RefreshPassiveBonuses();
    TestEqual(TEXT("Learning alone does not grant passive attributes"), MaxHealth(), 100.f);
    TestTrue(TEXT("Equip a passive into independent slot"), Magic->EquipPassiveScroll(1, Vitals->SpellId));
    TestEqual(TEXT("Equipped max-health bonus"), MaxHealth(), 120.f);
    TestEqual(TEXT("Equipped max-mana bonus"), MaxMana(), 110.f);
    TestEqual(TEXT("Equipping does not heal injury"), Health(), 60.f);
    TestEqual(TEXT("Equipping does not refill mana"), Mana(), 40.f);
    TestEqual(TEXT("Basic damage gains flat bonus"), ASC->GetNumericAttribute(UAscendAttributeSet::GetDamageAttribute()), 12.f);
    TestTrue(TEXT("Attack speed gains additive 0.02"), FMath::IsNearlyEqual(ASC->GetNumericAttribute(UAscendAttributeSet::GetAttackSpeedAttribute()), 1.02f));
    const auto FirstHandle = Magic->PassiveEffect;
    TestTrue(TEXT("Learning new unselected passive succeeds"), Book->LearnScroll(Unlearned->SpellId));
    TestTrue(TEXT("Learning never removes or reapplies an unchanged effect"), Magic->PassiveEffect == FirstHandle);
    TestTrue(TEXT("Moving equipped passive swaps slots"), Magic->EquipPassiveScroll(2, Vitals->SpellId));
    TestTrue(TEXT("Reordering slots never reapplies equal bonuses"), Magic->PassiveEffect == FirstHandle);
    Magic->RefreshPassiveBonuses(); Magic->RefreshPassiveBonuses();
    TestEqual(TEXT("Repeated initialization never stacks max health"), MaxHealth(), 120.f);
    TestTrue(TEXT("Equip casting modifiers alongside attributes"), Magic->EquipPassiveScroll(1, Casting->SpellId));
    TestEqual(TEXT("Effective cost agrees with passive"), Magic->GetEffectiveEnergyCost(Spell), 16.f);
    TestEqual(TEXT("Effective cooldown agrees with passive"), Magic->GetEffectiveCooldown(Spell), 8.f);
    TStrongObjectPtr<UAscendMagicScrollDefinition> Snapshot(Magic->MakeSpellSnapshot(Spell));
    TestEqual(TEXT("Spell damage uses spell-power bonus"), Snapshot->Power, 50.f);
    TestTrue(TEXT("Range uses effective bonus"), FMath::IsNearlyEqual(Snapshot->Range, Spell->Range * 1.15f));
    TestTrue(TEXT("Radius uses effective bonus"), FMath::IsNearlyEqual(Snapshot->Radius, Spell->Radius * 1.1f));
    TestTrue(TEXT("Projectile speed uses effective bonus"), FMath::IsNearlyEqual(Snapshot->ProjectileSpeed, Spell->ProjectileSpeed * 1.1f));
    TestEqual(TEXT("Authored spell data stays unchanged"), Spell->Power, 40.f);
    auto* ForwardPulse = DuplicateObject<UAscendMagicScrollDefinition>(Spell, GetTransientPackage());
    ForwardPulse->Execution = EAscendScrollExecution::Pulse; ForwardPulse->PulseForwardOffset = 400.f;
    auto* PulseSnapshot = Magic->MakeSpellSnapshot(ForwardPulse);
    TestTrue(TEXT("Range passive increases forward placement distance"), FMath::IsNearlyEqual(PulseSnapshot->PulseForwardOffset, 460.f));
    TestTrue(TEXT("Preview uses the same forward distance as the cast snapshot"),
        FMath::IsNearlyEqual(Magic->GetEffectivePulseForwardOffset(ForwardPulse), PulseSnapshot->PulseForwardOffset));
    TestEqual(TEXT("Forward-range snapshot never changes the authored offset"), ForwardPulse->PulseForwardOffset, 400.f);
    auto* Healing = DuplicateObject<UAscendMagicScrollDefinition>(Spell, GetTransientPackage()); Healing->Execution = EAscendScrollExecution::Heal;
    TestTrue(TEXT("Healing uses only the healing bonus"), FMath::IsNearlyEqual(Magic->MakeSpellSnapshot(Healing)->Power, 52.f));
    TestTrue(TEXT("Actual cast accepts discounted cost"), Magic->RequestCastSlot(1));
    TestEqual(TEXT("Actual cast charges effective cost once"), Mana(), 24.f);
    TestEqual(TEXT("Actual cast commits discounted cooldown by unchanged spell ID"), Book->GetCooldownRemaining(Spell->SpellId), 8.f);
    TestTrue(TEXT("Remove casting passive"), Magic->EquipPassiveScroll(1, NAME_None));
    TestEqual(TEXT("Uninstall restores authored cost"), Magic->GetEffectiveEnergyCost(Spell), 20.f);
    TestEqual(TEXT("Already emitted spell snapshot retains power"), Snapshot->Power, 50.f);
    TestEqual(TEXT("Uninstall does not change an already committed cooldown"), Book->GetCooldownRemaining(Spell->SpellId), 8.f);
    TestTrue(TEXT("Equip reduction-cap fixture"), Magic->EquipPassiveScroll(1, Discount->SpellId));
    const float CappedCost = Magic->GetEffectiveEnergyCost(Spell);
    const float CappedCooldown = Magic->GetEffectiveCooldown(Spell);
    AddInfo(FString::Printf(TEXT("80%% reduction cap: cost=%.9f (expected 4), cooldown=%.9f (expected 2); absolute tolerance=0.00001"),
        CappedCost, CappedCooldown));
    // float(1 - 0.8) is slightly below 0.2. Keep the asserted gameplay bounds while allowing rounding.
    TestTrue(TEXT("Cost reduction cannot reach free casting"), FMath::IsNearlyEqual(CappedCost, 4.f, 1.e-5f));
    TestTrue(TEXT("Cooldown reduction remains bounded"), FMath::IsNearlyEqual(CappedCooldown, 2.f, 1.e-5f));
    TestTrue(TEXT("Replace cap fixture with larger vital bonus"), Magic->EquipPassiveScroll(1, Larger->SpellId));
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 145.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 125.f);
    TestTrue(TEXT("Remove a max-resource passive"), Magic->EquipPassiveScroll(2, NAME_None));
    TestEqual(TEXT("Removal clamps health to new ceiling"), Health(), 130.f);
    TestEqual(TEXT("Removal clamps mana to new ceiling"), Mana(), 120.f);
    TestTrue(TEXT("Re-equip missing passive"), Magic->EquipPassiveScroll(2, Vitals->SpellId));
    TestEqual(TEXT("Repeated equip cannot recover lost excess health"), Health(), 130.f);
    TestEqual(TEXT("Repeated equip cannot recover lost excess mana"), Mana(), 120.f);
    PC->UnPossess();
    TestEqual(TEXT("Unpossession removes passives from shared player ASC"), MaxHealth(), 100.f);
    Book->LearnScroll(Unlearned->SpellId); Magic->RefreshPassiveBonuses();
    TestEqual(TEXT("Suspended pawn cannot reapply passive state"), MaxHealth(), 100.f);
    PC->Possess(Hero); Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    TestEqual(TEXT("Repossessing restores equipped passives exactly once"), MaxHealth(), 150.f);
    // Simulate unavailable disk while changing elements: stale saved slots must never stay effective.
    const FString SavePath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), Slot + TEXT(".sav"));
    UGameplayStatics::DeleteGameInSlot(Slot, 0);
    TestTrue(TEXT("Create isolated save-write blocker"), IFileManager::Get().MakeDirectory(*SavePath));
    TestTrue(TEXT("Change element while save is unavailable"), Hero->Elements->SetElement(EAscendElement::Fire));
    TestFalse(TEXT("Element cleanup reports failed save"), Book->GetLastError().IsEmpty());
    TestEqual(TEXT("Failed save preserves persistent passive choices atomically"), Book->GetEquippedPassiveScrolls().Num(), 2);
    TestEqual(TEXT("Foreign passives stop immediately despite failed save"), MaxHealth(), 100.f);
    TestEqual(TEXT("Foreign spell modifiers are not retained"), Magic->GetPassiveBonuses().SpellPowerPercent, 0.f);
    TestNull(TEXT("Failed-save foreign active is hidden"), Magic->GetEquippedSpell(1));
    const float ManaBeforeForeignCast = Mana();
    TestFalse(TEXT("Failed-save foreign active cannot cast"), Magic->RequestCastSlot(1));
    TestEqual(TEXT("Foreign cast rejection never spends energy"), Mana(), ManaBeforeForeignCast);
    TestFalse(TEXT("Fire rejects learned wind passive"), Magic->CanEquipElement(Vitals, ElementReason));
    TestTrue(TEXT("Fire accepts learned fire passive"), Magic->CanEquipElement(FirePassive, ElementReason));
    TestTrue(TEXT("Remove isolated save-write blocker"), IFileManager::Get().DeleteDirectory(*SavePath));
    Magic->RefreshPassiveBonuses();
    TestEqual(TEXT("Retry persists removal of incompatible passives"), Book->GetEquippedPassiveScrolls().Num(), 0);
    TestNull(TEXT("Retry persists removal of incompatible active"), Book->GetScrollForSlot(1));
    TestTrue(TEXT("Element changes preserve learned collection"), Book->IsLearned(Vitals->SpellId) && Book->IsLearned(Spell->SpellId));
    TestEqual(TEXT("Element changes retain committed cooldown"), Book->GetCooldownRemaining(Spell->SpellId), 8.f);
    TestTrue(TEXT("Matching fire active equips"), Magic->EquipScroll(1, FireSpell->SpellId));
    TestTrue(TEXT("Matching fire passive equips"), Magic->EquipPassiveScroll(1, FirePassive->SpellId));
    TestEqual(TEXT("Matching fire passive takes effect once"), MaxHealth(), 111.f);
    TestTrue(TEXT("Explicitly clear player element"), Hero->Elements->SetElement(EAscendElement::None));
    TestEqual(TEXT("Explicit None removes all passive equipment"), Book->GetEquippedPassiveScrolls().Num(), 0);
    TestNull(TEXT("Explicit None removes active equipment"), Book->GetScrollForSlot(1));
    TestEqual(TEXT("Explicit None removes passive effects"), MaxHealth(), 100.f);
    TestFalse(TEXT("None cannot re-equip learned passive"), Magic->EquipPassiveScroll(1, FirePassive->SpellId));
    TestTrue(TEXT("Return from None to fire"), Hero->Elements->SetElement(EAscendElement::Fire));
    TestEqual(TEXT("Fire active configuration survives None"), Book->GetScrollForSlot(1), FireSpell);
    TestEqual(TEXT("Fire passive configuration survives None"), Book->GetPassiveScrollForSlot(1), FirePassive);
    TestEqual(TEXT("Restored fire passive applies exactly once"), MaxHealth(), 111.f);
    TestTrue(TEXT("Return to wind before lifecycle checks"), Hero->Elements->SetElement(EAscendElement::Wind));
    TestEqual(TEXT("Wind's two passive choices return automatically"), Book->GetEquippedPassiveScrolls().Num(), 2);
    TestEqual(TEXT("Restored wind bonuses apply exactly once"), MaxHealth(), 150.f);
    TestTrue(TEXT("Re-equip vital passive after returning to wind"), Magic->EquipPassiveScroll(1, Vitals->SpellId));
    TestTrue(TEXT("Re-equip larger passive after returning to wind"), Magic->EquipPassiveScroll(2, Larger->SpellId));
    Hero->Die();
    TestEqual(TEXT("Death clears passives"), MaxHealth(), 100.f);
    TestFalse(TEXT("Death invalidates tracked effect"), Magic->PassiveEffect.IsValid());
    Magic->RefreshPassiveBonuses();
    TestEqual(TEXT("Dead owner cannot reapply passives"), MaxHealth(), 100.f);
    TestEqual(TEXT("Death preserves equipped passive choices"), Book->GetEquippedPassiveScrolls().Num(), 2);
    Cleanup();
    return true;
}
#endif
