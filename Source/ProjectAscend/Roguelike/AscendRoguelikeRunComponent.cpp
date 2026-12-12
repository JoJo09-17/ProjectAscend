#include "Roguelike/AscendRoguelikeRunComponent.h"

#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "Roguelike/AscendBuildWidget.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Player/AscendPlayerController.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "Engine/GameInstance.h"

UAscendRoguelikeRunComponent::UAscendRoguelikeRunComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UAscendRoguelikeRunComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!Catalog)
    {
        Catalog = LoadObject<UAscendBuildCatalog>(nullptr, TEXT("/Game/Roguelike/DA_BuildCatalog.DA_BuildCatalog"), nullptr, LOAD_NoWarn);
    }
}

void UAscendRoguelikeRunComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    ResetRun();
    Super::EndPlay(Reason);
}

AAscendSkyCityDungeon* UAscendRoguelikeRunComponent::GetDungeon() const
{
    return Cast<AAscendSkyCityDungeon>(GetOwner());
}

UAscendBuildComponent* UAscendRoguelikeRunComponent::GetPlayerBuild() const
{
    return PlayerBuild.Get();
}

void UAscendRoguelikeRunComponent::TryInitializeForPawn(APawn* Pawn)
{
    if (bHandlingRun)
    {
        const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
        if (!bSettled && Now >= NextSnapshotAt) { RefreshSnapshot(); NextSnapshotAt = Now + 1.f; }
        return;
    }
    if (!Pawn || !Catalog || !GetOwner() || !GetOwner()->HasAuthority()) { return; }
    if (AAscendJourneyDirector::IsJourneyDungeon(this))
    {
        auto* Session=GetWorld() ? GetWorld()->GetGameInstance():nullptr;
        auto* Journey=Session ? Session->GetSubsystem<UAscendJourneySubsystem>():nullptr;
        if (!Journey || !Journey->RestorePlayerChoice(Pawn)) { return; }
    }
    if (RunPawn.Get() == Pawn && AttemptedCatalog.Get() == Catalog) { return; }
    RunPawn = Pawn;
    AttemptedCatalog = Catalog;
    auto* Character = Cast<AAscendCharacterBase>(Pawn);
    auto* Build = Pawn->FindComponentByClass<UAscendBuildComponent>();
    if (!Character || Character->IsDead() || !Build) { return; }
    const TArray<UAscendBuildDefinition*> Candidates = Catalog->GetEligibleBuilds(Pawn);
    EligibleBuilds.Reset();
    for (UAscendBuildDefinition* Definition : Candidates) { if (Definition) { EligibleBuilds.Add(Definition); } }
    if (EligibleBuilds.IsEmpty()) { return; }
    PlayerBuild = Build;
    RunSeed = GetDungeon() ? GetDungeon()->RunSeed : 0;
    bHandlingRun = true;
    Character->OnCharacterDied.AddUniqueDynamic(this, &ThisClass::HandleCharacterDied);
    if (EligibleBuilds.Num() == 1)
    {
        if (!StartDefinition(EligibleBuilds[0])) { ResetRun(); }
    }
    else { ShowScreen(EAscendBuildScreen::BuildSelection); }
}

bool UAscendRoguelikeRunComponent::StartDefinition(UAscendBuildDefinition* Definition)
{
    UAscendBuildComponent* Build = GetPlayerBuild();
    if (!Build || !Definition || !Build->StartBuild(Definition, RunSeed)) { return false; }
    // New runs start from a fresh resource baseline, independent of the hub's combat pickups.
    if (auto* Character = Cast<AAscendCharacterBase>(RunPawn.Get()))
    {
        if (UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent())
        {
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()));
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), Build->UsesSceneElements() ? 10.f : 0.f);
        }
    }
    RefreshSnapshot();
    return true;
}

void UAscendRoguelikeRunComponent::ResetRun()
{
    CloseScreen();
    if (auto* Character = Cast<AAscendCharacterBase>(RunPawn.Get()))
    {
        Character->OnCharacterDied.RemoveDynamic(this, &ThisClass::HandleCharacterDied);
    }
    if (UAscendBuildComponent* Build = GetPlayerBuild()) { Build->ResetBuild(); }
    PlayerBuild.Reset(); RunPawn.Reset(); AttemptedCatalog.Reset();
    EligibleBuilds.Reset(); RewardOffers.Reset(); RewardedRooms.Reset();
    Snapshot = LastLiveBuild = LastLiveStats = FText::GetEmpty();
    bHandlingRun = bSettled = bVictory = bChoosing = false;
    PendingRewardRoom = INDEX_NONE; RunSeed = 0;
    NextSnapshotAt = 0.f;
}

uint64 UAscendRoguelikeRunComponent::RoomRewardKey(int32 RoomId) const
{
    return (static_cast<uint64>(static_cast<uint32>(RunSeed)) << 32) | static_cast<uint32>(RoomId);
}

bool UAscendRoguelikeRunComponent::WasRoomRewarded(int32 RoomId) const
{
    return RewardedRooms.Contains(RoomRewardKey(RoomId));
}

void UAscendRoguelikeRunComponent::HandleRoomCleared(int32 RoomId, EAscendSkyRoomKind Kind)
{
    if (!bHandlingRun || bSettled) { return; }
    RefreshSnapshot();
    if (Kind == EAscendSkyRoomKind::Boss) { SettleRun(true); return; }
    if (Kind != EAscendSkyRoomKind::Combat && Kind != EAscendSkyRoomKind::Elite) { return; }
    if (WasRoomRewarded(RoomId) || PendingRewardRoom == RoomId) { return; }
    UAscendBuildComponent* Build = GetPlayerBuild();
    if (!Build || !Build->GetActiveDefinition()) { return; }
    RewardOffers.Reset();
    for (UAscendBuildUpgrade* Upgrade : Build->GenerateOffers(Kind == EAscendSkyRoomKind::Elite))
    {
        if (Upgrade) { RewardOffers.Add(Upgrade); }
    }
    if (RewardOffers.IsEmpty())
    {
        // A completed or exhausted tree must never trap a run in an empty mandatory modal.
        RewardedRooms.Add(RoomRewardKey(RoomId));
        if (auto* Character = Cast<AAscendCharacterBase>(RunPawn.Get()))
        {
            if (UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent())
            {
                const float MaxHealth = ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute());
                const float Health = ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
                const float MaxMana = ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute());
                const float Mana = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
                ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), FMath::Min(MaxHealth, Health + MaxHealth * .15f));
                ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), FMath::Min(MaxMana, Mana + 20.f));
            }
        }
        if (auto* Dungeon = GetDungeon()) { Dungeon->EncounterMessage = TEXT("可用升级已完成：获得补给，恢复15%生命与20点元素力。"); }
        return;
    }
    PendingRewardRoom = RoomId;
    ShowScreen(EAscendBuildScreen::Reward);
}

void UAscendRoguelikeRunComponent::HandleCharacterDied(AAscendCharacterBase* Character)
{
    if (Character == RunPawn.Get()) { HandlePlayerDeath(); }
}

bool UAscendRoguelikeRunComponent::HandlePlayerDeath()
{
    if (!bHandlingRun) { return false; }
    if (!bSettled) { SettleRun(false); }
    return true;
}

void UAscendRoguelikeRunComponent::RefreshSnapshot()
{
    if (bSettled) { return; }
    if (UAscendBuildComponent* Build = GetPlayerBuild(); Build && Build->GetActiveDefinition())
    {
        LastLiveBuild = DescribeBuild(false);
        LastLiveStats = Build->GetRuntime() ? Build->GetRuntime()->GetSummaryText() : FText::GetEmpty();
    }
}

void UAscendRoguelikeRunComponent::SettleRun(bool bWon)
{
    RefreshSnapshot();
    bSettled = true; bVictory = bWon;
    int32 Cleared = 0;
    FString Outcome = bWon ? TEXT("首领已击败") : TEXT("本次冒险结束");
    if (auto* Dungeon = GetDungeon())
    {
        for (const FAscendSkyRoom& Room : Dungeon->Rooms)
        {
            if (Room.State == EAscendSkyRoomState::Cleared && (Room.Kind == EAscendSkyRoomKind::Combat || Room.Kind == EAscendSkyRoomKind::Elite || Room.Kind == EAscendSkyRoomKind::Boss)) { ++Cleared; }
        }
        if (bWon && AAscendJourneyDirector::IsJourneyDungeon(this) && !Dungeon->EncounterMessage.IsEmpty())
        {
            // The dungeon records the victory before settling the run. Show that
            // save/unlock outcome in the result panel, including write failures.
            Outcome += TEXT("\n") + Dungeon->EncounterMessage;
        }
    }
    Snapshot = FText::FromString(FString::Printf(TEXT("%s\n\n战斗清房：%d    已领取奖励：%d\n本局种子：%d\n\n%s\n\n%s"),
        *Outcome, Cleared, RewardedRooms.Num(), RunSeed,
        *LastLiveBuild.ToString(), *LastLiveStats.ToString()));
    PendingRewardRoom = INDEX_NONE; RewardOffers.Reset();
    // Preserve the result as values before removing the runtime's effects and subscriptions.
    if (UAscendBuildComponent* Build = GetPlayerBuild()) { Build->ResetBuild(); }
    ShowScreen(EAscendBuildScreen::Result);
}

void UAscendRoguelikeRunComponent::ToggleBuildView()
{
    if (!bHandlingRun || bSettled) { return; }
    if (Screen == EAscendBuildScreen::BuildView) { CloseBuildView(); }
    else if (Screen == EAscendBuildScreen::None) { ShowScreen(EAscendBuildScreen::BuildView); }
}

void UAscendRoguelikeRunComponent::CloseBuildView()
{
    if (Screen == EAscendBuildScreen::BuildView) { CloseScreen(); }
}

bool UAscendRoguelikeRunComponent::ChooseEntry(int32 Index)
{
    if (bChoosing || Index < 0 || Index >= GetEntryCount()) { return false; }
    TGuardValue<bool> Guard(bChoosing, true);
    if (Screen == EAscendBuildScreen::BuildSelection)
    {
        if (!EligibleBuilds.IsValidIndex(Index) || !StartDefinition(EligibleBuilds[Index])) { return false; }
        CloseScreen();
        return true;
    }
    if (Screen == EAscendBuildScreen::Reward)
    {
        UAscendBuildComponent* Build = GetPlayerBuild();
        if (!Build || !RewardOffers.IsValidIndex(Index) || !Build->ChooseUpgrade(RewardOffers[Index]->UpgradeId)) { return false; }
        RewardedRooms.Add(RoomRewardKey(PendingRewardRoom));
        PendingRewardRoom = INDEX_NONE; RewardOffers.Reset();
        RefreshSnapshot();
        CloseScreen();
        return true;
    }
    if (Screen == EAscendBuildScreen::BuildView) { CloseBuildView(); return true; }
    if (Screen == EAscendBuildScreen::Result)
    {
        if(AAscendJourneyDirector::IsJourneyDungeon(this) && bVictory)
        {
            const bool bReturned=AAscendJourneyDirector::ReturnFromDungeon(this,Index==1);
            if(!bReturned && Dialog) { Dialog->Refresh(); }
            return bReturned;
        }
        if (Index == 0) { RestartRun(); } else { ReturnToCity(); }
        return true;
    }
    return false;
}

void UAscendRoguelikeRunComponent::RestartRun()
{
    if (!bHandlingRun || !bSettled || !GetWorld()) { return; }
    const auto* Dungeon = GetDungeon();
    const FString Map = UGameplayStatics::GetCurrentLevelName(this, true);
    const FName ReturnMap = Dungeon ? Dungeon->GetReturnMap() : NAME_None;
    int32 Seed = static_cast<int32>(GetTypeHash(FGuid::NewGuid()) & 0x7fffffff);
    if (Seed <= 0 || Seed == RunSeed) { Seed = RunSeed == MAX_int32 ? 1 : RunSeed + 1; }
    const FString Options = FString::Printf(TEXT("ReturnMap=%s?RunSeed=%d"), *ReturnMap.ToString(), Seed);
    if (auto* Character = Cast<AAscendCharacterBase>(RunPawn.Get()); Character && Character->Elements) { Character->Elements->SaveForLevelTravel(); }
    CloseScreen();
    bHandlingRun = false;
    UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
}

void UAscendRoguelikeRunComponent::ReturnToCity()
{
    if (!bHandlingRun || !bSettled) { return; }
    if(AAscendJourneyDirector::IsJourneyDungeon(this))
    {
        if(!AAscendJourneyDirector::ReturnFromDungeon(this,!bVictory) && Dialog) { Dialog->Refresh(); }
        return;
    }
    CloseScreen();
    bHandlingRun = false;
    if (auto* Dungeon = GetDungeon()) { Dungeon->ReturnToMainCity(); }
}

void UAscendRoguelikeRunComponent::ClearCombatInput(APlayerController* PC)
{
    if (!PC) { return; }
    if (auto* AscendPC = Cast<AAscendPlayerController>(PC)) { AscendPC->ClearCombatInputForStagger(); }
    if (auto* Character = Cast<AAscendCharacterBase>(PC->GetPawn()))
    {
        if (Character->MeleeCombat) { Character->MeleeCombat->ClearBufferedAttackInput(); }
        if (auto* ASC = Cast<UAscendAbilitySystemComponent>(Character->GetAbilitySystemComponent())) { ASC->ClearAbilityInput(); }
        if (Character->Elements) { Character->Elements->SetAbsorbing(false); }
        if (auto* Resources = Character->FindComponentByClass<UAscendElementResourceComponent>()) { Resources->SetGathering(false); }
    }
    PC->FlushPressedKeys();
}

void UAscendRoguelikeRunComponent::CapturePresentation()
{
    if (bPresentationCaptured) { return; }
    APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC || !PC->IsLocalController()) { return; }
    ModalController = PC;
    bPreviousPaused = UGameplayStatics::IsGamePaused(this);
    bPreviousCursor = PC->bShowMouseCursor;
    bPreviousClickEvents = PC->bEnableClickEvents;
    bPreviousMouseOverEvents = PC->bEnableMouseOverEvents;
    if (FSlateApplication::IsInitialized()) { PreviousFocus = FSlateApplication::Get().GetUserFocusedWidget(0); }
    if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
    {
        PreviousMouseCapture = static_cast<int32>(Viewport->GetMouseCaptureMode());
        PreviousMouseLock = static_cast<int32>(Viewport->GetMouseLockMode());
        bPreviousHideCursorDuringCapture = Viewport->HideCursorDuringCapture();
        Viewport->SetMouseCaptureMode(EMouseCaptureMode::NoCapture);
        Viewport->SetMouseLockMode(EMouseLockMode::DoNotLock);
        Viewport->SetHideCursorDuringCapture(false);
    }
    ClearCombatInput(PC);
    PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
    PC->bShowMouseCursor = true; PC->bEnableClickEvents = true; PC->bEnableMouseOverEvents = true;
    // Preserve the caller's input mode exactly: modal Slate focus consumes input, so no
    // SetInputMode override (whose previous value has no public shipping getter) is needed.
    UGameplayStatics::SetGamePaused(this, true);
    if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().ReleaseAllPointerCapture(); }
    bPresentationCaptured = true;
}

void UAscendRoguelikeRunComponent::RestorePresentation()
{
    if (!bPresentationCaptured) { return; }
    if (APlayerController* PC = ModalController.Get())
    {
        ClearCombatInput(PC);
        PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false);
        PC->bShowMouseCursor = bPreviousCursor;
        PC->bEnableClickEvents = bPreviousClickEvents;
        PC->bEnableMouseOverEvents = bPreviousMouseOverEvents;
        if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
        {
            Viewport->SetMouseCaptureMode(static_cast<EMouseCaptureMode>(PreviousMouseCapture));
            Viewport->SetMouseLockMode(static_cast<EMouseLockMode>(PreviousMouseLock));
            Viewport->SetHideCursorDuringCapture(bPreviousHideCursorDuringCapture);
        }
        UGameplayStatics::SetGamePaused(this, bPreviousPaused);
        if (FSlateApplication::IsInitialized())
        {
            if (TSharedPtr<SWidget> Focus = PreviousFocus.Pin()) { FSlateApplication::Get().SetUserFocus(0, Focus, EFocusCause::SetDirectly); }
            else { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
        }
    }
    bPresentationCaptured = false;
    ModalController.Reset(); PreviousFocus.Reset();
}

void UAscendRoguelikeRunComponent::ShowScreen(EAscendBuildScreen NewScreen)
{
    Screen = NewScreen;
    CapturePresentation();
    APlayerController* PC = ModalController.Get();
    if (!PC) { return; }
    if (!Dialog)
    {
        Dialog = CreateWidget<UAscendBuildWidget>(PC, UAscendBuildWidget::StaticClass());
        if (!Dialog) { return; }
        Dialog->InitializeRun(this);
        Dialog->AddToViewport(200);
    }
    Dialog->Refresh();
    Dialog->SetUserFocus(PC);
    Dialog->SetKeyboardFocus();
}

void UAscendRoguelikeRunComponent::CloseScreen()
{
    if (Dialog) { Dialog->RemoveFromParent(); Dialog = nullptr; }
    Screen = EAscendBuildScreen::None;
    RestorePresentation();
}

int32 UAscendRoguelikeRunComponent::GetEntryCount() const
{
    switch (Screen)
    {
        case EAscendBuildScreen::BuildSelection: return EligibleBuilds.Num();
        case EAscendBuildScreen::Reward: return RewardOffers.Num();
        case EAscendBuildScreen::BuildView: return 1;
        case EAscendBuildScreen::Result: return 2;
        default: return 0;
    }
}

FText UAscendRoguelikeRunComponent::GetTitle() const
{
    switch (Screen)
    {
        case EAscendBuildScreen::BuildSelection: return FText::FromString(TEXT("选择本局流派"));
        case EAscendBuildScreen::Reward: return FText::FromString(TEXT("清房奖励 · 选择一项升级"));
        case EAscendBuildScreen::BuildView: return FText::FromString(TEXT("本局构筑"));
        case EAscendBuildScreen::Result: return FText::FromString(bVictory ? TEXT("挑战成功") : TEXT("挑战结束"));
        default: return FText::GetEmpty();
    }
}

FText UAscendRoguelikeRunComponent::GetDescription() const
{
    switch (Screen)
    {
        case EAscendBuildScreen::BuildSelection: return FText::FromString(TEXT("职业和元素保持不变。选择一个核心机制，后续奖励围绕本局流派成长。"));
        case EAscendBuildScreen::Reward: return FText::FromString(TEXT("升级立即生效，仅在本局保留。精英房在前置满足时至少提供一项质变升级。"));
        case EAscendBuildScreen::BuildView: return DescribeBuild(true);
        case EAscendBuildScreen::Result:
            if(AAscendJourneyDirector::IsJourneyDungeon(this) && GetWorld() && GetWorld()->GetGameInstance())
                if(auto* Journey=GetWorld()->GetGameInstance()->GetSubsystem<UAscendJourneySubsystem>(); Journey && !Journey->GetLastError().IsEmpty())
                    { return FText::FromString(Snapshot.ToString()+TEXT("\n\n保存未完成，尚未离开。恢复存档写入后可重试返回。\n")+Journey->GetLastError().ToString()); }
            return Snapshot;
        default: return FText::GetEmpty();
    }
}

FText UAscendRoguelikeRunComponent::GetEntryTitle(int32 Index) const
{
    if (Screen == EAscendBuildScreen::BuildSelection && EligibleBuilds.IsValidIndex(Index)) { return EligibleBuilds[Index]->DisplayName; }
    if (Screen == EAscendBuildScreen::Reward && RewardOffers.IsValidIndex(Index))
    {
        const UAscendBuildUpgrade* Upgrade = RewardOffers[Index];
        const int32 Rank = GetPlayerBuild() ? GetPlayerBuild()->GetRank(Upgrade->UpgradeId) + 1 : 1;
        return FText::FromString(FString::Printf(TEXT("%s  %d/%d%s"), *Upgrade->DisplayName.ToString(), Rank, Upgrade->GetEffectiveMaxRank(), Upgrade->bCapstone ? TEXT(" · 质变") : TEXT("")));
    }
    if (Screen == EAscendBuildScreen::BuildView && Index == 0) { return FText::FromString(TEXT("返回战斗")); }
    if (Screen == EAscendBuildScreen::Result)
    {
        if(AAscendJourneyDirector::IsJourneyDungeon(this))
        {
            if(Index==0) { return FText::FromString(bVictory?TEXT("返回遗迹入口 · 继续旅程"):TEXT("重试侧殿 · 新随机布局")); }
            if(Index==1) { return FText::FromString(TEXT("返回当前旅站 · 结束本次构筑")); }
        }
        if (Index == 0) { return FText::FromString(TEXT("再来一局")); }
        if (Index == 1) { return FText::FromString(TEXT("返回主城")); }
    }
    return FText::GetEmpty();
}

FText UAscendRoguelikeRunComponent::GetEntryDescription(int32 Index) const
{
    if (Screen == EAscendBuildScreen::BuildSelection && EligibleBuilds.IsValidIndex(Index)) { return EligibleBuilds[Index]->Description; }
    if (Screen == EAscendBuildScreen::Reward && RewardOffers.IsValidIndex(Index))
    {
        const UAscendBuildUpgrade* Upgrade = RewardOffers[Index];
        const int32 NextRank = GetPlayerBuild() ? GetPlayerBuild()->GetRank(Upgrade->UpgradeId) + 1 : 1;
        return Upgrade->GetRankDescription(NextRank);
    }
    if (Screen == EAscendBuildScreen::Result)
    {
        if(AAscendJourneyDirector::IsJourneyDungeon(this))
            { return FText::FromString(bVictory ? TEXT("角色经验、已获得卷轴与各系配置自动保存，返回营火可装配。离开后清空临时升级与元素库存，生命恢复、元素力重置为10。") : TEXT("失败不丢失角色经验、营地、已获得卷轴和技能配置。可重试本遗迹，或回当前旅站继续旅程。")); }
        return FText::FromString(Index == 0 ? TEXT("保留职业与元素，以新种子开始；清空本局升级与随身元素，生命和蓝量恢复至开局状态。") : TEXT("结束本次冒险并返回入口主城。"));
    }
    return FText::GetEmpty();
}

FText UAscendRoguelikeRunComponent::DescribeBuild(bool bIncludeLocked) const
{
    const UAscendBuildComponent* Build = GetPlayerBuild();
    const UAscendBuildDefinition* Definition = Build ? Build->GetActiveDefinition() : nullptr;
    if (!Definition) { return LastLiveBuild; }
    FString Description = Definition->DisplayName.ToString() + TEXT("\n") + Definition->Description.ToString();
    for (const UAscendBuildUpgrade* Upgrade : Definition->Upgrades)
    {
        if (!Upgrade) { continue; }
        const int32 Rank = Build->GetRank(Upgrade->UpgradeId);
        if (!bIncludeLocked && Rank == 0) { continue; }
        Description += FString::Printf(TEXT("\n\n%s%s  %d/%d"), Upgrade->bCapstone ? TEXT("◆ ") : TEXT(""), *Upgrade->DisplayName.ToString(), Rank, Upgrade->GetEffectiveMaxRank());
        if (bIncludeLocked)
        {
            Description += TEXT("\n") + Upgrade->GetRankDescription(FMath::Max(Rank, 1)).ToString();
            if (Upgrade->RequiredBranchRanks > 0)
            {
                Description += FString::Printf(TEXT("\n分支进度 %d/%d"), Build->GetBranchProgress(Upgrade->Branch), Upgrade->RequiredBranchRanks);
            }
            for (const FAscendBuildPrerequisite& Required : Upgrade->Prerequisites)
            {
                const UAscendBuildUpgrade* Prior = Definition->FindUpgrade(Required.UpgradeId);
                Description += FString::Printf(TEXT("\n前置：%s %d/%d"), Prior ? *Prior->DisplayName.ToString() : *Required.UpgradeId.ToString(), Build->GetRank(Required.UpgradeId), Required.Rank);
            }
        }
    }
    return FText::FromString(Description);
}

FText UAscendRoguelikeRunComponent::GetRunSummary() const
{
    return bSettled ? Snapshot : LastLiveBuild;
}
