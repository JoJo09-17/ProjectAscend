#include "World/Journey/AscendJourneySubsystem.h"
#include "World/Journey/AscendJourneySaveGame.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
bool ValidProfession(FName Id)
{
    return Id == TEXT("Saber") || Id == TEXT("Fighter") || Id == TEXT("Archer");
}
bool ValidIds(const TSet<FName>& Ids)
{
    if(Ids.Num()>2048) return false;
    for(FName Id:Ids) if(Id.IsNone() || Id.ToString().Len()>128) return false;
    return true;
}
bool ValidSlot(const FString& Name)
{
    if(Name.IsEmpty() || Name.Len()>100) return false;
    for(TCHAR C:Name) if(!FChar::IsAlnum(C) && C!=TEXT('_') && C!=TEXT('-')) return false;
    return true;
}
}

void UAscendJourneySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    // Native subsystem construction can restore its inline default after a
    // configured CDO value. Copy explicitly before any caller loads a journey.
    SaveSlotName=GetDefault<UAscendJourneySubsystem>()->SaveSlotName;
}

bool UAscendJourneySubsystem::Fail(const FString& Message)
{
    LastError=FText::FromString(Message);
    UE_LOG(LogTemp,Warning,TEXT("[Journey] %s"),*Message);
    return false;
}

bool UAscendJourneySubsystem::HasDiskSave() const
{
    return ValidSlot(SaveSlotName) && UGameplayStatics::DoesSaveGameExist(SaveSlotName,0);
}

bool UAscendJourneySubsystem::IsReady() const
{
    return State && Definition && !bLoadFailed && LoadedSlotName==SaveSlotName;
}

bool UAscendJourneySubsystem::LoadOrCreate(UAscendJourneyDefinition* InDefinition)
{
    if(IsReady() && Definition==InDefinition) return true;
    State=nullptr;Definition=InDefinition;bDungeonActive=bArrivalPending=bDungeonVictoryRecorded=false;
    DungeonContext=FAscendJourneyDungeonContext();PendingArrival=FAscendJourneyArrival();
    FText Error;
    if(!Definition || !Definition->Validate(Error) || !ValidSlot(SaveSlotName))
    {
        bLoadFailed=true;
        return Fail(Error.IsEmpty() ? TEXT("旅程定义或存档槽无效，未改动已有存档。"):Error.ToString());
    }
    if(!HasDiskSave()) return NewJourney(Definition);
    auto* Loaded=Cast<UAscendJourneySaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName,0));
    if(!ValidateState(Loaded,Error))
    {
        bLoadFailed=true;
        return Fail(TEXT("读取旅程失败，已有存档保持不变。只有明确选择新旅程才能覆盖。 ")+Error.ToString());
    }
    if(Loaded->SaveVersion<UAscendJourneySaveGame::CurrentVersion)
    {
        // Legacy saves know unique first clears, not replay totals. Credit only proven victories.
        auto* Migrated=DuplicateObject<UAscendJourneySaveGame>(Loaded,this);
        Migrated->SaveVersion=UAscendJourneySaveGame::CurrentVersion;
        if(Loaded->SaveVersion==1) { Migrated->CompletedDungeonRuns=Migrated->ClearedDungeonIds.Num(); }
        Migrated->ProgressionId=FGuid::NewGuid();
        bLoadFailed=false;
        if(!Commit(Migrated)) return false;
    }
    else { State=Loaded;LoadedSlotName=SaveSlotName;bLoadFailed=false;LastError=FText::GetEmpty(); }
    QueueCampArrival();OnProgressChanged.Broadcast();return true;
}

bool UAscendJourneySubsystem::NewJourney(UAscendJourneyDefinition* InDefinition)
{
    FText Error;
    if(!InDefinition || !InDefinition->Validate(Error) || !ValidSlot(SaveSlotName))
        return Fail(Error.IsEmpty() ? TEXT("无法创建旅程：定义或存档槽无效。"):Error.ToString());
    const auto PreviousDefinition=Definition;
    Definition=InDefinition;
    auto* Fresh=NewObject<UAscendJourneySaveGame>(this);
    Fresh->SaveVersion=UAscendJourneySaveGame::CurrentVersion;
    Fresh->ProgressionId=FGuid::NewGuid();
    Fresh->ChapterId=Definition->ChapterId;Fresh->ActiveCampId=Definition->DefaultCampId;
    Fresh->ActivatedCampIds.Add(Fresh->ActiveCampId);
    if(!Commit(Fresh,true)) {Definition=PreviousDefinition;return false;}
    bDungeonActive=bArrivalPending=bDungeonVictoryRecorded=false;DungeonContext=FAscendJourneyDungeonContext();PendingArrival=FAscendJourneyArrival();
    return QueueCampArrival();
}

bool UAscendJourneySubsystem::ValidateState(const UAscendJourneySaveGame* Candidate,FText& OutError) const
{
    auto Error=[&OutError](const TCHAR* Text){OutError=FText::FromString(Text);return false;};
    if(!Candidate) return Error(TEXT("文件无法读取或不是旅程存档。"));
    if(Candidate->SaveVersion<1 || Candidate->SaveVersion>UAscendJourneySaveGame::CurrentVersion) return Error(TEXT("存档版本不受支持。"));
    if(Candidate->SaveVersion>=3 && !Candidate->ProgressionId.IsValid()) return Error(TEXT("角色成长档案标识无效。"));
    if(Candidate->CompletedDungeonRuns<0 || Candidate->CompletedDungeonRuns>1000000 ||
        (Candidate->SaveVersion>=2 && Candidate->CompletedDungeonRuns<Candidate->ClearedDungeonIds.Num()))
        return Error(TEXT("通关次数记录无效。"));
    if(!Definition || Candidate->ChapterId!=Definition->ChapterId || !ValidProfession(Candidate->ProfessionId) ||
        uint8(Candidate->Element)<uint8(EAscendElement::Wind) || uint8(Candidate->Element)>uint8(EAscendElement::Earth) || Candidate->Revision<0)
        return Error(TEXT("章节、职业或元素记录无效。"));
    const auto* Camp=Definition->GetPoint(Candidate->ActiveCampId);
    if(!Camp || Camp->Kind!=EAscendJourneyPointKind::Camp || !Candidate->ActivatedCampIds.Contains(Candidate->ActiveCampId))
        return Error(TEXT("已激活营地记录无效。"));
    if(!ValidIds(Candidate->ActivatedCampIds) || !ValidIds(Candidate->CompletedRepairIds) || !ValidIds(Candidate->ClearedDungeonIds) ||
        !ValidIds(Candidate->CompletedChapterIds) || !ValidIds(Candidate->UnlockedDescentIds)) return Error(TEXT("永久进度标识无效。"));
    OutError=FText::GetEmpty();return true;
}

UAscendJourneySaveGame* UAscendJourneySubsystem::CopyState() const
{
    return State ? DuplicateObject<UAscendJourneySaveGame>(State,const_cast<UAscendJourneySubsystem*>(this)):nullptr;
}

bool UAscendJourneySubsystem::Commit(UAscendJourneySaveGame* Candidate,bool bExplicitNew)
{
    if(bLoadFailed && !bExplicitNew) return Fail(TEXT("读取失败后已禁止自动写入，请明确选择新旅程或保留文件排查。"));
    FText Error;
    if(!ValidSlot(SaveSlotName) || !ValidateState(Candidate,Error) || Candidate->SaveVersion!=UAscendJourneySaveGame::CurrentVersion) return Fail(Error.IsEmpty() ? TEXT("存档槽或版本无效，未写入旅程。"):Error.ToString());
    Candidate->Revision=Candidate->Revision<MAX_int32 ? Candidate->Revision+1:MAX_int32;
    Candidate->SavedAtUtc=FDateTime::UtcNow();
    if(!UGameplayStatics::SaveGameToSlot(Candidate,SaveSlotName,0)) return Fail(TEXT("写入旅程存档失败，进度未提交。请检查存储空间与写入权限。"));
    State=Candidate;LoadedSlotName=SaveSlotName;bLoadFailed=false;LastError=FText::GetEmpty();OnProgressChanged.Broadcast();return true;
}

bool UAscendJourneySubsystem::Save()
{
    if(!IsReady()) return Fail(TEXT("旅程尚未成功读取，不能保存。"));
    return Commit(CopyState());
}

FName UAscendJourneySubsystem::GetActiveCampId() const {return State ? State->ActiveCampId:NAME_None;}
FName UAscendJourneySubsystem::GetProfessionId() const {return State ? State->ProfessionId:FName(TEXT("Saber"));}
EAscendElement UAscendJourneySubsystem::GetElement() const {return State ? State->Element:EAscendElement::Wind;}
int32 UAscendJourneySubsystem::GetCompletedDungeonRuns() const {return IsReady() ? State->CompletedDungeonRuns:0;}
FGuid UAscendJourneySubsystem::GetProgressionId() const {return IsReady() ? State->ProgressionId:FGuid();}

void UAscendJourneySubsystem::UpdateChapterUnlock(UAscendJourneySaveGame& Candidate) const
{
    bool Complete=Candidate.CompletedChapterIds.Contains(Definition->ChapterId);
    if(!Complete)
    {
        Complete=true;
        for(FName Id:Definition->RequiredRepairIds) if(!Candidate.CompletedRepairIds.Contains(Id)) Complete=false;
        for(FName Id:Definition->RequiredDungeonIds) if(!Candidate.ClearedDungeonIds.Contains(Id)) Complete=false;
    }
    if(Complete)
    {
        Candidate.CompletedChapterIds.Add(Definition->ChapterId);
        for(const auto& Point:Definition->Points) if(Point.Kind==EAscendJourneyPointKind::Descent) Candidate.UnlockedDescentIds.Add(Point.PointId);
    }
}

bool UAscendJourneySubsystem::ActivateCamp(FName CampId)
{
    const auto* Camp=Definition ? Definition->GetPoint(CampId):nullptr;
    if(!IsReady() || !Camp || Camp->Kind!=EAscendJourneyPointKind::Camp || bDungeonActive) return Fail(TEXT("当前不能激活此营地。"));
    if(State->ActiveCampId==CampId && State->ActivatedCampIds.Contains(CampId)) return true;
    auto* Candidate=CopyState();Candidate->ActiveCampId=CampId;Candidate->ActivatedCampIds.Add(CampId);return Commit(Candidate);
}

bool UAscendJourneySubsystem::CompleteRepair(FName RepairId)
{
    const auto* Point=Definition ? Definition->GetPoint(RepairId):nullptr;
    if(!IsReady() || !Point || Point->Kind!=EAscendJourneyPointKind::Repair || bDungeonActive) return Fail(TEXT("当前修复点无效。"));
    if(State->CompletedRepairIds.Contains(RepairId)) return true;
    auto* Candidate=CopyState();Candidate->CompletedRepairIds.Add(RepairId);UpdateChapterUnlock(*Candidate);return Commit(Candidate);
}

bool UAscendJourneySubsystem::HasFlag(FName Id) const
{
    return IsReady() && !Id.IsNone() && (State->ActivatedCampIds.Contains(Id) || State->CompletedRepairIds.Contains(Id) ||
        State->ClearedDungeonIds.Contains(Id) || State->CompletedChapterIds.Contains(Id) || State->UnlockedDescentIds.Contains(Id));
}

bool UAscendJourneySubsystem::CanDescend() const
{
    if(!IsReady()) return false;
    if(State->CompletedChapterIds.Contains(Definition->ChapterId)) return true;
    for(FName Id:Definition->RequiredRepairIds) if(!State->CompletedRepairIds.Contains(Id)) return false;
    for(FName Id:Definition->RequiredDungeonIds) if(!State->ClearedDungeonIds.Contains(Id)) return false;
    return true;
}

bool UAscendJourneySubsystem::SelectProfession(FName Id, EAscendElement Element)
{
    if (!IsReady() || bDungeonActive || !ValidProfession(Id)) { return Fail(TEXT("当前无法切换角色。")); }
    auto* Candidate = CopyState();
    Candidate->ProfessionId = Id;
    Candidate->Element = Element == EAscendElement::None ? State->Element : Element;
    return Commit(Candidate);
}

bool UAscendJourneySubsystem::SavePlayerChoice(AActor* Player)
{
    const auto* Hero=Cast<AAscendCharacterBase>(Player);
    if(!IsReady() || !Hero || !Hero->MeleeCombat || !Hero->MeleeCombat->Profile || !Hero->Elements ||
        StaticEnum<EAscendCombatProfileStyle>()->GetNameStringByValue(int64(Hero->MeleeCombat->Profile->CombatStyle))!=State->ProfessionId.ToString()) return Fail(TEXT("当前玩家与旅程所选职业不符。"));
    auto* Candidate=CopyState();Candidate->Element=Hero->Elements->GetElement();
    if(Candidate->Element==EAscendElement::None) Candidate->Element=EAscendElement::Wind;
    return Commit(Candidate);
}

bool UAscendJourneySubsystem::RestorePlayerChoice(AActor* Player)
{
    auto* Hero=Cast<AAscendCharacterBase>(Player);
    if(!IsReady() || !Hero || Hero->IsDead() || !Hero->MeleeCombat || !Hero->MeleeCombat->Profile || !Hero->Elements ||
        StaticEnum<EAscendCombatProfileStyle>()->GetNameStringByValue(int64(Hero->MeleeCombat->Profile->CombatStyle))!=State->ProfessionId.ToString()) return Fail(TEXT("玩家配置尚未就绪，无法恢复旅程元素。"));
    if(!Hero->Elements->SetElement(State->Element)) return Fail(TEXT("玩家动作或能力系统尚未就绪，暂不能恢复元素。"));
    Hero->Elements->SaveForLevelTravel();LastError=FText::GetEmpty();return true;
}

bool UAscendJourneySubsystem::BeginDungeon(FName DungeonId,FName EntrancePointId)
{
    const auto* Dungeon=Definition ? Definition->GetDungeon(DungeonId):nullptr;
    if(!IsReady() || bDungeonActive || !Dungeon || Dungeon->EntrancePointId!=EntrancePointId) return Fail(TEXT("遗迹入口或旅程上下文无效。"));
    if(!Save()) return false;
    DungeonContext.ChapterId=Definition->ChapterId;DungeonContext.DungeonId=DungeonId;DungeonContext.EntrancePointId=EntrancePointId;
    DungeonContext.CampId=State->ActiveCampId;DungeonContext.WorldMap=Definition->WorldMap;DungeonContext.DungeonMap=Dungeon->Map;
    bDungeonActive=true;bDungeonVictoryRecorded=false;bArrivalPending=false;PendingArrival=FAscendJourneyArrival();return true;
}

bool UAscendJourneySubsystem::IsDungeonContextForMap(FName MapPackage) const
{
    return bDungeonActive && !MapPackage.IsNone() && DungeonContext.DungeonMap.ToSoftObjectPath().GetLongPackageName()==MapPackage.ToString();
}

bool UAscendJourneySubsystem::RecordDungeonVictory(FName DungeonId)
{
    if(!IsReady() || !bDungeonActive || DungeonContext.DungeonId!=DungeonId || DungeonContext.ChapterId!=Definition->ChapterId)
        return Fail(TEXT("没有匹配的新旅程遗迹上下文，未记录首通。"));
    if(bDungeonVictoryRecorded) return true;
    auto* Candidate=CopyState();Candidate->ClearedDungeonIds.Add(DungeonId);
    Candidate->CompletedDungeonRuns=FMath::Min(Candidate->CompletedDungeonRuns+1,1000000);
    UpdateChapterUnlock(*Candidate);
    if(!Commit(Candidate)) return false;
    bDungeonVictoryRecorded=true;
    return true;
}

bool UAscendJourneySubsystem::EndDungeon(EAscendJourneyReturnTarget Target)
{
    if(!IsReady() || !bDungeonActive || uint8(Target)>uint8(EAscendJourneyReturnTarget::Camp)) return Fail(TEXT("没有可结束的旅程遗迹。"));
    const FName PointId=Target==EAscendJourneyReturnTarget::Camp ? State->ActiveCampId:DungeonContext.EntrancePointId;
    if(!QueueWorldArrival(PointId)) return false;
    bDungeonActive=bDungeonVictoryRecorded=false;DungeonContext=FAscendJourneyDungeonContext();return true;
}

bool UAscendJourneySubsystem::QueueWorldArrival(FName PointId)
{
    if(!IsReady() || !Definition->GetPoint(PointId)) return Fail(TEXT("旅程返回落点无效。"));
    PendingArrival.Map=Definition->WorldMap;PendingArrival.PointId=PointId;PendingArrival.ChapterId=Definition->ChapterId;
    PendingArrival.bResetVitals=true;bArrivalPending=true;LastError=FText::GetEmpty();return true;
}

bool UAscendJourneySubsystem::QueueCampArrival()
{
    return QueueWorldArrival(GetActiveCampId());
}

bool UAscendJourneySubsystem::QueueDescentArrival()
{
    if(!CanDescend() || bDungeonActive) return Fail(TEXT("完成本章两处修复与遗迹首通后才能下行。"));
    PendingArrival.Map=Definition->DescentMap;PendingArrival.PointId=Definition->DescentArrivalPoint.PointId;
    PendingArrival.ChapterId=Definition->ChapterId;PendingArrival.bResetVitals=true;bArrivalPending=true;LastError=FText::GetEmpty();return true;
}

bool UAscendJourneySubsystem::ConsumeArrival(FAscendJourneyArrival& OutArrival)
{
    if(!bArrivalPending) {OutArrival=FAscendJourneyArrival();return false;}
    OutArrival=PendingArrival;PendingArrival=FAscendJourneyArrival();bArrivalPending=false;return true;
}
