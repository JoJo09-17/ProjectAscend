#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendFireArrowField.h"
#include "Combat/Magic/AscendWaterArrowField.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendMagicProjectile.h"
#include "Combat/Magic/AscendMagicPulseVisual.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/Magic/AscendMagicField.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/Magic/AscendMagicScrollLibrary.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Player/AscendPlayerController.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
bool Reject(FText& Reason, const TCHAR* Text) { Reason = FText::FromString(Text); return false; }
bool IsDodging(const AAscendCharacterBase* Hero)
{
    auto* Move = Hero ? Hero->GetCharacterMovement() : nullptr;
    if (Move && Move->GetRootMotionSource(TEXT("GamepadDodge")).IsValid()) { return true; }
    const auto* Combat = Hero ? Hero->MeleeCombat.Get() : nullptr;
    auto* Anim = Hero && Hero->GetMesh() ? Hero->GetMesh()->GetAnimInstance() : nullptr;
    if (Combat && Combat->Profile && Anim)
        for (UAnimMontage* Montage : Combat->Profile->Dodge.Directional)
            if (Montage && Anim->Montage_IsPlaying(Montage)) { return true; }
    return false;
}

struct FPulsePlacement
{
    FVector DamageCenter;
    FVector VisualCenter;
    FVector OcclusionOrigin;
};

FVector GetCastDirection(const AAscendCharacterBase* Hero)
{
    if (const auto* PC = Cast<AAscendPlayerController>(Hero->GetController())) { return PC->GetAbilityAimDirection().GetSafeNormal2D(); }
    return Hero->GetActorForwardVector().GetSafeNormal2D();
}

bool ResolvePulsePlacement(AAscendCharacterBase* Hero, float ForwardOffset,
    const FVector& Direction, FPulsePlacement& Placement, FText& Reason)
{
    const float HalfHeight = Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Placement.DamageCenter = Hero->GetActorLocation();
    Placement.VisualCenter = Placement.DamageCenter - FVector::UpVector * HalfHeight;
    Placement.OcclusionOrigin = Placement.DamageCenter + FVector(0, 0, 35.f);
    if (ForwardOffset <= 0.f) { return true; }
    if (!FMath::IsFinite(ForwardOffset) || Direction.ContainsNaN() || Direction.IsNearlyZero())
    { return Reject(Reason, TEXT("施法落点无效。")); }

    auto* World = Hero->GetWorld();
    const auto* Movement = Hero->GetCharacterMovement();
    const FVector Candidate = Hero->GetActorLocation() + Direction * ForwardOffset;
    // Use the character's standing height and step limit, rather than placing a blast on a distant floor below a cliff.
    const FVector TraceStart = Candidate + FVector::UpVector * HalfHeight;
    const FVector TraceEnd = Candidate - FVector::UpVector * (HalfHeight + Movement->MaxStepHeight);
    FCollisionObjectQueryParams Walls;
    Walls.AddObjectTypesToQuery(ECC_WorldStatic); Walls.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(AscendMagicPulseGround), false, Hero);
    FHitResult Ground;
    bool bFoundGround = false;
    for (int32 Skipped = 0; Skipped < 64; ++Skipped)
    {
        if (!World->LineTraceSingleByObjectType(Ground, TraceStart, TraceEnd, Walls, GroundQuery)) { break; }
        const auto* Component = Ground.GetComponent();
        if (!Component || Component->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block)
        {
            bFoundGround = !Ground.bStartPenetrating && Movement->IsWalkable(Ground);
            break;
        }
        // Query-only fluid/visual surfaces must not become spell landing platforms.
        GroundQuery.AddIgnoredComponent(Component);
    }
    if (!bFoundGround || FMath::Abs(Ground.ImpactPoint.Z - Placement.VisualCenter.Z) > Movement->MaxStepHeight + KINDA_SMALL_NUMBER)
    { return Reject(Reason, TEXT("前方没有同层可施法的地面。")); }
    const FVector GroundOrigin = Ground.ImpactPoint + FVector(0, 0, 5.f);
    FCollisionQueryParams Cover(SCENE_QUERY_STAT(AscendMagicPulsePlacement), false, Hero);
    if (FAscendCombatOcclusion::IsBlocked(World, Placement.OcclusionOrigin, GroundOrigin, Walls, Cover))
    { return Reject(Reason, TEXT("前方施法落点被障碍遮挡。")); }
    Placement.DamageCenter = Placement.VisualCenter = Ground.ImpactPoint;
    Placement.OcclusionOrigin = GroundOrigin;
    return true;
}

void ExecutePulse(AAscendCharacterBase* Hero, UAscendMagicScrollDefinition* Spell, const FPulsePlacement& Placement)
{
    AAscendMagicField::Pulse(Hero, Spell, Placement.DamageCenter, Placement.VisualCenter, Placement.OcclusionOrigin);
}
}

UAscendMagicScrollComponent::UAscendMagicScrollComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinderOptional<UAscendMagicScrollCatalog> DefaultCatalog(
        TEXT("/Game/Combat/Magic/DA_MagicScrollCatalog.DA_MagicScrollCatalog"));
    Catalog = DefaultCatalog.Get();
    ProgressionJourneyDefinition = FSoftObjectPath(TEXT("/Game/Journey/Tianqiong/DA_TianqiongJourney.DA_TianqiongJourney"));
}

void UAscendMagicScrollComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!IsEnabled()) { return; }
    Book = GetSpellbook();
    if (Book)
    {
        Book->InitializeBook(Catalog);
        Book->OnChanged.AddUniqueDynamic(this, &ThisClass::RefreshPassiveBonuses);
    }
    if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()))
    {
        Hero->OnCharacterDied.AddUniqueDynamic(this, &ThisClass::OnPassiveOwnerDied);
        if (Hero->Elements) { Hero->Elements->OnElementChanged.AddUniqueDynamic(this, &ThisClass::OnOwnerElementChanged); }
    }
    RefreshPassiveBonuses();
    if (auto* GI = GetWorld()->GetGameInstance())
        if (auto* Journey = GI->GetSubsystem<UAscendJourneySubsystem>())
        {
            Journey->OnProgressChanged.AddDynamic(this, &ThisClass::RefreshDiscoveryRewards);
            RefreshDiscoveryRewards();
        }
    if (Catalog && Catalog->bUnlockByLevelDrops)
    {
        GetWorld()->GetTimerManager().SetTimer(ProgressionRetryTimer, this,
            &ThisClass::RefreshCharacterProgression, 1.f, true);
    }
}

void UAscendMagicScrollComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(ProgressionRetryTimer); }
    CancelFireActions();
    FinishFieldCharge(false);
    CloseSpellbook();
    SuspendPassiveBonuses();
    if (Book) { Book->OnChanged.RemoveAll(this); }
    if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()))
    {
        Hero->OnCharacterDied.RemoveAll(this);
        if (Hero->Elements) { Hero->Elements->OnElementChanged.RemoveAll(this); }
    }
    if (GetWorld()) if (auto* GI = GetWorld()->GetGameInstance())
        if (auto* Journey = GI->GetSubsystem<UAscendJourneySubsystem>()) { Journey->OnProgressChanged.RemoveAll(this); }
    Super::EndPlay(Reason);
}

UAscendSpellbookSubsystem* UAscendMagicScrollComponent::GetSpellbook() const
{
    if (Book) { return Book; }
    auto* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    return GI ? GI->GetSubsystem<UAscendSpellbookSubsystem>() : nullptr;
}

bool UAscendMagicScrollComponent::IsEnabled() const
{
    // A failed save must keep ownership of these slots, never silently cast a weapon skill.
    return Catalog && GetWorld() && GetWorld()->GetNetMode() == NM_Standalone;
}

UAscendMagicScrollDefinition* UAscendMagicScrollComponent::GetEquippedSpell(int32 Slot) const
{
    const auto* Spellbook = GetSpellbook();
    auto* Scroll = IsEnabled() && Spellbook ? Spellbook->GetScrollForSlot(Slot) : nullptr;
    FText Reason;
    return CanEquipElement(Scroll, Reason) ? Scroll : nullptr;
}

EAscendElement UAscendMagicScrollComponent::GetCurrentElement() const
{
    const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    return Hero && Hero->Elements ? Hero->Elements->GetElement() : EAscendElement::None;
}

bool UAscendMagicScrollComponent::CanEquipElement(const UAscendMagicScrollDefinition* Scroll, FText& Reason) const
{
    const EAscendElement Element = GetCurrentElement();
    if (Element == EAscendElement::None) { return Reject(Reason, TEXT("请先选择角色元素。")); }
    if (!Scroll) { return Reject(Reason, TEXT("卷轴不存在。")); }
    if (!Scroll->SupportsElement(Element)) { return Reject(Reason, TEXT("只能装备和施放当前元素的卷轴。")); }
    if (!Scroll->SupportsProfession(GetCurrentProfession())) { Reason = FText::FromString(AscendScrollProfessionName(Scroll->Profession) + TEXT("卷轴，当前职业无法装备或施放。")); return false; }
    Reason = FText::GetEmpty();
    return true;
}

EAscendScrollProfession UAscendMagicScrollComponent::GetCurrentProfession() const
{
    const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    const auto* Profile = Hero && Hero->MeleeCombat ? Hero->MeleeCombat->Profile.Get() : nullptr;
    if (Profile && Profile->CombatStyle == EAscendCombatProfileStyle::Fighter) { return EAscendScrollProfession::Fighter; }
    if (Profile && Profile->CombatStyle == EAscendCombatProfileStyle::Archer) { return EAscendScrollProfession::Archer; }
    return EAscendScrollProfession::Saber;
}

void UAscendMagicScrollComponent::OnOwnerElementChanged(EAscendElement PreviousElement, EAscendElement NewElement)
{
    CancelFireActions();
    if (bHandlingElementChange) { return; }
    TGuardValue<bool> ElementGuard(bHandlingElementChange, true);
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    auto* ASC = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
    auto* Spellbook = GetSpellbook();
    // An unpossessed old pawn must not rewrite the active pawn's shared book.
    const bool bNeutralStartup = PreviousElement == EAscendElement::None && NewElement == EAscendElement::None;
    if (!bNeutralStartup && !bPassivesSuspended && IsEnabled() && Hero && Hero->HasAuthority() && ASC && ASC->GetAvatarActor() == Hero &&
        Spellbook && Spellbook->IsReady())
    {
        // The book broadcasts synchronously; defer its passive refresh until the transaction returns.
        TGuardValue<bool> Guard(bRefreshingPassives, true);
        if (!Spellbook->SelectCharacterLoadout(NewElement, GetCurrentProfession())) { LastCastFailure = Spellbook->GetLastError(); }
        // Persist the selected character element in the same input event; the
        // Journey director's periodic save remains a retry if storage is unavailable.
        if (NewElement != EAscendElement::None)
            if (auto* GI = GetWorld()->GetGameInstance())
                if (auto* Journey = GI->GetSubsystem<UAscendJourneySubsystem>();
                    Journey && Journey->IsReady() && Journey->GetElement() != NewElement && !Journey->SavePlayerChoice(Hero))
                { LastCastFailure = Journey->GetLastError(); }
    }
    // Runtime filtering also removes effects if the save transaction failed.
    RefreshPassiveBonuses();
    OnElementChanged.Broadcast();
}

int32 UAscendMagicScrollComponent::GetInputSlot(FGameplayTag Tag)
{
    if (Tag == AscendGameplayTags::InputTag_Ability_Slot1) { return 1; }
    if (Tag == AscendGameplayTags::InputTag_Ability_Slot2) { return 2; }
    if (Tag == AscendGameplayTags::InputTag_Ability_Slot3) { return 3; }
    return 0;
}

bool UAscendMagicScrollComponent::CanUseCharacter(FText& Reason, bool bAllowLightAttack, bool bAllowAir) const
{
    const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    if (!IsEnabled()) { return Reject(Reason, TEXT("卷轴系统仅支持当前单人旅程。")); }
    if (!Hero || Hero->IsDead()) { return Reject(Reason, TEXT("当前角色无法施法。")); }
    if (Hero->IsStaggered()) { return Reject(Reason, TEXT("受击中。")); }
    if (const auto* Enemy = Cast<AAscendEnemyCharacter>(Hero); Enemy && Enemy->IsHitReacting()) { return Reject(Reason, TEXT("受击中。")); }
    const auto* Movement = Hero->GetCharacterMovement();
    if (!Movement || (!Movement->IsMovingOnGround() && !bAllowAir)) { return Reject(Reason, TEXT("需要站在地面上。")); }
    if (IsDodging(Hero)) { return Reject(Reason, TEXT("闪避中。")); }
    const auto* Melee = Hero->MeleeCombat.Get();
    if (Melee && Melee->IsPrimaryMeleeSkillActive()) { return Reject(Reason, TEXT("技能执行中。")); }
    if ((Melee && Melee->IsHeavyAttacking()) || Hero->IsRangedHeavyAttacking()) { return Reject(Reason, TEXT("重击无法取消。")); }
    const bool bNormalAttack = (Melee && Melee->IsAttacking()) || Hero->IsRangedAttacking();
    if (bNormalAttack && !bAllowLightAttack) { return Reject(Reason, TEXT("攻击执行中。")); }
    const auto* ASC = Cast<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
    if (!ASC || !ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetManaAttribute())) { return Reject(Reason, TEXT("角色资源尚未初始化。")); }
    if (ASC->IsAbilityInputBlocked()) { return Reject(Reason, TEXT("技能输入暂不可用。")); }
    // The ordinary melee ability is the one allowed exclusive action; any other exclusive blocks casting.
    if (!(Melee && Melee->IsAttacking()) && ASC->IsActivationGroupBlocked(EAscendAbilityActivationGroup::ExclusiveBlocking))
    { return Reject(Reason, TEXT("其他技能执行中。")); }
    if (bCommittingCast) { return Reject(Reason, TEXT("正在施法。")); }
    Reason = FText::GetEmpty();
    return true;
}

bool UAscendMagicScrollComponent::CanCastSlot(int32 Slot, FText& Reason) const
{
    if (const auto* Avatar = Cast<AAscendCharacterBase>(GetOwner()); Avatar && Avatar->IsPlayingBowSkill()) return Reject(Reason, TEXT("技能正在蓄力。"));
    if (Slot < 1 || Slot > 3) { return Reject(Reason, TEXT("技能槽无效。")); }
    if (GetWorld() && GetWorld()->IsPaused()) { return Reject(Reason, TEXT("游戏已暂停。")); }
    if (SpellbookWidget) { return Reject(Reason, TEXT("请先关闭魔法书。")); }
    const auto* Spellbook = GetSpellbook();
    if (!Spellbook || !Spellbook->IsReady())
    {
        Reason = Spellbook ? Spellbook->GetLastError() : FText::FromString(TEXT("魔法书尚未初始化。"));
        return false;
    }
    const auto* Spell = Spellbook->GetScrollForSlot(Slot);
    if (!Spell) { return Reject(Reason, TEXT("技能槽为空。")); }
    if (!CanEquipElement(Spell, Reason)) { return false; }
    if (!Spell->IsValidDefinition() || Spell->IsPassive()) { return Reject(Reason, TEXT("卷轴配置无效。")); }
    const bool bVolley = CanVolley(Spell);
    if (!CanUseCharacter(Reason, Spell->bCanInterruptLightAttack, bVolley)) { return false; }
    if (bVolley) return true;
    if (Spell->Execution == EAscendScrollExecution::BlastStep && PendingBlast.IsValid())
        return Reject(Reason, TEXT("爆步箭尚未落地。"));
    if (Spell->Execution == EAscendScrollExecution::WeaponAttack)
    {
        const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
        if (!Hero || !Hero->MeleeCombat || !Hero->MeleeCombat->CanStartWeaponScroll(Spell))
        { return Reject(Reason,TEXT("当前职业缺少这项武技的动画配置。")); }
    }
    if (Spell->Execution == EAscendScrollExecution::FireThread && PendingThread.IsValid()) return false;
    if ((Thread.IsValid() && Thread->Matches(Spell)) || IsCurtainPushReady(Spell))
    {
        Reason = FText::GetEmpty();
        return true;
    }
    if (Spellbook->GetCooldownRemaining(Spell->SpellId) > 0.f) { return Reject(Reason, TEXT("魔法冷却中。")); }
    if (Spellbook->GetGlobalCooldownRemaining() > 0.f) { return Reject(Reason, TEXT("施法间隔中。")); }
    auto* Hero = CastChecked<AAscendCharacterBase>(GetOwner());
    auto* ASC = CastChecked<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
    const float Energy = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
    const float EnergyCost = GetEffectiveEnergyCost(Spell);
    if (!FMath::IsFinite(EnergyCost) || EnergyCost <= 0.f) { return Reject(Reason, TEXT("元素力消耗配置无效。")); }
    if (!FMath::IsFinite(Energy) || Energy < EnergyCost) { return Reject(Reason, TEXT("元素力不足。")); }
    if (Spell->Execution == EAscendScrollExecution::Heal &&
        ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()) >= ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()))
    { return Reject(Reason, TEXT("生命值已满。")); }
    if ((Spell->Execution == EAscendScrollExecution::Pulse || Spell->UsesGroundArrow()) && Spell->PulseForwardOffset > 0.f)
    {
        FPulsePlacement Placement;
        if (!ResolvePulsePlacement(Hero, GetEffectivePulseForwardOffset(Spell), GetCastDirection(Hero), Placement, Reason)) { return false; }
    }
    return true;
}

AAscendWaterArrowField* UAscendMagicScrollComponent::GetActiveCurtain() const
{
    return ActiveCurtain.Get();
}

bool UAscendMagicScrollComponent::IsCurtainPushReady(const UAscendMagicScrollDefinition* Spell) const
{
    return Spell && Spell->Execution == EAscendScrollExecution::WaterCurtain && ActiveCurtain.IsValid() && ActiveCurtain->CanPush();
}

void UAscendMagicScrollComponent::RegisterCurtain(AAscendWaterArrowField* Field)
{
    if (ActiveCurtain.IsValid()) ActiveCurtain->Destroy();
    ActiveCurtain = Field;
}

bool UAscendMagicScrollComponent::RequestCastSlot(int32 Slot)
{
    if (!CanCastSlot(Slot, LastCastFailure)) { return false; }
    // Actor-spawn callbacks must not recursively prepare and pay for another cast.
    TGuardValue<bool> CommitGuard(bCommittingCast, true);
    auto* Hero = CastChecked<AAscendCharacterBase>(GetOwner());
    if (!Hero->HasAuthority()) { return false; }
    if (Thread.IsValid() && Thread->Matches(GetEquippedSpell(Slot)))
    {
        if (!Hero->TryInterruptNormalAttack() || !Thread.IsValid()) return false;
        auto* Field = Thread.Get();
        Thread.Reset();
        Field->Detonate();
        return true;
    }
    if (IsCurtainPushReady(GetEquippedSpell(Slot)))
    {
        if (!Hero->TryInterruptNormalAttack()) return Reject(LastCastFailure, TEXT("当前动作无法取消。"));
        ActiveCurtain->Push();
        return true;
    }
    const bool bVolley = CanVolley(GetEquippedSpell(Slot));
    auto* Spell = bVolley ? DuplicateObject<UAscendMagicScrollDefinition>(AirSpell.Get(), GetTransientPackage())
                          : MakeSpellSnapshot(GetEquippedSpell(Slot));
    if (bVolley && Spell)
    {
        Spell->Execution = EAscendScrollExecution::Projectile;
        Spell->ProjectileCount = 2;
        Spell->Power *= Spell->VolleyPowerScale;
        Spell->Radius = Spell->VolleyRadius;
        Spell->StaggerSeconds = Spell->RadialVelocity = 0.f;
    }
    if (!Spell || !Spell->IsValidDefinition()) { return Reject(LastCastFailure, TEXT("施法数值无效。")); }
    auto* Spellbook = GetSpellbook();
    auto* ASC = CastChecked<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
    const FVector Direction = GetCastDirection(Hero);
    if (Direction.ContainsNaN() || Direction.IsNearlyZero()) { return Reject(LastCastFailure, TEXT("施法方向无效。")); }
    if (Spell->Execution == EAscendScrollExecution::WeaponAttack)
    {
        const FRotator Before = Hero->GetActorRotation();
        Hero->SetActorRotation(Direction.Rotation());
        if (!Hero->MeleeCombat->RequestWeaponScroll(Spell))
        { Hero->SetActorRotation(Before); return Reject(LastCastFailure,TEXT("武技未能起手，未消耗元素力。")); }
        if (auto* PC = Cast<AAscendPlayerController>(Hero->GetController())) { PC->ClearCombatInputForStagger(); }
        ASC->ClearAbilityInput();
        ASC->ApplyModToAttribute(UAscendAttributeSet::GetManaAttribute(),EGameplayModOp::Additive,-Spell->EnergyCost);
        Spellbook->CommitCast(Spell);
        if (Spell->CastNiagara) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),Spell->CastNiagara,Hero->GetActorLocation(),Direction.Rotation()); }
        LastCastFailure = FText::GetEmpty();
        return true;
    }
    const FVector Origin = Hero->GetActorLocation() + FVector(0, 0, 35.f);
    TArray<AAscendMagicProjectile*, TInlineAllocator<7>> Projectiles;
    const auto DestroyPreparedProjectiles = [&]()
    {
        for (auto* Projectile : Projectiles) { if (IsValid(Projectile)) { Projectile->Destroy(); } }
    };
    AAscendMagicField* Field = nullptr;
    FPulsePlacement PulsePlacement{};
    FGameplayEffectSpecHandle Healing;
    const bool bGroundArrow = Spell->UsesGroundArrow();
    if (bGroundArrow && !ResolvePulsePlacement(Hero, Spell->PulseForwardOffset, Direction, PulsePlacement, LastCastFailure)) return false;
    if (bGroundArrow || Spell->Execution == EAscendScrollExecution::Projectile)
    {
        for (int32 Index = 0; Index < Spell->ProjectileCount; ++Index)
        {
            const float Yaw = Spell->ProjectileCount > 1
                ? Spell->ProjectileSpreadDegrees * (float(Index) / float(Spell->ProjectileCount - 1) - .5f) : 0.f;
            FVector ShotDirection = Direction.RotateAngleAxis(Yaw, FVector::UpVector);
            if (bVolley)
            {
                ShotDirection.Z = (LaunchHeight - Origin.Z) / Spell->VolleyAimDistance;
                ShotDirection.Normalize();
            }
            auto* Projectile = GetWorld()->SpawnActorDeferred<AAscendMagicProjectile>(AAscendMagicProjectile::StaticClass(),
                FTransform(ShotDirection.Rotation(), Origin), Hero, Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
            if (!IsValid(Projectile))
            {
                DestroyPreparedProjectiles();
                return Reject(LastCastFailure, TEXT("无法创建完整魔法。"));
            }
            Projectile->InitializeSpell(Spell, ShotDirection, Spellbook->GetScrollRank(Spell->SpellId));
            if (bGroundArrow) Projectile->MirageGround = PulsePlacement.VisualCenter;
            Projectiles.Add(Projectile);
        }
        if (Projectiles.ContainsByPredicate([](const AAscendMagicProjectile* Projectile) { return !IsValid(Projectile); }))
        {
            DestroyPreparedProjectiles();
            return Reject(LastCastFailure, TEXT("无法创建完整魔法。"));
        }
    }
    else if (Spell->Execution == EAscendScrollExecution::Heal)
    {
        auto Context = ASC->MakeEffectContext();
        Context.AddInstigator(Hero, Hero); Context.AddSourceObject(Spell);
        Healing = ASC->MakeOutgoingSpec(UAscendMagicHealingEffect::StaticClass(), 1.f, Context);
        if (!Healing.IsValid()) { return Reject(LastCastFailure, TEXT("无法创建治疗。")); }
        Healing.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Spell->Power);
    }
    else if (!ResolvePulsePlacement(Hero, Spell->PulseForwardOffset, Direction, PulsePlacement, LastCastFailure)) { return false; }
    if (Spell->Execution == EAscendScrollExecution::Pulse && (Spell->PulseCount > 1 || Spell->InitialDelay > 0.f))
    {
        Field = GetWorld()->SpawnActorDeferred<AAscendMagicField>(AAscendMagicField::StaticClass(),
            FTransform(PulsePlacement.VisualCenter), Hero, Hero, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!IsValid(Field)) { return Reject(LastCastFailure, TEXT("无法创建持续魔法。")); }
        Field->Initialize(Spell, PulsePlacement.DamageCenter, PulsePlacement.VisualCenter, PulsePlacement.OcclusionOrigin, FMath::Max(1, Spellbook->GetScrollRank(Spell->SpellId)));
    }
    // Every rejection above is side-effect free. Retire old montage/notify identity before paying.
    if (!Hero->TryInterruptNormalAttack())
    {
        DestroyPreparedProjectiles();
        if (IsValid(Field)) { Field->Destroy(); }
        return Reject(LastCastFailure, TEXT("当前动作无法取消。"));
    }
    if (Field && Spell->FieldCastMontage)
    {
        UAnimInstance* Anim = Hero->GetMesh()->GetAnimInstance();
        if (!Anim || Anim->Montage_Play(Spell->FieldCastMontage) <= 0.f)
        {
            Field->Destroy();
            return Reject(LastCastFailure, TEXT("施法动画无法播放。"));
        }
        ChargingField = Field;
        ChargingMontage = Spell->FieldCastMontage;
        Hero->SetSkillBowCharge(true);
        FOnMontageBlendingOutStarted Cleanup;
        Cleanup.BindWeakLambda(this, [this](UAnimMontage* Montage, bool)
        {
            if (Montage == ChargingMontage) FinishFieldCharge(false);
        });
        Anim->Montage_SetBlendingOutDelegate(Cleanup, ChargingMontage);
    }
    if (auto* PC = Cast<AAscendPlayerController>(Hero->GetController())) { PC->ClearCombatInputForStagger(); }
    ASC->ClearAbilityInput();
    if (bVolley) bVolleyUsed = true;
    else
    {
        ASC->ApplyModToAttribute(UAscendAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, -Spell->EnergyCost);
        Spellbook->CommitCast(Spell);
    }
    if (Spell->Execution == EAscendScrollExecution::FireThread) PendingThread = Projectiles[0];
    if (Spell->Execution == EAscendScrollExecution::BlastStep) PendingBlast = Projectiles[0];
    Hero->SetActorRotation(Direction.Rotation());
    if (!Projectiles.IsEmpty())
    {
        for (auto* Projectile : Projectiles) { Projectile->FinishSpawning(Projectile->GetActorTransform()); }
    }
    else if (Field) { if (!ChargingField) Field->FinishSpawning(Field->GetActorTransform()); }
    else if (Healing.IsValid()) { ASC->ApplyGameplayEffectSpecToSelf(*Healing.Data); }
    else
    {
        ExecutePulse(Hero, Spell, PulsePlacement);
    }
    if (Spell->CastNiagara) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Spell->CastNiagara, Hero->GetActorLocation(), Direction.Rotation()); }
    LastCastFailure = FText::GetEmpty();
    return true;
}

void UAscendMagicScrollComponent::FinishFieldCharge(bool bRelease)
{
    if (!ChargingMontage) return;
    AAscendMagicField* Field = ChargingField;
    ChargingMontage = nullptr;
    ChargingField = nullptr;
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    if (Hero) Hero->SetSkillBowCharge(false);
    if (!IsValid(Field)) return;
    if (bRelease && IsValid(Hero) && !Hero->IsDead() && !Hero->IsStaggered())
    {
        Hero->PlayBowSkillReleaseFeedback();
        const USceneComponent* Bow = Hero->MeleeCombat ? Hero->MeleeCombat->GetWeaponVisual() : nullptr;
        const FName Grip(TEXT("Weapon_Bow_R"));
        const FVector Origin = Bow && Bow->DoesSocketExist(Grip)
            ? Bow->GetSocketLocation(Grip) : Hero->GetActorLocation() + FVector::UpVector * 35.f;
        const FVector Direction = (Field->GetActorLocation() - Origin).GetSafeNormal();
        if (!AAscendRangedProjectile::SpawnGuided(Hero, Origin, Direction, 0.f, false, nullptr, Field))
            Field->Destroy();
    }
    else
        Field->Destroy();
}

void UAscendReleaseSpellFieldNotify::Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Reference)
{
    Super::Notify(Mesh, Animation, Reference);
    if (!Mesh || !Mesh->GetOwner()) return;
    auto* Magic = Mesh->GetOwner()->FindComponentByClass<UAscendMagicScrollComponent>();
    if (Magic && Magic->ChargingMontage == Animation) Magic->FinishFieldCharge(true);
}

bool UAscendMagicScrollComponent::CanConfigure(FText& Reason) const
{
    if (!CanUseCharacter(Reason, false)) { return false; }
    const auto* Spellbook = GetSpellbook();
    if (!Spellbook || !Spellbook->IsReady()) { Reason = Spellbook ? Spellbook->GetLastError() : FText::FromString(TEXT("魔法书尚未初始化。")); return false; }
    if (Spellbook->GetSelectedLoadoutElement() != GetCurrentElement() || Spellbook->GetSelectedProfession() != GetCurrentProfession())
    { return Reject(Reason, TEXT("当前元素配置尚未成功保存，请重试打开魔法书。")); }
    if (bAllowConfigurationAnywhere) { return true; }
    for (TActorIterator<AAscendMagicScrollLibrary> It(GetWorld()); It; ++It)
        if (It->IsInRange(GetOwner())) { return true; }
    if (const auto* Director = AAscendJourneyDirector::FindDirector(this))
    {
        if (!Director->IsDungeonMap() && !Director->IsDescentMap() && !Director->IsTravelling() && Director->Definition)
            for (const auto& Point : Director->Definition->Points)
                if (Point.Kind == EAscendJourneyPointKind::Camp &&
                    FVector::DistSquared(GetOwner()->GetActorLocation(), Director->GetPointWorldLocation(Point.PointId)) <= FMath::Square(Point.Radius)) { return true; }
    }
    return Reject(Reason, TEXT("请在营火或卷轴书架旁调整魔法。"));
}

bool UAscendMagicScrollComponent::EquipScroll(int32 Slot, FName SpellId)
{
    RefreshPassiveBonuses(); // Retry a previously failed selection transaction before editing any slot.
    if (!CanConfigure(LastCastFailure)) { return false; }
    if (!SpellId.IsNone() && !CanEquipElement(GetSpellbook()->GetCatalog()->FindScroll(SpellId), LastCastFailure)) { return false; }
    const bool bEquipped = GetSpellbook()->EquipScroll(Slot, SpellId);
    if (!bEquipped) { LastCastFailure = GetSpellbook()->GetLastError(); }
    return bEquipped;
}

bool UAscendMagicScrollComponent::LearnScroll(FName SpellId)
{
    return IsEnabled() && GetSpellbook() && GetSpellbook()->IsReady() && GetSpellbook()->LearnScroll(SpellId);
}

void UAscendMagicScrollComponent::RefreshDiscoveryRewards()
{
    if (!IsEnabled() || !GetSpellbook() || !GetSpellbook()->IsReady()) { return; }
    if (Catalog->bUnlockByLevelDrops) { RefreshCharacterProgression(); return; }
    auto* GI = GetWorld()->GetGameInstance();
    const auto* Journey = GI ? GI->GetSubsystem<UAscendJourneySubsystem>() : nullptr;
    if (!Journey || !Journey->IsReady()) { return; }
    if (Catalog->bUnlockByDungeonCompletions)
    {
        if (!GetSpellbook()->ApplyCompletionProgress(Journey->GetCompletedDungeonRuns()))
        { LastCastFailure = GetSpellbook()->GetLastError(); }
        return;
    }
    TArray<FName> Rewards;
    for (const auto& Reward : Catalog->DiscoveryRewards)
        if (Journey->HasFlag(Reward.Key)) { Rewards.AddUnique(Reward.Value); }
    for (const auto& Bundle : Catalog->DiscoveryBundles)
        if (Journey->HasFlag(Bundle.Key))
            for (FName Id : Bundle.Value.ScrollIds) { Rewards.AddUnique(Id); }
    if (!Rewards.IsEmpty()) { GetSpellbook()->LearnScrolls(Rewards); }
}

void UAscendMagicScrollComponent::RefreshCharacterProgression()
{
    auto* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
    RefreshCharacterProgressionForJourney(GI ? GI->GetSubsystem<UAscendJourneySubsystem>() : nullptr);
}

void UAscendMagicScrollComponent::RefreshCharacterProgressionForJourney(UAscendJourneySubsystem* Journey)
{
    if (bRefreshingCharacterProgression) { return; }
    TGuardValue<bool> Guard(bRefreshingCharacterProgression, true);
    auto* Spellbook = GetSpellbook();
    if (!IsEnabled() || !Catalog->bUnlockByLevelDrops || !Spellbook) { return; }
    if (!Spellbook->IsReady())
    {
        if (!Spellbook->CanRetryInitialization() || !Spellbook->InitializeBook(Catalog))
        { LastCastFailure = Spellbook->GetLastError(); return; }
    }
    if (Journey && !Journey->IsReady() && !AAscendJourneyDirector::FindDirector(this))
    {
        if (Journey->IsSaveWriteBlocked()) { LastCastFailure = Journey->GetLastError(); return; }
        auto* Definition = Journey->GetDefinition();
        if (!Definition) { Definition = ProgressionJourneyDefinition.LoadSynchronous(); }
        if (!Definition)
        { LastCastFailure = FText::FromString(TEXT("角色成长缺少旅程定义，请检查配置。")); return; }
        const bool bHadArrival = Journey->HasPendingArrival();
        if (!Journey->LoadOrCreate(Definition)) { LastCastFailure = Journey->GetLastError(); return; }
        // Loading a journey normally queues its camp arrival. An identity-only
        // fallback must not leak that map-flow request into an unrelated world.
        if (!bHadArrival)
        {
            FAscendJourneyArrival IgnoredArrival;
            Journey->ConsumeArrival(IgnoredArrival);
        }
    }
    if (Journey && !Journey->IsReady())
    {
        LastCastFailure = Journey->GetLastError().IsEmpty()
            ? FText::FromString(TEXT("旅程尚未成功读取，角色成长暂不可用。")) : Journey->GetLastError();
        return;
    }
    if (Journey && Journey->IsReady() &&
        !Spellbook->SynchronizeJourney(Journey->GetProgressionId(), Journey->GetCompletedDungeonRuns()))
    { LastCastFailure = Spellbook->GetLastError(); return; }
    if (!Spellbook->RetryPendingCombatRewards()) { LastCastFailure = Spellbook->GetLastError(); }
}

bool UAscendMagicScrollComponent::CanVolley(const UAscendMagicScrollDefinition* Spell) const
{
    const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    return Spell && AirSpell && Spell->SpellId == AirSpell->SpellId && AirRank >= 2 && !bVolleyUsed &&
        Hero && !Hero->IsDead() && !Hero->IsStaggered() && Hero->GetCharacterMovement()->IsFalling();
}

void UAscendMagicScrollComponent::StopRetreatTrail()
{
    if (auto* Trail = RetreatTrail.Get()) Trail->DestroyComponent();
    RetreatTrail.Reset();
}

void UAscendMagicScrollComponent::CancelFireActions()
{
    CancelBlastStep();
    if (PendingThread.IsValid()) PendingThread->Destroy();
    PendingThread.Reset();
    if (Thread.IsValid()) Thread->Destroy();
    Thread.Reset();
}

void UAscendMagicScrollComponent::ResolveThread(AAscendMagicProjectile* Arrow, UAscendMagicScrollDefinition* Spell, FVector Ground)
{
    if (PendingThread.Get() != Arrow) return;
    PendingThread.Reset();
    Thread = AAscendFireArrowField::Place(GetOwner(), Spell, Ground);
}

void UAscendMagicScrollComponent::CancelBlastStep()
{
    StopRetreatTrail();
    if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()))
        Hero->LandedDelegate.RemoveDynamic(this, &ThisClass::OnBlastLanded);
    PendingBlast.Reset();
    AirSpell = nullptr;
    AirRank = 0;
    bBlastCharge = false;
}

void UAscendMagicScrollComponent::OnBlastLanded(const FHitResult& Hit)
{
    StopRetreatTrail();
    auto* Hero = CastChecked<AAscendCharacterBase>(GetOwner());
    Hero->LandedDelegate.RemoveDynamic(this, &ThisClass::OnBlastLanded);
    if (AirRank >= 3 && !Hero->IsDead() && !Hero->IsStaggered()) bBlastCharge = true;
    AirSpell = nullptr;
    AirRank = 0;
}

void UAscendMagicScrollComponent::ResolveBlastStep(AAscendMagicProjectile* Arrow,
    UAscendMagicScrollDefinition* Spell, FVector Ground, FVector Direction, int32 Rank)
{
    if (PendingBlast.Get() != Arrow) return;
    PendingBlast.Reset();
    auto* Hero = CastChecked<AAscendCharacterBase>(GetOwner());
    if (Hero->IsDead() || Hero->IsStaggered() || IsDodging(Hero) || !Hero->GetCharacterMovement()->IsMovingOnGround()) return;
    LaunchHeight = Hero->GetActorLocation().Z;
    AirSpell = Spell;
    AirRank = Rank;
    bVolleyUsed = false;
    Hero->LandedDelegate.AddUniqueDynamic(this, &ThisClass::OnBlastLanded);
    Hero->LaunchCharacter(-Direction.GetSafeNormal2D() * Spell->RetreatSpeed + FVector::UpVector * Spell->RetreatLift, true, true);
    const FVector Center = Ground + FVector::UpVector * 50.f;
    AAscendMagicField::Pulse(Hero, Spell, Center, Ground, Center);
    if (GetNetMode() == NM_DedicatedServer) return;
    auto* Binding = Hero->FindComponentByClass<UAscendNinjaCanvasBindingComponent>();
    if (!Binding)
    {
        Binding = NewObject<UAscendNinjaCanvasBindingComponent>(Hero);
        Binding->DiscoverOwnerComponents = false;
        Binding->RegisterComponent();
    }
    if (Spell->BlastImpactFX)
    {
        if (auto* Burst = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Spell->BlastImpactFX,
            Ground + FVector::UpVector * 5.f, FRotator::ZeroRotator, FVector(Spell->BlastImpactScale), true, false))
        {
            Burst->SetVariableVec3(TEXT("User.ProjectileDirection"), FVector::UpVector);
            Binding->BindNiagara(Burst);
            Burst->Activate();
            // The particle reader loops even after the visible burst has ended.
            FTimerHandle Expiry;
            GetWorld()->GetTimerManager().SetTimer(Expiry, FTimerDelegate::CreateWeakLambda(Burst,
                [Burst]() { Burst->DestroyComponent(); }), FMath::Max(.05f, Spell->BlastImpactDuration), false);
        }
    }
    if (Spell->RetreatTrailFX && AirSpell == Spell)
    {
        const float Z = Spell->TrailHeight - Hero->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
        if (auto* Trail = UNiagaraFunctionLibrary::SpawnSystemAttached(Spell->RetreatTrailFX,
            Hero->GetRootComponent(), NAME_None, FVector(0,0,Z), FRotator::ZeroRotator,
            EAttachLocation::KeepRelativeOffset, true, false))
        {
            RetreatTrail = Trail;
            Trail->SetVariableVec3(TEXT("User.ProjectileDirection"), -Direction.GetSafeNormal2D());
            Binding->BindNiagara(Trail);
            Trail->Activate();
        }
    }
}
