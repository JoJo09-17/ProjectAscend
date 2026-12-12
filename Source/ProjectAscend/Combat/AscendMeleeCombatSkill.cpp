#include "Combat/AscendMeleeCombatComponent.h"
#include "Engine/GameInstance.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendMeleeAbility.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"

bool UAscendMeleeCombatComponent::CanInterruptForDodge() const
{
    if (ActiveFighterSkill) { return ActiveFighterSkill->bAllowDodgeCancel; }
    if (IsAttacking() && CurrentAttack.DodgeCancelTime >= 0.f)
    {
        const auto* Anim = Character.IsValid() ? Character->GetMesh()->GetAnimInstance() : nullptr;
        return Anim && Anim->Montage_GetPosition(CurrentAttack.Montage) >= CurrentAttack.DodgeCancelTime;
    }
    return (Profile && Profile->CombatStyle == EAscendCombatProfileStyle::Saber) || !IsHeavyAttacking();
}

bool UAscendMeleeCombatComponent::AcceptsMeleeMontageInstance(const UAnimSequenceBase* Animation,int32 InstanceID) const
{
    if (!AcceptsDamageNotify(Animation) || !Character.IsValid()) { return false; }
    const auto* Anim=Character->GetMesh()->GetAnimInstance();
    const auto* Instance=Anim ? Anim->GetActiveInstanceForMontage(CurrentAttack.Montage) : nullptr;
    return Instance && Instance->GetInstanceID()==InstanceID;
}

bool UAscendMeleeCombatComponent::RequestFighterSkill()
{
    return Profile && Profile->CombatStyle==EAscendCombatProfileStyle::Fighter && RequestPrimaryMeleeSkill();
}

UAscendFighterSkillProfile* UAscendMeleeCombatComponent::GetPrimaryMeleeSkillProfile() const
{
    return GetMeleeSkillProfile(1);
}

UAscendFighterSkillProfile* UAscendMeleeCombatComponent::GetMeleeSkillProfile(int32 SkillSlot) const
{
    if (!Profile) { return nullptr; }
    if (Profile->CombatStyle==EAscendCombatProfileStyle::Fighter) { return SkillSlot==1 ? Profile->FighterSkill1.Get() : nullptr; }
    if (Profile->CombatStyle!=EAscendCombatProfileStyle::Saber) { return nullptr; }
    if (SkillSlot==1) { return Profile->SaberSkill1; }
    if (SkillSlot==2) { return Profile->SaberSkill2; }
    return SkillSlot==3 ? Profile->SaberUltimate.Get() : nullptr;
}

int32 UAscendMeleeCombatComponent::GetMeleeSkillSlotForInputTag(FGameplayTag InputTag) const
{
    if (!InputTag.IsValid()) { return 0; }
    for (int32 Slot=1;Slot<=3;++Slot)
    {
        const auto* Skill=GetMeleeSkillProfile(Slot);
        if (Skill && Skill->InputTag==InputTag) { return Slot; }
    }
    return 0;
}

#if !UE_BUILD_SHIPPING
static bool PlayerIgnoresSkillCooldown(const AActor* Owner)
{
    const auto* Pawn = Cast<APawn>(Owner);
    if (!Pawn || !Pawn->IsPlayerControlled() || !Pawn->GetGameInstance()) { return false; }
    const auto* Book = Pawn->GetGameInstance()->GetSubsystem<UAscendSpellbookSubsystem>();
    return Book && Book->GMHasNoCooldown();
}
#endif

float UAscendMeleeCombatComponent::GetMeleeSkillCooldownRemaining(int32 SkillSlot) const
{
#if !UE_BUILD_SHIPPING
    if (PlayerIgnoresSkillCooldown(GetOwner())) { return 0.f; }
#endif
    const auto* Skill=GetMeleeSkillProfile(SkillSlot);
    if (!Skill || !GetWorld()) { return 0.f; }
    const double* Ready=SkillReadyTimes.Find(TWeakObjectPtr<UAscendFighterSkillProfile>(const_cast<UAscendFighterSkillProfile*>(Skill)));
    return Ready ? FMath::Max(0.,*Ready-GetWorld()->GetTimeSeconds()) : 0.f;
}

void UAscendMeleeCombatComponent::ReduceSkillCooldown(int32 SkillSlot,float Seconds)
{
    auto* Skill = GetMeleeSkillProfile(SkillSlot);
    if (!GetOwner()->HasAuthority() || !GetWorld() || !Skill || !FMath::IsFinite(Seconds) || Seconds <= 0.f) { return; }
    if (double* Ready = SkillReadyTimes.Find(Skill)) { *Ready = FMath::Max(double(GetWorld()->GetTimeSeconds()),*Ready - Seconds); }
}

bool UAscendMeleeCombatComponent::CanAffordMeleeSkill(const UAscendFighterSkillProfile* Skill) const
{
    if (!Skill || !Character.IsValid() || !FMath::IsFinite(Skill->ActivationEnergyCost) || Skill->ActivationEnergyCost<0.f ||
        !FMath::IsFinite(Skill->CooldownSeconds) || Skill->CooldownSeconds<0.f) { return false; }
    if (const auto* Build = GetOwner()->FindComponentByClass<UAscendBuildComponent>(); Build && Build->UsesSceneElements()) { return true; }
    if (Skill->ActivationEnergyCost==0.f) { return true; }
    const auto* ASC=Character->GetAbilitySystemComponent();
    if (!ASC || !ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetManaAttribute())) { return false; }
    const float Energy=ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
    return FMath::IsFinite(Energy) && Energy>=Skill->ActivationEnergyCost;
}

bool UAscendMeleeCombatComponent::RequestPrimaryMeleeSkill()
{
    return RequestMeleeSkill(1);
}

bool UAscendMeleeCombatComponent::RequestMeleeSkill(int32 SkillSlot)
{
    auto* Skill=GetMeleeSkillProfile(SkillSlot);
    if (!Character.IsValid() || Character->IsDead() || Character->IsStaggered() ||
        !Skill || IsFighterSkillActive()) { return false; }
    if (const auto* Enemy=Cast<AAscendEnemyCharacter>(Character.Get()); Enemy && Enemy->IsHitReacting()) { return false; }
    if (!Character->GetCharacterMovement()->IsMovingOnGround()) { return false; }
    if (!GetOwner()->HasAuthority()) { ServerRequestMeleeSkill(SkillSlot); return true; }
    if (GetMeleeSkillCooldownRemaining(SkillSlot)>0.f || !CanAffordMeleeSkill(Skill)) { return false; }
    const auto* Mesh=Character->GetMesh()->GetSkeletalMeshAsset();
    const bool Single=Skill->Execution==EAscendMeleeSkillExecution::SingleAttack;
    if (!Mesh || !Character->GetMesh()->GetAnimInstance() || Skill->Stages.Num()!=(Single ? 1 : 4)) { return false; }
    for (const auto& Stage:Skill->Stages)
    {
        if (!Stage.Montage || !FMath::IsFinite(Stage.PlayRate) || Stage.PlayRate<=0 || Stage.Montage->GetSkeleton()!=Mesh->GetSkeleton()) { return false; }
    }
    if (!Single && Skill->Stages[2].Montage->GetSectionIndex(Skill->RushLoopSection)==INDEX_NONE) { return false; }
    AAscendCharacterBase* Target=Skill->bRequireTarget ? FindMeleeSkillTarget(Skill) : nullptr;
    const auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>();
    if (Skill->bRequireTarget && !Target && !(Resources && Resources->HasManufactureRecipe(SkillSlot))) { return false; }
    if (IsAttacking())
    {
        if (IsHeavyAttacking() || !Skill->bCanInterruptLightAttack) { return false; }
        CancelAttack();
    }
    if (auto* Controller=Cast<AAscendPlayerController>(Character->GetController())) { Controller->PrepareAttackFacing(true); }
    RequestedMeleeSkill=Skill;
    RequestedMeleeSkillSlot=SkillSlot;
    RequestedSkillTarget=Target;
    bFighterSkillRequested=true;
    bHeavyRequested=false;
    const bool Activated=ActivateMeleeAbility();
    bFighterSkillRequested=false;
    RequestedMeleeSkill=nullptr; RequestedMeleeSkillSlot=0; RequestedSkillTarget.Reset();
    const auto* Anim=Character->GetMesh()->GetAnimInstance();
    const bool Started=Activated && ActiveFighterSkill==Skill && IsAttacking() && Anim && Anim->Montage_IsPlaying(CurrentAttack.Montage);
    if (Started)
    {
        // Commit only after playback succeeds. Rejected input cannot consume energy,
        // start a cooldown, or interrupt an ordinary attack during validation above.
        const auto* SceneBuild = GetOwner()->FindComponentByClass<UAscendBuildComponent>();
        if (Skill->ActivationEnergyCost>0.f && !(SceneBuild && SceneBuild->UsesSceneElements()))
        { Character->GetAbilitySystemComponent()->ApplyModToAttribute(UAscendAttributeSet::GetManaAttribute(),EGameplayModOp::Additive,-Skill->ActivationEnergyCost); }
#if !UE_BUILD_SHIPPING
        if (!PlayerIgnoresSkillCooldown(GetOwner()))
#endif
        {
            SkillReadyTimes.Add(Skill, GetWorld()->GetTimeSeconds() + Skill->CooldownSeconds);
        }
        if (auto* Build = GetOwner()->FindComponentByClass<UAscendBuildComponent>()) { Build->NotifySkillCommitted(SkillSlot); }
    }
    else if (ActiveFighterSkill==Skill) { CancelAttack(); }
    return Started;
}

void UAscendMeleeCombatComponent::ServerRequestFighterSkill_Implementation() { RequestFighterSkill(); }
void UAscendMeleeCombatComponent::ServerRequestPrimaryMeleeSkill_Implementation() { RequestPrimaryMeleeSkill(); }
void UAscendMeleeCombatComponent::ServerRequestMeleeSkill_Implementation(int32 SkillSlot) { RequestMeleeSkill(SkillSlot); }

bool UAscendMeleeCombatComponent::StartFighterSkill(UAscendMeleeAbility* Ability,FAscendMeleeAttack& OutAttack)
{
    if (!RequestedMeleeSkill || RequestedMeleeSkill->Stages.IsEmpty() || !CanAffordMeleeSkill(RequestedMeleeSkill)) { return false; }
    ResetFlyingBlade();
    ClearFighterSkill();
    ActiveFighterSkill=RequestedMeleeSkill;
    ActiveMeleeSkillSlot=RequestedMeleeSkillSlot;
    SkillBlinkTarget=RequestedSkillTarget;
    FighterRushTarget=FindFighterRushTarget();
    FighterSkillStage=0;
    CurrentAttack=ActiveFighterSkill->Stages[0];
    // A configured manufacturing skill can cut empty ground/vegetation without a lock.
    if (!RequestedSkillTarget.IsValid())
        if (const auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>(); Resources && Resources->HasManufactureRecipe(ActiveMeleeSkillSlot))
            { CurrentAttack.bBlinkBehindLockedTarget = false; }
    ActiveAbility=Ability;
    ++BuildAttackSerial;
    bQueuedFollowUp=false; bQueuedHeavy=false;
    bCurrentAttackIsFinisher=ActiveFighterSkill->Execution==EAscendMeleeSkillExecution::SingleAttack;
    bFinisherFeedbackPlayed=false;
    ComboIndex=0;
    LightFourthHeavyFollowUpIndex=INDEX_NONE;
    LightThirdFollowUpIndex=0;
    OutAttack=CurrentAttack;
    LockAttackMovement();
    if (ActiveFighterSkill->bUseAirborneRootMotion)
    {
        // Walking discards authored root-motion Z. Flying follows the capsule's swept
        // vertical root motion and holds its height while the stationary loop plays.
        Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
        bSkillOwnsFlight=true;
    }
    return true;
}

void UAscendMeleeCombatComponent::AdvanceFighterSkill(int32 Stage)
{
    if (!ActiveFighterSkill || ActiveFighterSkill->Execution!=EAscendMeleeSkillExecution::FourStageLoop ||
        !ActiveAbility.IsValid() || !ActiveFighterSkill->Stages.IsValidIndex(Stage)) { return; }
    if (FighterSkillStage==2 && Character->CombatFeedback) { Character->CombatFeedback->StopImpulse(TEXT("FighterRush")); }
    WindowToken.Reset(); HitActors.Reset(); TrailSamples.Reset();
    if (Trail) { Trail->ClearAllMeshSections(); }
    FighterSkillStage=Stage;
    StopSkillAreaWind();
    CurrentAttack=ActiveFighterSkill->Stages[Stage];
    bCurrentAttackIsFinisher=Stage==3; bFinisherFeedbackPlayed=false;
	RestoreAttackRootMotion();
	if (Character->WindOutput) { Character->WindOutput->ClearWindWindows(); }
	if (!ActiveAbility->ContinueAttack(CurrentAttack)) { CancelAttack(); return; }
    if (Stage==2)
    {
        if (!IsFighterRushTargetValid(FighterRushTarget.Get())) { FighterRushTarget=FindFighterRushTarget(); }
        RushEnteredAt=GetWorld()->GetTimeSeconds();
        bRushExitRequested=false;
        // Loop only the stationary punch cycle, never the entry dash or recovery.
        if (auto* Anim=Character->GetMesh()->GetAnimInstance())
        { Anim->Montage_SetNextSection(ActiveFighterSkill->RushLoopSection,ActiveFighterSkill->RushLoopSection,CurrentAttack.Montage); }
    }
}

void UAscendMeleeCombatComponent::RecordFighterRushPress()
{
    if (!ActiveFighterSkill || ActiveFighterSkill->Execution!=EAscendMeleeSkillExecution::FourStageLoop || FighterSkillStage>2 || bRushExitRequested) { return; }
    const double Now=GetWorld()->GetTimeSeconds();
    // Started events represent edges. Ignore duplicate routing of the same edge in one frame.
    if (FMath::IsNearlyEqual(Now,LastRushPress,1.e-5)) { return; }
    const double Gap=FMath::Max(ActiveFighterSkill->MaxPressGap,.05f);
    RushPressCount=(Now-LastRushPress<=Gap) ? FMath::Min(RushPressCount+1,FMath::Max(2,ActiveFighterSkill->RequiredPresses)) : 1;
    LastRushPress=Now;
}

bool UAscendMeleeCombatComponent::CanAffordFighterRushPunch() const
{
    if (!ActiveFighterSkill || !Character.IsValid()) { return false; }
    if (const auto* Build = GetOwner()->FindComponentByClass<UAscendBuildComponent>(); Build && Build->UsesSceneElements()) { return true; }
    const float Cost=ActiveFighterSkill->RushEnergyCostPerPunch;
    if (!FMath::IsFinite(Cost) || Cost<0.f) { return false; }
    if (Cost==0.f) { return true; }
    const auto* ASC=Character->GetAbilitySystemComponent();
    if (!ASC || !ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetManaAttribute())) { return false; }
    const float Energy=ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
    return FMath::IsFinite(Energy) && Energy>=Cost;
}

void UAscendMeleeCombatComponent::AdvancePrimarySkillFromNotify(const UAnimSequenceBase* Animation,int32 InstanceID)
{
    if (GetOwner()->HasAuthority() && ActiveFighterSkill && ActiveFighterSkill->Execution==EAscendMeleeSkillExecution::FourStageLoop && FighterSkillStage<2 &&
        Character.IsValid() && !Character->IsDead() && !Character->IsStaggered() &&
        !IsDamageWindowOpen() && AcceptsMeleeMontageInstance(Animation,InstanceID))
    { AdvanceFighterSkill(FighterSkillStage+1); }
}

bool UAscendMeleeCombatComponent::TryPayFighterRushPunch()
{
    if (!GetOwner()->HasAuthority() || !CanAffordFighterRushPunch()) { return false; }
    if (const auto* Build = GetOwner()->FindComponentByClass<UAscendBuildComponent>(); Build && Build->UsesSceneElements()) { return true; }
    const float Cost=ActiveFighterSkill->RushEnergyCostPerPunch;
    if (Cost>0.f)
    {
        Character->GetAbilitySystemComponent()->ApplyModToAttribute(
            UAscendAttributeSet::GetManaAttribute(),EGameplayModOp::Additive,-Cost);
    }
    return true;
}

void UAscendMeleeCombatComponent::UpdateFighterSkill()
{
    if (!ActiveFighterSkill || ActiveFighterSkill->Execution!=EAscendMeleeSkillExecution::FourStageLoop || !IsAttacking() || !GetOwner()->HasAuthority()) { return; }
    const auto* Anim=Character->GetMesh()->GetAnimInstance();
    if (!Anim || !Anim->Montage_IsPlaying(CurrentAttack.Montage)) { return; }
    if (FighterSkillStage<2)
    {
        if (!IsDamageWindowOpen() && Anim->Montage_GetPosition(CurrentAttack.Montage)>=GetComboTransitionTime())
        { AdvanceFighterSkill(FighterSkillStage+1); }
    }
    else if (FighterSkillStage==2)
    {
        const double Now=GetWorld()->GetTimeSeconds();
        const bool Rhythm=RushPressCount>=FMath::Max(2,ActiveFighterSkill->RequiredPresses) && Now-LastRushPress<=FMath::Max(.05f,ActiveFighterSkill->MaxPressGap);
        const bool GraceOver=Now-RushEnteredAt>=FMath::Max(.05f,ActiveFighterSkill->EntryGraceTime);
        const bool Capped=ActiveFighterSkill->MaxRushDuration>0 && Now-RushEnteredAt>=ActiveFighterSkill->MaxRushDuration;
        bRushExitRequested |= (GraceOver && !Rhythm) || Capped || !CanAffordFighterRushPunch();
        // Finish the current fist's trace, then blend straight to the finisher.
        if (bRushExitRequested && !IsDamageWindowOpen())
        {
            if (ActiveFighterSkill->bUseAirborneRootMotion)
            {
                ReleaseSkillFlight();
                // Keep the spin pose and movement lock while descending. Its damage
                // windows are already disabled by bRushExitRequested; End is a landing clip.
                if (!Character->GetCharacterMovement()->IsMovingOnGround()) { return; }
            }
            AdvanceFighterSkill(3);
        }
    }
}

void UAscendMeleeCombatComponent::ClearFighterSkill()
{
    ActiveWeaponScroll = nullptr; ScrollContactPulse = 0;
    StopSkillAreaWind();
    ReleaseSkillFlight();
    if (ActiveFighterSkill && Character.IsValid() && Character->CombatFeedback) { Character->CombatFeedback->StopImpulse(TEXT("FighterRush")); }
    ActiveFighterSkill=nullptr; FighterSkillStage=-1; RushPressCount=0;
    ActiveMeleeSkillSlot=0; SkillBlinkTarget.Reset(); bSkillBlinkSucceeded=false;
    FighterRushTarget.Reset();
    LastRushPress=-100; RushEnteredAt=-100; bRushExitRequested=false;
}

bool UAscendMeleeCombatComponent::CanStartWeaponScroll(const UAscendMagicScrollDefinition* Scroll) const
{
    if (!Scroll || Scroll->Execution != EAscendScrollExecution::WeaponAttack || !Scroll->IsValidDefinition() ||
        !Character.IsValid() || !Profile || Character->IsDead() || Character->IsStaggered() || IsFighterSkillActive()) { return false; }
    const bool Fighter = Profile->CombatStyle == EAscendCombatProfileStyle::Fighter;
    if (!Fighter && Profile->CombatStyle != EAscendCombatProfileStyle::Saber) { return false; }
    if (!Scroll->SupportsProfession(Fighter ? EAscendScrollProfession::Fighter : EAscendScrollProfession::Saber)) { return false; }
    const auto& Stages = Scroll->bWeaponHeavy ? Profile->HeavyAttacks : Profile->LightAttacks;
    const auto* Mesh = Character->GetMesh();
    return Stages.IsValidIndex(Scroll->WeaponStage) && Stages[Scroll->WeaponStage].Montage && Mesh &&
        Mesh->GetSkeletalMeshAsset() && Mesh->GetAnimInstance() &&
        Stages[Scroll->WeaponStage].Montage->GetSkeleton() == Mesh->GetSkeletalMeshAsset()->GetSkeleton() &&
        Character->GetCharacterMovement()->IsMovingOnGround();
}

bool UAscendMeleeCombatComponent::RequestWeaponScroll(UAscendMagicScrollDefinition* Scroll)
{
    if (!GetOwner()->HasAuthority() || !CanStartWeaponScroll(Scroll)) { return false; }
    const int32 ComboStages = IsAttacking() || GetWorld()->GetTimeSeconds()-LastAttackEnd <= Profile->MeleeComboResetDelay
        ? FMath::Clamp(ComboIndex,0,4) : 0;
    if (IsAttacking() && (!Scroll->bCanInterruptLightAttack || IsHeavyAttacking())) { return false; }
    if (!Character->TryInterruptNormalAttack()) { return false; }
    auto* Skill = NewObject<UAscendFighterSkillProfile>(this);
    Skill->Execution = EAscendMeleeSkillExecution::SingleAttack;
    Skill->bAllowDodgeCancel = true; Skill->bEnableRushTracking = false;
    Skill->RushEnergyCostPerPunch = 0.f;
    auto Attack = (Scroll->bWeaponHeavy ? Profile->HeavyAttacks : Profile->LightAttacks)[Scroll->WeaponStage];
    Attack.FlyingBlade = nullptr; Attack.bBlinkBehindLockedTarget = false;
    Attack.HitFeedbackScale = Scroll->HitFeedbackScale;
    Skill->Stages.Add(Attack);
    RequestedMeleeSkill = Skill; RequestedMeleeSkillSlot = 0; bFighterSkillRequested = true;
    const bool Activated = ActivateMeleeAbility();
    bFighterSkillRequested = false; RequestedMeleeSkill = nullptr;
    const bool Started = Activated && ActiveFighterSkill == Skill && IsAttacking();
    if (Started)
    {
        ActiveWeaponScroll = DuplicateObject<UAscendMagicScrollDefinition>(Scroll,this);
        ActiveWeaponScroll->Power *= 1.f + ComboStages * Scroll->ComboPowerPercent / 100.f;
        ScrollContactPulse = 0;
        bHeavyRequested = Scroll->bWeaponHeavy;
    }
    return Started;
}

void UAscendMeleeCombatComponent::ReleaseSkillFlight()
{
    if (!bSkillOwnsFlight) { return; }
    bSkillOwnsFlight=false;
    if (Character.IsValid())
    {
        auto* Movement=Character->GetCharacterMovement();
        // Never overwrite an external death/stun movement mode. Falling finds the
        // actual floor instead of restoring Walking in mid-air after a cancellation.
        if (Movement->MovementMode==MOVE_Flying) { Movement->SetMovementMode(MOVE_Falling); }
    }
}
