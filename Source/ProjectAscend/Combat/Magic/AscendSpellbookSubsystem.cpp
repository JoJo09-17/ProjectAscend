#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Combat/Magic/AscendDroppedScroll.h"

namespace
{
// Receipts are enemy-instance GUIDs, not replay protection against manually
// rolling back an offline save. Bound history to keep the permanent file small.
constexpr int32 MaxCombatReceipts = 4096;
constexpr int32 MaxPendingCombatRewards = 1024;

bool HasValidSpellbookHeader(const TArray<uint8>& Bytes)
{
    int64 Offset = 0;
    auto Skip = [&](int64 Size)
    {
        if (Size < 0 || Size > Bytes.Num() - Offset) { return false; }
        Offset += Size;
        return true;
    };
    auto ReadInt = [&](int32& Value)
    {
        if (int64(sizeof(Value)) > Bytes.Num() - Offset) { return false; }
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(Value));
        Offset += sizeof(Value);
        return true;
    };
    // Validate serialized FString lengths before UE can allocate from them. No
    // FString/FName deserializer is used while inspecting untrusted header bytes.
    auto ReadString = [&](const FString* Expected = nullptr)
    {
        int32 SignedCount = 0;
        if (!ReadInt(SignedCount)) { return false; }
        const int64 Count = SignedCount < 0 ? -int64(SignedCount) : int64(SignedCount);
        const int64 Width = SignedCount < 0 ? sizeof(uint16) : sizeof(uint8);
        if (Count > 1024 || Count * Width > Bytes.Num() - Offset) { return false; }
        if (Count == 0) { return !Expected || Expected->IsEmpty(); }
        if (Expected && Expected->Len() != Count - 1) { return false; }
        for (int64 Index = 0; Index < Count; ++Index)
        {
            uint16 Character = 0;
            FMemory::Memcpy(&Character, Bytes.GetData() + Offset + Index * Width, Width);
            if ((Index == Count - 1) != (Character == 0)) { return false; }
            if (Expected && Index < Count - 1 && Character != (*Expected)[int32(Index)]) { return false; }
        }
        Offset += Count * Width;
        return true;
    };

    int32 Magic = 0, FileVersion = 0;
    // Non-GVAS input makes UE fall back to an unsafe legacy class-name path.
    // This feature writes modern version 3 headers only.
    if (!ReadInt(Magic) || Magic != 0x53415647 || !ReadInt(FileVersion) || FileVersion != 3) { return false; }
    // UE4/UE5 package versions, then engine major/minor/patch and changelist.
    if (!Skip(2 * sizeof(int32) + 3 * sizeof(uint16) + sizeof(uint32)) || !ReadString()) { return false; }
    int32 CustomFormat = 0, CustomCount = 0;
    // Optimized custom versions contain a GUID and int32 per entry. Other
    // format values may assert inside UE's FCustomVersionContainer::Serialize.
    if (!ReadInt(CustomFormat) || CustomFormat != 3 || !ReadInt(CustomCount) || CustomCount < 0 || CustomCount > 1024 ||
        !Skip(int64(CustomCount) * (4 * sizeof(uint32) + sizeof(int32)))) { return false; }
    const FString ExpectedClass = UAscendSpellbookSaveGame::StaticClass()->GetPathName();
    return ReadString(&ExpectedClass) && Offset < Bytes.Num();
}

UAscendSpellbookSaveGame* ReadSpellbook(const FString& Slot)
{
    TArray<uint8> Bytes;
    if (!UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) || Bytes.Num() < 64 || Bytes.Num() > 1024 * 1024) { return nullptr; }
    if (!HasValidSpellbookHeader(Bytes)) { return nullptr; }
    return Cast<UAscendSpellbookSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
}

bool IsValidLoadoutElement(EAscendElement Element)
{
    return static_cast<uint8>(Element) <= static_cast<uint8>(EAscendElement::Earth);
}

void SplitLegacyLoadout(UAscendSpellbookSaveGame* Candidate, const UAscendMagicScrollCatalog* Catalog)
{
    Candidate->ElementLoadouts.Reset();
    for (uint8 Value = uint8(EAscendElement::Wind); Value <= uint8(EAscendElement::Earth); ++Value)
    { Candidate->ElementLoadouts.Add(static_cast<EAscendElement>(Value), FAscendElementScrollLoadout()); }
    const auto Distribute = [&](const TArray<FName>& Slots, bool bPassive)
    {
        for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
        {
            if (const auto* Scroll = Catalog->FindScroll(Slots[Slot]))
            {
                auto& Loadout = Candidate->ElementLoadouts.FindChecked(Scroll->Element);
                (bPassive ? Loadout.EquippedPassives : Loadout.EquippedSpells)[Slot] = Scroll->SpellId;
            }
        }
    };
    Distribute(Candidate->EquippedSpells, false);
    Distribute(Candidate->EquippedPassives, true);
    Candidate->EquippedSpells.Reset(); Candidate->EquippedPassives.Reset();
    Candidate->SelectedElement = EAscendElement::None;
    Candidate->Version = 3;
}

void SplitProfessionLoadouts(UAscendSpellbookSaveGame* Candidate, const UAscendMagicScrollCatalog* Catalog)
{
    const auto Legacy = Candidate->ElementLoadouts;
    Candidate->OtherProfessionLoadouts.Reset();
    Candidate->SelectedProfession = EAscendScrollProfession::Saber;
    for (auto Profession : {EAscendScrollProfession::Saber, EAscendScrollProfession::Fighter, EAscendScrollProfession::Archer})
    {
        FAscendProfessionScrollLoadout Copy; Copy.Elements = Legacy;
        for (auto& Pair : Copy.Elements)
            for (auto* Slots : {&Pair.Value.EquippedSpells, &Pair.Value.EquippedPassives})
                for (FName& Id : *Slots)
                    if (const auto* Scroll = Catalog->FindScroll(Id); Scroll && !Scroll->SupportsProfession(Profession)) { Id = NAME_None; }
        if (Profession == Candidate->SelectedProfession) { Candidate->ElementLoadouts = MoveTemp(Copy.Elements); }
        else { Candidate->OtherProfessionLoadouts.Add(Profession, MoveTemp(Copy)); }
    }
    Candidate->Version = 5;
}
}

void UAscendSpellbookSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // Native construction can reset an inline field after CDO configuration.
    // Copy before any book is loaded; initialization itself performs no save IO.
    SaveSlotName = GetDefault<UAscendSpellbookSubsystem>()->SaveSlotName;
}

bool UAscendSpellbookSubsystem::SetSaveSlotName(const FString& InSlot)
{
    if (State || Catalog || InSlot.IsEmpty() || InSlot.Contains(TEXT("/")) || InSlot.Contains(TEXT("\\"))) { return false; }
    SaveSlotName = InSlot;
    return true;
}

bool UAscendSpellbookSubsystem::InitializeBook(UAscendMagicScrollCatalog* InCatalog)
{
    if (IsReady()) { return Catalog == InCatalog; }
    if (!InCatalog || !InCatalog->IsValidCatalog())
    {
        LastError = FText::FromString(TEXT("卷轴目录无效，请检查魔法数据资产。"));
        return false;
    }
    Catalog = InCatalog;
    bLoadFailed = false;
    if (UGameplayStatics::DoesSaveGameExist(SaveSlotName, 0))
    {
        auto* Loaded = ReadSpellbook(SaveSlotName);
        bool bMovedVortex = false;
        const FName VortexId(TEXT("archer-ember-vortex"));
        const auto* Vortex = Catalog->FindScroll(VortexId);
        if (Loaded && Vortex && !Vortex->IsPassive())
        {
            auto MoveVortex = [&](TArray<FName>& Passive, TArray<FName>& Active)
            {
                const int32 Old = Passive.IndexOfByKey(VortexId);
                if (Old == INDEX_NONE) return;
                Passive[Old] = NAME_None;
                if (!Active.Contains(VortexId))
                {
                    const int32 Free = Active.IsValidIndex(Old) && Active[Old].IsNone()
                        ? Old : Active.IndexOfByKey(NAME_None);
                    if (Free != INDEX_NONE) Active[Free] = VortexId;
                }
                bMovedVortex = true;
            };
            MoveVortex(Loaded->EquippedPassives, Loaded->EquippedSpells);
            for (auto& Entry : Loaded->ElementLoadouts)
                MoveVortex(Entry.Value.EquippedPassives, Entry.Value.EquippedSpells);
            for (auto& Profession : Loaded->OtherProfessionLoadouts)
                for (auto& Entry : Profession.Value.Elements)
                    MoveVortex(Entry.Value.EquippedPassives, Entry.Value.EquippedSpells);
        }
        if (!ValidateState(Loaded))
        {
            bLoadFailed = true;
            LastError = FText::FromString(TEXT("魔法书存档无法读取或版本不兼容，已保留原存档。请恢复存档后重试。"));
            return false;
        }
        // Split legacy mixed slots by their authored element, retaining each original slot number.
        // Guaranteed learning never replaces a saved loadout or fills a deliberately empty slot.
        bool bUpgrade = Loaded->Version < 5 || bMovedVortex;
        auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(Loaded, this);
        if (Loaded->Version < 3) { SplitLegacyLoadout(Candidate, Catalog); }
        if (Loaded->Version < 4)
        {
            Candidate->Version = 4;
            Candidate->bPendingLegacyProgressionMigration = true;
        }
        for (FName Id : Catalog->StarterSpells)
        {
            if (!Candidate->LearnedSpells.Contains(Id)) { Candidate->LearnedSpells.Add(Id); bUpgrade = true; }
            if (!Candidate->AcquiredScrolls.Contains(Id)) { Candidate->AcquiredScrolls.Add(Id); bUpgrade = true; }
        }
        if (Candidate->Version < 5) { SplitProfessionLoadouts(Candidate, Catalog); }
        if (bUpgrade) { return Commit(Candidate); }
        State = Loaded;
        LastError = FText::GetEmpty();
        OnChanged.Broadcast();
        return true;
    }
    return Commit(CreateStarterState());
}

UAscendSpellbookSaveGame* UAscendSpellbookSubsystem::CreateStarterState()
{
    auto* Fresh = NewObject<UAscendSpellbookSaveGame>(this);
    for (FName Id : Catalog->StarterSpells) { Fresh->LearnedSpells.AddUnique(Id); }
    Fresh->EquippedSpells = Catalog->StarterSlots;
    Fresh->EquippedSpells.SetNum(3);
    SplitLegacyLoadout(Fresh, Catalog);
    Fresh->Version = 4;
    Fresh->AcquiredScrolls = Fresh->LearnedSpells;
    if (Catalog->StarterSlots.IsEmpty())
    {
        // A new profile begins with one basic spell per element. Never run this
        // on loaded profiles: their deliberately empty slots are meaningful.
        for (FName Id : Catalog->StarterSpells)
        {
            const auto* Scroll = Catalog->FindScroll(Id);
            if (Scroll && !Scroll->IsPassive())
            {
                auto& Slots = Fresh->ElementLoadouts.FindChecked(Scroll->Element).EquippedSpells;
                if (Slots[0].IsNone()) { Slots[0] = Id; }
            }
        }
    }
    SplitProfessionLoadouts(Fresh, Catalog);
    return Fresh;
}

bool UAscendSpellbookSubsystem::ValidateState(const UAscendSpellbookSaveGame* Candidate) const
{
    if (!Candidate || !Catalog || Candidate->Version < 1 || Candidate->Version > 5) { return false; }
    if (Candidate->Version < 5 && !Candidate->OtherProfessionLoadouts.IsEmpty()) { return false; }
    TSet<FName> Learned, Equipped;
    for (FName Id : Candidate->LearnedSpells)
    {
        if (!Catalog->FindScroll(Id) || Learned.Contains(Id)) { return false; }
        Learned.Add(Id);
    }
    if (Candidate->Version < 4)
    {
        if (!Candidate->AcquiredScrolls.IsEmpty() || Candidate->TotalExperience != 0 || Candidate->ProgressionJourneyId.IsValid() ||
            !Candidate->ProcessedCombatReceipts.IsEmpty() || Candidate->bPendingLegacyProgressionMigration) { return false; }
    }
    else
    {
        if (Candidate->TotalExperience < 0 || Candidate->ProcessedCombatReceipts.Num() > MaxCombatReceipts ||
            (Candidate->bPendingLegacyProgressionMigration && Candidate->ProgressionJourneyId.IsValid())) { return false; }
        TSet<FName> Acquired;
        for (FName Id : Candidate->AcquiredScrolls)
        {
            if (!Learned.Contains(Id) || Acquired.Contains(Id)) { return false; }
            Acquired.Add(Id);
        }
        TSet<FGuid> Receipts;
        for (const FGuid& Id : Candidate->ProcessedCombatReceipts)
        {
            if (!Id.IsValid() || Receipts.Contains(Id)) { return false; }
            Receipts.Add(Id);
        }
        if (!Candidate->ProgressionJourneyId.IsValid() && (Candidate->TotalExperience != 0 || !Receipts.IsEmpty())) { return false; }
    }
    TSet<FName> SharedPassives;
    for (const auto& Slot : Candidate->ArcherPassiveSlots)
    {
        const auto* Scroll = Catalog->FindScroll(Slot.Value);
        if (Slot.Key < 1 || Slot.Key > 3 || !Scroll || !Scroll->bArrowMechanic ||
            !Learned.Contains(Slot.Value) || SharedPassives.Contains(Slot.Value)) { return false; }
        SharedPassives.Add(Slot.Value);
    }
    for (const auto& Rank : Candidate->ScrollRanks)
    {
        const auto* Scroll = Catalog->FindScroll(Rank.Key);
        if (!Learned.Contains(Rank.Key) || !Scroll || Rank.Value < 1 || Rank.Value > Scroll->MaxRank) { return false; }
    }
    const auto ValidateSlots = [&](const TArray<FName>& Slots, bool bPassive, EAscendElement Element)
    {
        if (Slots.Num() != 3) { return false; }
        for (FName Id : Slots)
        {
            if (Id.IsNone()) { continue; }
            const auto* Scroll = Catalog->FindScroll(Id);
            if (!Learned.Contains(Id) || Equipped.Contains(Id) || !Scroll || Scroll->bArrowMechanic || Scroll->IsPassive() != bPassive ||
                (Element != EAscendElement::None && !Scroll->SupportsElement(Element))) { return false; }
            Equipped.Add(Id);
        }
        return true;
    };
    if (Candidate->Version < 3)
    {
        if (!Candidate->ElementLoadouts.IsEmpty() || Candidate->SelectedElement != EAscendElement::None) { return false; }
        return ValidateSlots(Candidate->EquippedSpells, false, EAscendElement::None) &&
            (Candidate->Version == 1 ? Candidate->EquippedPassives.IsEmpty() : ValidateSlots(Candidate->EquippedPassives, true, EAscendElement::None));
    }
    if (!Candidate->EquippedSpells.IsEmpty() || !Candidate->EquippedPassives.IsEmpty() ||
        !IsValidLoadoutElement(Candidate->SelectedElement) || Candidate->ElementLoadouts.Num() != 5) { return false; }
    for (uint8 Value = uint8(EAscendElement::Wind); Value <= uint8(EAscendElement::Earth); ++Value)
    {
        const EAscendElement Element = static_cast<EAscendElement>(Value);
        const auto* Loadout = Candidate->ElementLoadouts.Find(Element);
        if (!Loadout || !ValidateSlots(Loadout->EquippedSpells, false, Element) || !ValidateSlots(Loadout->EquippedPassives, true, Element)) { return false; }
    }
    if (Candidate->Version == 5)
    {
        if (Candidate->SelectedProfession < EAscendScrollProfession::Saber || Candidate->SelectedProfession > EAscendScrollProfession::Archer ||
            Candidate->OtherProfessionLoadouts.Num() != 2 || Candidate->OtherProfessionLoadouts.Contains(Candidate->SelectedProfession)) { return false; }
        const auto ValidateProfession = [&](EAscendScrollProfession Profession, const TMap<EAscendElement,FAscendElementScrollLoadout>& Elements)
        {
            if (Elements.Num() != 5) { return false; }
            Equipped.Reset();
            for (uint8 Value = uint8(EAscendElement::Wind); Value <= uint8(EAscendElement::Earth); ++Value)
            {
                const auto Element = static_cast<EAscendElement>(Value);
                const auto* Loadout = Elements.Find(Element);
                if (!Loadout || !ValidateSlots(Loadout->EquippedSpells,false,Element) || !ValidateSlots(Loadout->EquippedPassives,true,Element)) { return false; }
                for (const auto* Slots : {&Loadout->EquippedSpells,&Loadout->EquippedPassives})
                    for (FName Id : *Slots)
                        if (const auto* Scroll = Catalog->FindScroll(Id); Scroll && !Scroll->SupportsProfession(Profession)) { return false; }
            }
            return true;
        };
        if (!ValidateProfession(Candidate->SelectedProfession,Candidate->ElementLoadouts)) { return false; }
        for (auto Profession : {EAscendScrollProfession::Saber,EAscendScrollProfession::Fighter,EAscendScrollProfession::Archer})
            if (Profession != Candidate->SelectedProfession)
            {
                const auto* Other = Candidate->OtherProfessionLoadouts.Find(Profession);
                if (!Other || !ValidateProfession(Profession,Other->Elements)) { return false; }
            }
    }
    return true;
}

bool UAscendSpellbookSubsystem::Commit(UAscendSpellbookSaveGame* Candidate, const FText* RewardMessage)
{
    if (bLoadFailed || !ValidateState(Candidate) || Candidate->Version != 5)
    {
        LastError = FText::FromString(TEXT("魔法书配置无效，未修改已保存内容。"));
        return false;
    }
    // Do not unlock or rebind in memory until the permanent write has succeeded.
    if (!UGameplayStatics::SaveGameToSlot(Candidate, SaveSlotName, 0))
    {
        LastError = FText::FromString(TEXT("魔法书保存失败，本次奖励、配置切换或换装未生效，请重试。"));
        return false;
    }
    State = Candidate;
    LastError = FText::GetEmpty();
    if (RewardMessage)
    {
        LastRewardMessage = *RewardMessage;
        if (!RewardMessage->IsEmpty()) { RewardRevision = RewardRevision < MAX_int32 ? RewardRevision + 1 : 1; }
    }
    OnChanged.Broadcast();
    return true;
}

int32 UAscendSpellbookSubsystem::GetScrollRank(FName Id) const
{
    return IsLearned(Id) ? FMath::Max(1,State->ScrollRanks.FindRef(Id)) : 0;
}

bool UAscendSpellbookSubsystem::IsLearned(FName Id) const
{
    return IsReady() && State->LearnedSpells.Contains(Id) && IsProgressionUnlocked(Id);
}

bool UAscendSpellbookSubsystem::IsProgressionUnlocked(FName Id) const
{
    if (!Catalog) { return false; }
    if (UsesLevelDropProgression())
    {
        const auto* Scroll = Catalog->FindScroll(Id);
        return Scroll && (Catalog->IsStarterScroll(Id) ||
            (HasSynchronizedJourney() && State->AcquiredScrolls.Contains(Id))) && (Scroll->RequiredLevel <= GetCharacterLevel() || (HasSynchronizedJourney() && State->bGMScrollLevelsUnlocked));
    }
    if (!Catalog->bUnlockByDungeonCompletions) { return true; }
    const int32 Required = Catalog->GetRequiredCompletions(Id);
    return Required >= 0 && Required <= CompletionProgress;
}

bool UAscendSpellbookSubsystem::ApplyCompletionProgress(int32 CompletedRuns)
{
    if (!IsReady() || CompletedRuns < 0) { return false; }
    const bool bChanged = CompletionProgress != CompletedRuns;
    // Permission reductions must take effect even if the following permanent
    // reward write fails. Raw legacy ownership/loadouts remain recoverable.
    CompletionProgress = CompletedRuns;
    if (UsesLevelDropProgression() || !Catalog->bUnlockByDungeonCompletions)
    {
        if (bChanged) { OnChanged.Broadcast(); }
        return true;
    }
    TArray<FName> Eligible;
    for (const auto& Scroll : Catalog->Scrolls)
    {
        if (Scroll && IsProgressionUnlocked(Scroll->SpellId)) { Eligible.Add(Scroll->SpellId); }
    }
    const auto* PreviousState = State.Get();
    const bool bSaved = LearnScrolls(Eligible);
    // Commit already broadcasts after publishing a successful transaction.
    // A locked/unlocked legacy loadout or failed save still needs a refresh.
    if (bChanged && State.Get() == PreviousState) { OnChanged.Broadcast(); }
    return bSaved;
}

bool UAscendSpellbookSubsystem::UsesLevelDropProgression() const
{
    return Catalog && Catalog->bUnlockByLevelDrops;
}

bool UAscendSpellbookSubsystem::HasSynchronizedJourney() const
{
    return IsReady() && RequestedJourneyId.IsValid() && State->ProgressionJourneyId == RequestedJourneyId &&
        !State->bPendingLegacyProgressionMigration;
}

int64 UAscendSpellbookSubsystem::GetTotalExperience() const
{
    return UsesLevelDropProgression() && HasSynchronizedJourney() ? State->TotalExperience : 0;
}

int32 UAscendSpellbookSubsystem::GetCharacterLevel() const
{
    return UsesLevelDropProgression() && Catalog->ProgressionProfile
        ? Catalog->ProgressionProfile->GetLevelForExperience(GetTotalExperience()) : 1;
}

int64 UAscendSpellbookSubsystem::GetExperienceInLevel() const
{
    if (!UsesLevelDropProgression() || !Catalog->ProgressionProfile || IsAtMaxLevel()) { return 0; }
    return FMath::Max<int64>(0, GetTotalExperience() - Catalog->ProgressionProfile->GetExperienceForLevel(GetCharacterLevel()));
}

int64 UAscendSpellbookSubsystem::GetExperienceToNextLevel() const
{
    return UsesLevelDropProgression() && Catalog->ProgressionProfile
        ? Catalog->ProgressionProfile->GetExperienceToNextLevel(GetCharacterLevel()) : 0;
}

bool UAscendSpellbookSubsystem::IsAtMaxLevel() const
{
    return UsesLevelDropProgression() && Catalog->ProgressionProfile &&
        GetCharacterLevel() >= Catalog->ProgressionProfile->GetLevelForExperience(MAX_int64);
}

float UAscendSpellbookSubsystem::GetExperienceFraction() const
{
    if (IsAtMaxLevel()) { return 1.f; }
    const int64 Required = GetExperienceToNextLevel();
    return Required > 0 ? FMath::Clamp(float(double(GetExperienceInLevel()) / double(Required)), 0.f, 1.f) : 0.f;
}

bool UAscendSpellbookSubsystem::SynchronizeJourney(FGuid JourneyId, int32 LegacyCompletedRuns)
{
    if (!IsReady() || LegacyCompletedRuns < 0) { return false; }
    if (!UsesLevelDropProgression()) { return ApplyCompletionProgress(LegacyCompletedRuns); }
    if (!JourneyId.IsValid() || bSynchronizingJourney || bProcessingCombatRewards || !Catalog->ProgressionProfile ||
        !Catalog->ProgressionProfile->IsValidDefinition())
    { LastError = FText::FromString(TEXT("角色成长进度尚未就绪，请稍后重试。")); return false; }
    TGuardValue<bool> Guard(bSynchronizingJourney, true);
    const bool bAuthorityChanged = RequestedJourneyId != JourneyId || CompletionProgress != LegacyCompletedRuns;
    RequestedJourneyId = JourneyId;
    CompletionProgress = LegacyCompletedRuns;
    if (State->ProgressionJourneyId == JourneyId && !State->bPendingLegacyProgressionMigration)
    {
        if (bAuthorityChanged) { OnChanged.Broadcast(); }
        return true;
    }
    auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
    Candidate->ProgressionJourneyId = JourneyId;
    Candidate->bGMScrollLevelsUnlocked = false;
    Candidate->TotalExperience = 0;
    Candidate->AcquiredScrolls.Reset();
    Candidate->ScrollRanks.Reset(); Candidate->ArcherPassiveSlots.Reset();
    Candidate->ProcessedCombatReceipts.Reset();
    for (FName Id : Catalog->StarterSpells) { Candidate->AcquiredScrolls.AddUnique(Id); }
    if (State->bPendingLegacyProgressionMigration && !State->ProgressionJourneyId.IsValid())
    {
        // Old development books may contain every raw ID. Only ownership backed
        // by the journey's proven legacy completion tier becomes actual ownership.
        int32 MinimumLevel = 1;
        for (FName Id : State->LearnedSpells)
        {
            const int32 RequiredCompletions = Catalog->GetRequiredCompletions(Id);
            if (RequiredCompletions < 0 || RequiredCompletions > LegacyCompletedRuns) { continue; }
            Candidate->AcquiredScrolls.AddUnique(Id);
            if (const auto* Scroll = Catalog->FindScroll(Id)) { MinimumLevel = FMath::Max(MinimumLevel, Scroll->RequiredLevel); }
        }
        Candidate->TotalExperience = Catalog->ProgressionProfile->GetExperienceForLevel(MinimumLevel);
    }
    Candidate->bPendingLegacyProgressionMigration = false;
    const FText EmptyMessage;
    if (!Commit(Candidate, &EmptyMessage))
    {
        // Retain the previous transaction, but stop exposing its old journey's
        // XP and nonstarter skills while authority points at a different journey.
        if (bAuthorityChanged) { OnChanged.Broadcast(); }
        return false;
    }
    // Kills after a requested new journey must survive a failed reset write.
    // Only abandon receipts belonging to the journey that was actually replaced.
    PendingCombatRewards.RemoveAll([&](const auto& Pending) { return Pending.JourneyId != JourneyId; });
    return true;
}

bool UAscendSpellbookSubsystem::QueueCombatReward(FGuid ReceiptId, EAscendProgressionRewardKind Kind, EAscendElement Element)
{
    if (!UsesLevelDropProgression() || !IsReady() || !RequestedJourneyId.IsValid() || bSynchronizingJourney || !ReceiptId.IsValid() ||
        uint8(Kind) > uint8(EAscendProgressionRewardKind::Boss) || !IsValidLoadoutElement(Element) ||
        !Catalog->ProgressionProfile || !Catalog->ProgressionProfile->IsValidDefinition())
    { LastError = FText::FromString(TEXT("击杀奖励来源或角色成长进度无效，未发放奖励。")); return false; }
    if (HasSynchronizedJourney() && State->ProcessedCombatReceipts.Contains(ReceiptId)) { return true; }
    if (PendingCombatRewards.ContainsByPredicate([&](const auto& Pending) { return Pending.ReceiptId == ReceiptId && Pending.JourneyId == RequestedJourneyId; }))
    { return RetryPendingCombatRewards(); }
    if (PendingCombatRewards.Num() >= MaxPendingCombatRewards)
    { LastError = FText::FromString(TEXT("待保存的战斗奖励过多，请先恢复存档写入。")); return false; }
    FPendingCombatReward Pending;
    Pending.ReceiptId = ReceiptId; Pending.JourneyId = RequestedJourneyId; Pending.Kind = Kind; Pending.Element = Element;
    Pending.bRequiresPickup = WorldScrolls.Contains(ReceiptId);
    FRandomStream Random(int32(HashCombine(GetTypeHash(ReceiptId), GetTypeHash(RequestedJourneyId))));
    Pending.ChanceRoll = Random.FRand(); Pending.SelectionRoll = Random.FRand();
    PendingCombatRewards.Add(Pending);
    return RetryPendingCombatRewards();
}

bool UAscendSpellbookSubsystem::RetryPendingCombatRewards()
{
    RefreshWorldScrolls();
    if (PendingCombatRewards.IsEmpty()) { return true; }
    if (!UsesLevelDropProgression() || !HasSynchronizedJourney() || bProcessingCombatRewards || bSynchronizingJourney ||
        !Catalog->ProgressionProfile || !Catalog->ProgressionProfile->IsValidDefinition()) { return false; }
    TGuardValue<bool> Guard(bProcessingCombatRewards, true);
    const auto* Profile = Catalog->ProgressionProfile.Get();
    const int64 ExperienceCap = Profile->GetExperienceForLevel(Profile->GetLevelForExperience(MAX_int64));
    while (!PendingCombatRewards.IsEmpty())
    {
        auto& Pending = PendingCombatRewards[0];
        if (Pending.JourneyId != State->ProgressionJourneyId)
        { LastError = FText::FromString(TEXT("战斗奖励属于另一段旅程，未发放。")); return false; }
        if (State->ProcessedCombatReceipts.Contains(Pending.ReceiptId)) { PendingCombatRewards.RemoveAt(0); continue; }
        if (!Pending.bPrepared)
        {
            Pending.Experience = FMath::Min(Profile->GetRewardExperience(Pending.Kind), FMath::Max<int64>(0, ExperienceCap - State->TotalExperience));
            const int32 NewLevel = Profile->GetLevelForExperience(State->TotalExperience + Pending.Experience);
            TArray<UAscendMagicScrollDefinition*> Eligible;
            double TotalWeight = 0.;
            for (const auto& Scroll : Catalog->Scrolls)
            {
                if (Scroll && Scroll->RequiredLevel <= NewLevel &&
                    !Catalog->IsStarterScroll(Scroll->SpellId) && (!State->AcquiredScrolls.Contains(Scroll->SpellId) || FMath::Max(1,State->ScrollRanks.FindRef(Scroll->SpellId)) < Scroll->MaxRank) &&
                    ![&]() { for (const auto& Entry : WorldScrolls) if (Entry.Value.ScrollId==Scroll->SpellId && Entry.Value.JourneyId==RequestedJourneyId) return true; return false; }() &&
                    FMath::IsFinite(Scroll->DropWeight) && Scroll->DropWeight > 0.f)
                { Eligible.Add(Scroll); TotalWeight += Scroll->DropWeight; }
            }
            if (!Eligible.IsEmpty() && Pending.ChanceRoll < Profile->GetDropChance(Pending.Kind))
            {
                double Choice = double(Pending.SelectionRoll) * TotalWeight;
                Pending.ScrollId = Eligible.Last()->SpellId;
                for (const auto* Scroll : Eligible)
                {
                    if (Choice < Scroll->DropWeight) { Pending.ScrollId = Scroll->SpellId; break; }
                    Choice -= Scroll->DropWeight;
                }
            }
            Pending.bPrepared = true;
        }
        // Copy before broadcasting Commit: observers may enqueue another reward.
        const FPendingCombatReward Reward = Pending;
        auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
        Candidate->TotalExperience += Reward.Experience;
        if (!Reward.ScrollId.IsNone() && !Reward.bRequiresPickup)
        {
            Candidate->Acquire(Reward.ScrollId,Catalog->FindScroll(Reward.ScrollId)->MaxRank);
        }
        Candidate->ProcessedCombatReceipts.Add(Reward.ReceiptId);
        if (Candidate->ProcessedCombatReceipts.Num() > MaxCombatReceipts)
        { Candidate->ProcessedCombatReceipts.RemoveAt(0, Candidate->ProcessedCombatReceipts.Num() - MaxCombatReceipts, EAllowShrinking::No); }
        const int32 OldLevel = Profile->GetLevelForExperience(State->TotalExperience);
        const int32 NewLevel = Profile->GetLevelForExperience(Candidate->TotalExperience);
        FString Message = FString::Printf(TEXT("经验 +%lld"), static_cast<long long>(Reward.Experience));
        if (NewLevel > OldLevel) { Message += FString::Printf(TEXT(" · 升至 %d 级"), NewLevel); }
        if (const auto* Scroll = Catalog->FindScroll(Reward.ScrollId))
        { Message += (Reward.bRequiresPickup ? TEXT(" · 掉落卷轴，靠近按 A 拾取「") : TEXT(" · 获得卷轴「")) + Scroll->DisplayName.ToString() + TEXT("」"); }
        const FText RewardMessage = FText::FromString(Message);
        if (!Commit(Candidate, &RewardMessage)) { return false; }
        if (auto* Ground = WorldScrolls.Find(Reward.ReceiptId))
        {
            Ground->ScrollId = Reward.ScrollId;
            if (Reward.ScrollId.IsNone()) WorldScrolls.Remove(Reward.ReceiptId);
        }
        PendingCombatRewards.RemoveAt(0);
        RefreshWorldScrolls();
    }
    return true;
}

bool UAscendSpellbookSubsystem::QueueWorldCombatReward(FGuid ReceiptId, EAscendProgressionRewardKind Kind,
    EAscendElement Element, UWorld* World, FVector Location)
{
    if (!IsValid(World) || !World->IsInitialized() || World->bIsTearingDown || World->GetNetMode()!=NM_Standalone || Location.ContainsNaN()) return false;
    if (!WorldScrolls.Contains(ReceiptId) && !(IsReady() && State->ProcessedCombatReceipts.Contains(ReceiptId)))
    {
        FWorldScroll Drop; Drop.World=World; Drop.Location=Location; Drop.JourneyId=RequestedJourneyId;
        WorldScrolls.Add(ReceiptId,Drop);
    }
    return QueueCombatReward(ReceiptId,Kind,Element);
}

void UAscendSpellbookSubsystem::RefreshWorldScrolls()
{
    for (auto It=WorldScrolls.CreateIterator(); It; ++It)
    {
        auto& Drop=It.Value();
        if (!Drop.World.IsValid() || !Drop.World->IsInitialized() || Drop.World->bIsTearingDown || Drop.JourneyId!=RequestedJourneyId)
        { if (Drop.Actor.IsValid()) Drop.Actor->Destroy(); It.RemoveCurrent(); continue; }
        if (Drop.ScrollId.IsNone() || Drop.Actor.IsValid()) continue;
        auto* Scroll=Catalog ? Catalog->FindScroll(Drop.ScrollId) : nullptr;
        if (!Scroll) continue;
        FHitResult Hit; FVector Position=Drop.Location;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(DroppedScrollGround),false);
        // Start just below the victim's capsule; pawns must not become the loot's ground.
        if (Drop.World->LineTraceSingleByObjectType(Hit,Position+FVector(0,0,80),Position-FVector(0,0,1500),
            FCollisionObjectQueryParams(ECC_WorldStatic),Query)) Position=Hit.ImpactPoint+FVector(0,0,12);
        FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Actor=Drop.World->SpawnActor<AAscendDroppedScroll>(Position,FRotator::ZeroRotator,Params);
        if (Actor) { Actor->InitializeScroll(this,Scroll); Drop.Actor=Actor; }
    }
}

bool UAscendSpellbookSubsystem::CollectWorldScroll(AAscendDroppedScroll* Pickup)
{
    if (!IsValid(Pickup) || !HasSynchronizedJourney() || bProcessingCombatRewards || bSynchronizingJourney) return false;
    TGuardValue<bool> Guard(bProcessingCombatRewards,true);
    FGuid Receipt;
    for (const auto& Entry : WorldScrolls) if (Entry.Value.Actor.Get()==Pickup) { Receipt=Entry.Key; break; }
    const auto* Drop=WorldScrolls.Find(Receipt);
    const auto* Scroll=Drop && Catalog ? Catalog->FindScroll(Drop->ScrollId) : nullptr;
    if (!Drop || Drop->JourneyId!=RequestedJourneyId || !Scroll || Scroll->RequiredLevel>GetCharacterLevel()) return false;
    auto* Candidate=DuplicateObject<UAscendSpellbookSaveGame>(State,this);
    Candidate->Acquire(Scroll->SpellId,Scroll->MaxRank);
    const FText Message=FText::FromString(TEXT("拾取并学会卷轴「")+Scroll->DisplayName.ToString()+TEXT("」"));
    if (!Commit(Candidate,&Message)) return false;
    WorldScrolls.Remove(Receipt); Pickup->Destroy(); return true;
}

TArray<UAscendMagicScrollDefinition*> UAscendSpellbookSubsystem::GetLearnedScrolls() const
{
    TArray<UAscendMagicScrollDefinition*> Result;
    if (IsReady())
    {
        // Catalog order is stable across saving, learning and changing the loadout.
        for (UAscendMagicScrollDefinition* Scroll : Catalog->Scrolls) { if (Scroll && IsLearned(Scroll->SpellId)) { Result.Add(Scroll); } }
    }
    return Result;
}

UAscendMagicScrollDefinition* UAscendSpellbookSubsystem::GetScrollForSlot(int32 Slot) const
{
    const auto* Loadout = GetSelectedLoadout();
    if (!Loadout || Slot < 1 || Slot > 3) { return nullptr; }
    const FName Id = Loadout->EquippedSpells[Slot - 1];
    return IsLearned(Id) ? Catalog->FindScroll(Id) : nullptr;
}

EAscendElement UAscendSpellbookSubsystem::GetSelectedLoadoutElement() const
{
    return IsReady() ? State->SelectedElement : EAscendElement::None;
}

const FAscendElementScrollLoadout* UAscendSpellbookSubsystem::GetSelectedLoadout() const
{
    return IsReady() ? State->ElementLoadouts.Find(State->SelectedElement) : nullptr;
}

bool UAscendSpellbookSubsystem::LearnScroll(FName Id)
{
    return LearnScrolls({Id});
}

bool UAscendSpellbookSubsystem::LearnScrolls(const TArray<FName>& Ids)
{
    if (!IsReady()) { return false; }
    bool bHasNewScroll = false;
    for (FName Id : Ids)
    {
        if (!Catalog->FindScroll(Id)) { LastError = FText::FromString(TEXT("卷轴不在当前魔法目录中。")); return false; }
        if (UsesLevelDropProgression() && !Catalog->IsStarterScroll(Id))
        { LastError = FText::FromString(TEXT("达到所需等级后，击败敌人掉落并获得卷轴才能学会。")); return false; }
        if (!IsProgressionUnlocked(Id)) { LastError = FText::FromString(TEXT("尚未达到此卷轴所需的地下城通关次数。")); return false; }
        bHasNewScroll |= !State->LearnedSpells.Contains(Id);
    }
    if (!bHasNewScroll) { LastError = FText::GetEmpty(); return true; }
    auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
    for (FName Id : Ids) { Candidate->LearnedSpells.AddUnique(Id); }
    return Commit(Candidate);
}

bool UAscendSpellbookSubsystem::EquipScroll(int32 Slot, FName Id)
{
    return EquipInGroup(Slot, Id, false);
}

bool UAscendSpellbookSubsystem::EquipPassiveScroll(int32 Slot, FName Id)
{
    return EquipInGroup(Slot, Id, true);
}

bool UAscendSpellbookSubsystem::ClearIncompatibleSlots(EAscendElement Element)
{
    return SelectElementLoadout(Element);
}

bool UAscendSpellbookSubsystem::SelectElementLoadout(EAscendElement Element)
{
    return SelectCharacterLoadout(Element, GetSelectedProfession());
}

EAscendScrollProfession UAscendSpellbookSubsystem::GetSelectedProfession() const
{
    return IsReady() ? State->SelectedProfession : EAscendScrollProfession::Saber;
}

bool UAscendSpellbookSubsystem::SelectCharacterLoadout(EAscendElement Element, EAscendScrollProfession Profession)
{
    if (!IsReady()) { return false; }
    if (!IsValidLoadoutElement(Element) || Profession < EAscendScrollProfession::Saber || Profession > EAscendScrollProfession::Archer)
    {
        LastError = FText::FromString(TEXT("角色元素无效，未修改卷轴装备。"));
        return false;
    }
    if (State->SelectedElement == Element && State->SelectedProfession == Profession) { LastError = FText::GetEmpty(); return true; }
    auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
    if (Candidate->SelectedProfession != Profession)
    {
        FAscendProfessionScrollLoadout Previous; Previous.Elements = Candidate->ElementLoadouts;
        Candidate->ElementLoadouts = Candidate->OtherProfessionLoadouts.FindChecked(Profession).Elements;
        Candidate->OtherProfessionLoadouts.Remove(Profession);
        Candidate->OtherProfessionLoadouts.Add(Candidate->SelectedProfession, MoveTemp(Previous));
        Candidate->SelectedProfession = Profession;
    }
    Candidate->SelectedElement = Element;
    return Commit(Candidate);
}

UAscendMagicScrollDefinition* UAscendSpellbookSubsystem::GetPassiveScrollForSlot(int32 Slot) const
{
    const auto* Loadout = GetSelectedLoadout();
    if (!Loadout || Slot < 1 || Slot > 3) { return nullptr; }
    const FName Shared = State->SelectedProfession == EAscendScrollProfession::Archer ? State->ArcherPassiveSlots.FindRef(Slot) : NAME_None;
    const FName Id = Shared.IsNone() ? Loadout->EquippedPassives[Slot - 1] : Shared;
    return IsLearned(Id) ? Catalog->FindScroll(Id) : nullptr;
}

TArray<UAscendMagicScrollDefinition*> UAscendSpellbookSubsystem::GetEquippedPassiveScrolls() const
{
    TArray<UAscendMagicScrollDefinition*> Result;
    for (int32 Slot = 1; Slot <= 3; ++Slot) { if (auto* Scroll = GetPassiveScrollForSlot(Slot)) { Result.Add(Scroll); } }
    return Result;
}

bool UAscendSpellbookSubsystem::EquipInGroup(int32 Slot, FName Id, bool bPassive)
{
    const auto* Scroll = Catalog ? Catalog->FindScroll(Id) : nullptr;
    const auto* Loadout = GetSelectedLoadout();
    if (!Loadout || Slot < 1 || Slot > 3 || (!Id.IsNone() &&
        (!IsLearned(Id) || !Scroll || Scroll->IsPassive() != bPassive || !Scroll->SupportsElement(State->SelectedElement) || !Scroll->SupportsProfession(State->SelectedProfession))))
    {
        if (IsReady()) { LastError = FText::FromString(TEXT("请选择角色元素及有效槽位，并装备已学会的同元素卷轴。")); }
        return false;
    }
    const int32 Target = Slot - 1;
    const auto& Existing = bPassive ? Loadout->EquippedPassives : Loadout->EquippedSpells;
    const bool bSharedSlot = bPassive && State->SelectedProfession == EAscendScrollProfession::Archer && State->ArcherPassiveSlots.Contains(Slot);
    const FName EffectiveId = bSharedSlot ? State->ArcherPassiveSlots.FindRef(Slot) : Existing[Target];
    if (EffectiveId == Id) { LastError = FText::GetEmpty(); return true; }
    auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
    if (bPassive && Candidate->SelectedProfession == EAscendScrollProfession::Archer)
    {
        Candidate->ArcherPassiveSlots.Remove(Slot);
        if (Scroll && Scroll->bArrowMechanic)
        {
            if (const int32* Previous = Candidate->ArcherPassiveSlots.FindKey(Id))
            {
                const int32 OldSlot = *Previous;
                Candidate->ArcherPassiveSlots.Remove(OldSlot);
            }
            Candidate->ArcherPassiveSlots.Add(Slot,Id);
            return Commit(Candidate);
        }
    }
    auto& CandidateLoadout = Candidate->ElementLoadouts.FindChecked(Candidate->SelectedElement);
    auto& Slots = bPassive ? CandidateLoadout.EquippedPassives : CandidateLoadout.EquippedSpells;
    const int32 Source = Id.IsNone() ? INDEX_NONE : Slots.IndexOfByKey(Id);
    // Equipping a spell already in another slot swaps the occupants atomically.
    if (Source != INDEX_NONE) { Slots[Source] = Slots[Target]; }
    Slots[Target] = Id;
    return Commit(Candidate);
}

#if !UE_BUILD_SHIPPING
bool UAscendSpellbookSubsystem::GMAddXP(int64 Amount)
{
    if (Amount <= 0 || !UsesLevelDropProgression() || !HasSynchronizedJourney() || bSynchronizingJourney || bProcessingCombatRewards)
    {
        LastError = FText::FromString(TEXT("请在角色成长就绪后输入正整数经验值。"));
        return false;
    }
    const auto* Profile = Catalog->ProgressionProfile.Get();
    const int64 Cap = Profile->GetExperienceForLevel(Profile->MaxLevel);
    auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
    Candidate->TotalExperience += FMath::Clamp<int64>(Cap - Candidate->TotalExperience, 0, Amount);
    const FText Message = FText::FromString(FString::Printf(TEXT("GM 经验 +%lld"), Candidate->TotalExperience - State->TotalExperience));
    return Commit(Candidate, &Message);
}

bool UAscendSpellbookSubsystem::GMResetProgression()
{
    if (!UsesLevelDropProgression() || !HasSynchronizedJourney() || bSynchronizingJourney || bProcessingCombatRewards || !PendingCombatRewards.IsEmpty())
    {
        LastError = FText::FromString(TEXT("请在角色成长就绪且战斗奖励结算后重试。"));
        return false;
    }
    auto* Fresh = CreateStarterState();
    if (Fresh->SelectedProfession != State->SelectedProfession)
    {
        auto Selected = Fresh->OtherProfessionLoadouts.FindAndRemoveChecked(State->SelectedProfession);
        Fresh->OtherProfessionLoadouts.Add(Fresh->SelectedProfession).Elements = MoveTemp(Fresh->ElementLoadouts);
        Fresh->ElementLoadouts = MoveTemp(Selected.Elements);
        Fresh->SelectedProfession = State->SelectedProfession;
    }
    Fresh->SelectedElement = State->SelectedElement;
    Fresh->ProgressionJourneyId = State->ProgressionJourneyId;
    Fresh->ProcessedCombatReceipts = State->ProcessedCombatReceipts;
    const FText Message = FText::FromString(TEXT("GM 已重置等级、经验和卷轴"));
    return Commit(Fresh, &Message);
}

bool UAscendSpellbookSubsystem::GMUnlockScrolls()
{
    if (!UsesLevelDropProgression() || !HasSynchronizedJourney() || bSynchronizingJourney || bProcessingCombatRewards)
    {
        LastError = FText::FromString(TEXT("请在角色成长和旅程存档就绪后重试。"));
        return false;
    }
    auto* Candidate = DuplicateObject<UAscendSpellbookSaveGame>(State, this);
    Candidate->bGMScrollLevelsUnlocked = true;
    for (const auto& Scroll : Catalog->Scrolls)
    {
        Candidate->Acquire(Scroll->SpellId, Scroll->MaxRank);
        if (Scroll->MaxRank > 1) { Candidate->ScrollRanks.Add(Scroll->SpellId, Scroll->MaxRank); }
    }
    const FText Message = FText::FromString(FString::Printf(TEXT("GM 已解锁 %d 张满级卷轴"), Catalog->Scrolls.Num()));
    return Commit(Candidate, &Message);
}

void UAscendSpellbookSubsystem::GMSetNoCooldown(bool bEnable)
{
    if (bEnable)
    {
        ReadyTimes.Reset();
        GlobalReadyTime = 0.;
    }
    bGMNoCooldown = bEnable;
}
#endif

float UAscendSpellbookSubsystem::GetCooldownRemaining(FName Id) const
{
    const double* Ready = ReadyTimes.Find(Id);
    return Ready ? static_cast<float>(FMath::Max(0., *Ready - GetSessionSeconds())) : 0.f;
}

float UAscendSpellbookSubsystem::GetGlobalCooldownRemaining() const
{
    return static_cast<float>(FMath::Max(0., GlobalReadyTime - GetSessionSeconds()));
}

void UAscendSpellbookSubsystem::CommitCast(const UAscendMagicScrollDefinition* Scroll)
{
    if (!IsReady() || !Scroll || Scroll->IsPassive() || !IsLearned(Scroll->SpellId) || !Scroll->IsValidDefinition()) { return; }
#if !UE_BUILD_SHIPPING
    if (bGMNoCooldown) { return; }
#endif
    const double Now = GetSessionSeconds();
    ReadyTimes.FindOrAdd(Scroll->SpellId) = Now + Scroll->CooldownSeconds;
    GlobalReadyTime = Now + Scroll->GlobalCooldownSeconds;
}

double UAscendSpellbookSubsystem::GetSessionSeconds() const
{
    // World game time stops in the spellbook/pause menu. Rebase on travel without
    // clearing remaining cooldowns or counting map loading as free recovery.
    UWorld* World = GetWorld();
    if (!World) { return SessionSeconds; }
    const double Now = World->GetTimeSeconds();
    if (ClockWorld.Get() == World) { SessionSeconds += FMath::Max(0., Now - LastWorldSeconds); }
    ClockWorld = World;
    LastWorldSeconds = Now;
    return SessionSeconds;
}
