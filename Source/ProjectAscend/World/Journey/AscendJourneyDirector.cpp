#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneyHUD.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "World/Journey/AscendJourneySaveGame.h"
#include "World/Journey/AscendJourneyTerrain.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/SkyCity/AscendSkyCityPortal.h"
#include "Roguelike/AscendRoguelikeRunComponent.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "Player/AscendPlayerController.h"

namespace JourneyFlow
{
UWorld* World(const UObject* Context) { return GEngine ? GEngine->GetWorldFromContextObject(Context,EGetWorldErrorMode::ReturnNull):nullptr; }
UAscendJourneySubsystem* Session(const UObject* Context)
{
    auto* W=World(Context); auto* GI=W ? W->GetGameInstance():nullptr;
    return GI ? GI->GetSubsystem<UAscendJourneySubsystem>():nullptr;
}
FName Map(const UObject* Context)
{
    auto* W=World(Context); return W ? FName(*UWorld::RemovePIEPrefix(W->GetOutermost()->GetName())):NAME_None;
}
bool Matches(TSoftObjectPtr<UWorld> MapAsset,const UObject* Context)
{
    return !MapAsset.IsNull() && MapAsset.ToSoftObjectPath().GetLongPackageName()==Map(Context).ToString();
}
FName MapName(TSoftObjectPtr<UWorld> MapAsset) { return FName(*MapAsset.ToSoftObjectPath().GetLongPackageName()); }
}

AAscendJourneyDirector::AAscendJourneyDirector()
{
    for (const FString Name : {FString(TEXT("Saber")), FString(TEXT("Fighter")), FString(TEXT("Archer"))})
    {
        const FString Path = FString::Printf(TEXT("/Game/Blueprints/BP_Ascend%s.BP_Ascend%s_C"), *Name, *Name);
        PlayableCharacters.Add(FName(*Name), TSoftClassPtr<APawn>(FSoftObjectPath(Path)));
    }
    PrimaryActorTick.bCanEverTick=true; PrimaryActorTick.TickInterval=.1f;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
UAscendJourneySubsystem* AAscendJourneyDirector::GetJourney() const { return JourneyFlow::Session(this); }
AAscendJourneyDirector* AAscendJourneyDirector::FindDirector(const UObject* Context)
{
    if(auto* W=JourneyFlow::World(Context)) for(TActorIterator<AAscendJourneyDirector> It(W);It;++It) { return *It; }
    return nullptr;
}
UClass* AAscendJourneyDirector::ResolveProfessionPawn(FName Profession) const
{
    const auto* PawnClass = PlayableCharacters.Find(Profession);
    return PawnClass ? PawnClass->LoadSynchronous() : nullptr;
}
void AAscendJourneyDirector::BeginPlay()
{
    Super::BeginPlay();
    if(!Definition || !HasAuthority()) { return; }
    auto* Journey=GetJourney();
    if(!Journey || !Journey->LoadOrCreate(Definition))
        { Status=Journey ? Journey->GetLastError():FText::FromString(TEXT("旅程存档系统不可用")); }
    bDescentMap=JourneyFlow::Matches(Definition->DescentMap,this);
    for(const auto& Entry:Definition->Dungeons) if(JourneyFlow::Matches(Entry.Map,this)) { bDungeonMap=true; break; }
    for(TActorIterator<AAscendJourneyTerrain> It(GetWorld());It;++It) { Terrain=*It; break; }
    BuildPointPresentation();
}
void AAscendJourneyDirector::EndPlay(const EEndPlayReason::Type Reason)
{
    CloseMenu(); GetWorldTimerManager().ClearTimer(TravelTimer);
    if(bMoveIgnoredForTravel) if(auto* PC=LockedController.Get()) { PC->SetIgnoreMoveInput(false); bMoveIgnoredForTravel=false; }
    if(HUD) { HUD->RemoveFromParent(); HUD=nullptr; }
    Super::EndPlay(Reason);
}
TArray<FAscendJourneyPoint> AAscendJourneyDirector::GetVisiblePoints() const
{
    if(!Definition || bDungeonMap) { return {}; }
    if(bDescentMap) { return {Definition->DescentArrivalPoint}; }
    return Definition->Points;
}
FVector AAscendJourneyDirector::GetPointWorldLocation(FName Id) const
{
    if(!Definition) { return GetActorLocation(); }
    const auto* Point=bDescentMap && Definition->DescentArrivalPoint.PointId==Id ? &Definition->DescentArrivalPoint:Definition->GetPoint(Id);
    if(!Point) { return GetActorLocation(); }
    const FVector Position=GetActorTransform().TransformPosition(Point->Location);
    return Terrain ? Terrain->GetGroundLocation(Position):Position;
}
TArray<FVector> AAscendJourneyDirector::GetMainPathWorld() const { return Terrain ? Terrain->GetMainPathWorld():TArray<FVector>(); }
TArray<TArray<FVector>> AAscendJourneyDirector::GetBranchPathsWorld() const
{
    TArray<TArray<FVector>> Result;
    if(Terrain && Terrain->Definition && !Terrain->Definition->bMirrorTideEntry)
        for(const auto& Branch:Terrain->Definition->Branches)
        {
            TArray<FVector> Points;
            for(const FVector& Point:Branch.Points) { Points.Add(Terrain->GetActorTransform().TransformPosition(Point)); }
            Result.Add(MoveTemp(Points));
        }
    return Result;
}
bool AAscendJourneyDirector::InitializePawn()
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Hero=PC ? Cast<AAscendCharacterBase>(PC->GetPawn()):nullptr;
    auto* Journey=GetJourney();
    if(!Hero || !Hero->GetAbilitySystemComponent() || !Journey || !Journey->IsReady()) { return false; }
    if(!HUD)
    {
        HUD=CreateWidget<UAscendJourneyHUD>(PC); HUD->Director=this;
        HUD->AddToViewport(22); HUD->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    if(!Journey->RestorePlayerChoice(Hero)) { Status=Journey->GetLastError(); return false; }
    if(bDungeonMap) { return true; }
    FAscendJourneyArrival Arrival;
    if(!Journey->HasPendingArrival()) { Journey->QueueCampArrival(); }
    if(!Journey->ConsumeArrival(Arrival)) { return false; }
    if(!JourneyFlow::Matches(Arrival.Map,this)) { TravelTo(JourneyFlow::MapName(Arrival.Map)); return true; }
    const FAscendJourneyPoint* Point=bDescentMap ? &Definition->DescentArrivalPoint:Definition->GetPoint(Arrival.PointId);
    if(!Point) { Status=FText::FromString(TEXT("到达点不存在，请在菜单返回旅站。")); return false; }
    ClearPlayerTransientState(Hero,Arrival.bResetVitals);
    const float HalfHeight=Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FVector Landing=GetPointWorldLocation(Point->PointId)+FVector(0,0,HalfHeight+5);
    Hero->SetActorLocationAndRotation(Landing,Point->Rotation,false,nullptr,ETeleportType::TeleportPhysics);
    Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    LastSafeLocation=Landing; bHasSafeLocation=true;
    if(PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(1,0,TravelFadeSeconds,FLinearColor(.02,.035,.045),false,false); }
    Status=FText::FromString(bDescentMap ? TEXT("抵达镜潮庭观景台 · 本次先探索落脚点，可从符台返回。") : TEXT("旅程已载入 · 沿旅道探索，永久进度自动保存。"));
    return true;
}
void AAscendJourneyDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!Definition || bTravelling) { return; }
    if(!bInputBound) if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        EnableInput(PC);
        if(InputComponent)
        {
            InputComponent->BindKey(EKeys::Escape,IE_Pressed,this,&ThisClass::HandleMenuInput).bConsumeInput=true;
            if(!bDungeonMap)
            {
                InputComponent->BindKey(EKeys::Gamepad_Special_Right,IE_Pressed,this,&ThisClass::HandleMenuInput).bConsumeInput=true;
                for(const FKey Key:{EKeys::M,EKeys::Tab,EKeys::Gamepad_Special_Left}) { InputComponent->BindKey(Key,IE_Pressed,this,&ThisClass::HandleMapInput).bConsumeInput=true; }
            }
            bInputBound=true;
        }
    }
    if(!bInitialized)
    {
        bInitialized=InitializePawn();
        if(!bInitialized && GetJourney() && GetJourney()->IsSaveWriteBlocked() && !Dialog) { ShowMenu(EAscendJourneyMenu::Pause); }
        return;
    }
    if(bDungeonMap || Menu!=EAscendJourneyMenu::None) { return; }
    auto* Hero=Cast<AAscendCharacterBase>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Hero) { return; }
    if(Hero->IsDead())
    {
        if(auto* Journey=GetJourney(); Journey && Journey->QueueCampArrival()) { TravelTo(JourneyFlow::MapName(Definition->WorldMap),false); }
        return;
    }
    if(auto* Journey=GetJourney(); Journey && Journey->IsReady() && Hero->Elements &&
        Hero->Elements->GetElement()!=Journey->GetElement() && FPlatformTime::Seconds()>=NextChoiceSaveAt)
    {
        NextChoiceSaveAt=FPlatformTime::Seconds()+1.5;
        if(!Journey->SavePlayerChoice(Hero)) { Status=Journey->GetLastError(); }
    }
    const FVector Position=Hero->GetActorLocation(); FVector Ground;
    const float HalfHeight=Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if(Terrain && Terrain->FindGroundLocation(Position,Ground) && Hero->GetCharacterMovement()->IsMovingOnGround() &&
        FMath::Abs(Position.Z-HalfHeight-Ground.Z)<18.f && FMath::Abs(Hero->GetVelocity().Z)<10.f)
    {
        FHitResult Hit; FCollisionQueryParams Query(SCENE_QUERY_STAT(JourneySafeGround),false,Hero); Query.AddIgnoredActor(this);
        if(GetWorld()->LineTraceSingleByChannel(Hit,Position,Position-FVector(0,0,HalfHeight+28),ECC_Visibility,Query) && FMath::Abs(Hit.ImpactPoint.Z-Ground.Z)<20.f)
            { LastSafeLocation=Ground+FVector(0,0,HalfHeight+5); bHasSafeLocation=true; }
    }
    if(bHasSafeLocation && Position.Z<LastSafeLocation.Z-FMath::Max(100.f,Definition->FallRecoveryDepth)) { RecoverFromFall(Hero); }
}
void AAscendJourneyDirector::ClearPlayerTransientState(APawn* Pawn,bool bResetVitals)
{
    auto* Hero=Cast<AAscendCharacterBase>(Pawn); if(!Hero) { return; }
    if(auto* PC=Cast<AAscendPlayerController>(Hero->GetController())) { PC->ClearCombatInputForStagger(); }
    Hero->InterruptCombatForStagger();
    if(Hero->MeleeCombat) { Hero->MeleeCombat->ClearBufferedAttackInput(); Hero->MeleeCombat->CancelAttack(); }
    if(auto* Build=Pawn->FindComponentByClass<UAscendBuildComponent>()) { Build->ResetBuild(); }
    if(auto* Resources=Pawn->FindComponentByClass<UAscendElementResourceComponent>()) { Resources->ResetResources(); }
    if(Hero->Elements) { Hero->Elements->SetAbsorbing(false); }
    if(auto* ASC=Cast<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent()))
    {
        ASC->ClearAbilityInput();
        if(bResetVitals)
        {
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()));
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),10.f);
        }
    }
    Hero->ConsumeMovementInputVector(); Hero->GetCharacterMovement()->StopMovementImmediately();
    Hero->GetCharacterMovement()->ClearAccumulatedForces();
}
void AAscendJourneyDirector::RecoverFromFall(APawn* Pawn)
{
    auto* Hero=Cast<AAscendCharacterBase>(Pawn); auto* ASC=Hero ? Hero->GetAbilitySystemComponent():nullptr;
    if(!ASC) { return; }
    const float Health=ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    const float Damage=ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute())*FMath::Clamp(Definition->FallDamageFraction,0.f,1.f);
    ClearPlayerTransientState(Pawn,false);
    if(Health<=Damage)
    {
        if(auto* Journey=GetJourney(); Journey && Journey->QueueCampArrival()) { TravelTo(JourneyFlow::MapName(Definition->WorldMap),false); }
        return;
    }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),Health-Damage);
    Hero->SetActorLocation(LastSafeLocation,false,nullptr,ETeleportType::TeleportPhysics);
    Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Status=FText::FromString(TEXT("失足坠落 · 扣除10%最大生命，回到最近安全地面。"));
}
FName AAscendJourneyDirector::GetFocusedPointId() const
{
    if(!bInitialized || bDungeonMap || bTravelling || Menu!=EAscendJourneyMenu::None) { return NAME_None; }
    auto* PC=UGameplayStatics::GetPlayerController(this,0); const APawn* Pawn=PC ? PC->GetPawn<APawn>():nullptr;
    if(!Pawn || PC->IsPaused()) { return NAME_None; }
    FName Best; double BestDistance=TNumericLimits<double>::Max();
    for(const auto& Point:GetVisiblePoints())
    {
        const FVector Location=GetPointWorldLocation(Point.PointId),Delta=Location-Pawn->GetActorLocation();
        const double Distance=Delta.SizeSquared2D();
        if(Distance>FMath::Square(FMath::Clamp(Point.Radius,50.f,1000.f)) || FMath::Abs(Delta.Z)>300.f ||
            FVector::DotProduct(Pawn->GetActorForwardVector().GetSafeNormal2D(),Delta.GetSafeNormal2D())<.1f) { continue; }
        FHitResult Hit; FCollisionQueryParams Query(SCENE_QUERY_STAT(JourneyInteractSight),false,Pawn); Query.AddIgnoredActor(this);
        if(GetWorld()->LineTraceSingleByChannel(Hit,Pawn->GetActorLocation()+FVector(0,0,35),Location+FVector(0,0,80),ECC_Visibility,Query)) { continue; }
        FVector2D Screen; int32 Width=0,Height=0; PC->GetViewportSize(Width,Height);
        if(Width<=0 || Height<=0 || !PC->ProjectWorldLocationToScreen(Location+FVector(0,0,80),Screen,true) || Screen.X<0 || Screen.Y<0 || Screen.X>Width || Screen.Y>Height) { continue; }
        if(Distance<BestDistance-1. || (FMath::Abs(Distance-BestDistance)<=1. && Point.PointId.LexicalLess(Best))) { Best=Point.PointId; BestDistance=Distance; }
    }
    return Best;
}
bool AAscendJourneyDirector::TryInteractFocused(const UObject* Context)
{
    auto* Director=FindDirector(Context); if(!Director) { return false; }
    if(Director->bTravelling) { return true; }
    if(Director->bDungeonMap)
    {
        if(auto* Portal=AAscendSkyCityPortal::GetFocusedAvailablePortal(Context); Portal && !Portal->Dungeon)
            { ReturnFromDungeon(Context,false); return true; }
        return false;
    }
    const FName Id=Director->GetFocusedPointId();
    if(Id.IsNone()) { return false; }
    Director->InteractPoint(Id); return true; // A sealed gate still consumes the interaction key.
}
bool AAscendJourneyDirector::ToggleMapForWorld(const UObject* Context)
{
    auto* Director=FindDirector(Context); if(!Director || Director->bDungeonMap || Director->Menu!=EAscendJourneyMenu::None) { return false; }
    Director->bExpandedMap=!Director->bExpandedMap; return true;
}
bool AAscendJourneyDirector::ToggleMenuForWorld(const UObject* Context)
{
    auto* Director=FindDirector(Context); if(!Director || Director->bTravelling) { return false; }
    for(TActorIterator<AAscendSkyCityDungeon> It(Director->GetWorld());It;++It) if(It->RoguelikeRun && It->RoguelikeRun->IsBlockingProgress()) { return false; }
    if(Director->Menu!=EAscendJourneyMenu::None) { Director->CloseMenu(); }
    else { Director->ShowMenu(EAscendJourneyMenu::Pause); }
    return true;
}
void AAscendJourneyDirector::HandleMenuInput() { ToggleMenuForWorld(this); }
void AAscendJourneyDirector::HandleMapInput() { ToggleMapForWorld(this); }
bool AAscendJourneyDirector::InteractPoint(FName Id)
{
    auto* Journey=GetJourney(); if(!Journey || !Definition) { return false; }
    const auto* Point=bDescentMap ? &Definition->DescentArrivalPoint:Definition->GetPoint(Id); if(!Point) { return false; }
    auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
    if(!Journey->SavePlayerChoice(Pawn)) { Status=Journey->GetLastError(); return false; }
    switch(Point->Kind)
    {
    case EAscendJourneyPointKind::Camp:
        if(Journey->ActivateCamp(Id)) { ClearPlayerTransientState(Pawn,true); Status=FText::FromString(TEXT("旅站已记录 · 生命与蓝量恢复，继续旅程可从这里出发。")); ShowMenu(EAscendJourneyMenu::Camp); return true; } break;
    case EAscendJourneyPointKind::Repair:
        if(Journey->CompleteRepair(Id)) { Status=FText::FromString(Point->Title.ToString()+TEXT(" · 已修复并永久保存")); return true; } break;
    case EAscendJourneyPointKind::Record:
        if(auto* Magic=Pawn ? Pawn->FindComponentByClass<UAscendMagicScrollComponent>():nullptr; Magic && Magic->IsEnabled())
        {
            auto* Book=Magic->GetSpellbook();
            if(!Book || !Book->IsReady())
            {
                Status=Book ? Book->GetLastError():FText::FromString(TEXT("魔法书尚未就绪，请稍后再次阅读。"));
                return false;
            }
            if(const auto* Catalog=Book->GetCatalog(); Catalog && !Catalog->bUnlockByDungeonCompletions && !Catalog->bUnlockByLevelDrops)
            {
                TArray<FName> Rewards;
                if(const FName* Reward=Catalog->DiscoveryRewards.Find(Id)) { Rewards.AddUnique(*Reward); }
                if(const auto* Bundle=Catalog->DiscoveryBundles.Find(Id))
                    for(FName Reward:Bundle->ScrollIds) { Rewards.AddUnique(Reward); }
                TArray<FString> NewNames;
                for(FName Reward:Rewards)
                    if(!Book->IsLearned(Reward))
                    {
                        const auto* Scroll=Catalog->FindScroll(Reward);
                        NewNames.Add(Scroll ? Scroll->DisplayName.ToString():Reward.ToString());
                    }
                if(!Book->LearnScrolls(Rewards)) { Status=Book->GetLastError(); return false; }
                if(!NewNames.IsEmpty())
                {
                    Status=FText::FromString(Point->Description.ToString()+TEXT("\n永久学会：")+FString::Join(NewNames,TEXT("、")));
                    ReadRecords.Add(Id); return true;
                }
            }
        }
        ReadRecords.Add(Id); Status=Point->Description; return true;
    case EAscendJourneyPointKind::Dungeon:
        for(const auto& Dungeon:Definition->Dungeons)
            if(Dungeon.EntrancePointId==Id && FPackageName::DoesPackageExist(JourneyFlow::MapName(Dungeon.Map).ToString()) && Journey->BeginDungeon(Dungeon.DungeonId,Id)) { return TravelTo(JourneyFlow::MapName(Dungeon.Map),false); } break;
    case EAscendJourneyPointKind::Descent:
        if(!FPackageName::DoesPackageExist(JourneyFlow::MapName(Definition->DescentMap).ToString())) { Status=FText::FromString(TEXT("镜潮落脚点地图尚未准备好。")); return false; }
        if(Journey->QueueDescentArrival()) { return TravelTo(JourneyFlow::MapName(Definition->DescentMap),false); }
        Status=FText::FromString(TEXT("降阶门尚未开启：完成两处修复与遗迹首通。")); return false;
    case EAscendJourneyPointKind::Return:
        if(Journey->QueueWorldArrival(Definition->DescentReturnPointId)) { return TravelTo(JourneyFlow::MapName(Definition->WorldMap),false); } break;
    }
    Status=Journey->GetLastError(); return false;
}
bool AAscendJourneyDirector::TravelTo(FName Map,bool bSaveChoice)
{
    if(bTravelling || Map.IsNone() || !FPackageName::DoesPackageExist(Map.ToString())) { Status=FText::FromString(TEXT("目的地地图尚未准备好。")); return false; }
    if(auto* Journey=GetJourney(); bSaveChoice && Journey && !Journey->SavePlayerChoice(UGameplayStatics::GetPlayerPawn(this,0)))
    {
        Status=Journey->GetLastError(); if(Dialog) { Dialog->Refresh(); } return false;
    }
    CloseMenu(); bTravelling=true; PendingMap=Map;
    ClearPlayerTransientState(UGameplayStatics::GetPlayerPawn(this,0),false);
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        LockedController=PC; PC->SetIgnoreMoveInput(true); bMoveIgnoredForTravel=true;
        if(PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0,1,TravelFadeSeconds,FLinearColor(.02,.035,.045),false,true); }
    }
    GetWorldTimerManager().SetTimer(TravelTimer,this,&ThisClass::CompleteTravel,FMath::Clamp(TravelFadeSeconds,.08f,.5f),false);
    return true;
}
void AAscendJourneyDirector::CompleteTravel()
{
    UGameplayStatics::OpenLevel(this,PendingMap);
}
bool AAscendJourneyDirector::IsJourneyDungeon(const UObject* Context)
{
    auto* Journey=JourneyFlow::Session(Context);
    return Journey && Journey->HasActiveDungeonContext() && Journey->IsDungeonContextForMap(JourneyFlow::Map(Context));
}
bool AAscendJourneyDirector::ReturnFromDungeon(const UObject* Context,bool bDeath)
{
    auto* Journey=JourneyFlow::Session(Context); if(!IsJourneyDungeon(Context) || !Journey) { return false; }
    const auto DungeonContext=Journey->GetDungeonContext();
    if(!FPackageName::DoesPackageExist(JourneyFlow::MapName(DungeonContext.WorldMap).ToString())) { return false; }
    auto* Pawn=UGameplayStatics::GetPlayerPawn(Context,0); const auto* Hero=Cast<AAscendCharacterBase>(Pawn);
    const bool bRecoveringDeath=bDeath && (!Hero || Hero->IsDead());
    auto ReportFailure=[&]()
    {
        if(auto* Director=FindDirector(Context))
        {
            Director->Status=Journey->GetLastError(); bool bResultOpen=false;
            if(auto* W=JourneyFlow::World(Context)) for(TActorIterator<AAscendSkyCityDungeon> It(W);It;++It)
                { bResultOpen|=It->RoguelikeRun && It->RoguelikeRun->IsBlockingProgress(); }
            if(!bResultOpen) { Director->ShowMenu(EAscendJourneyMenu::Pause); }
        }
        return false;
    };
    if(!Journey->SavePlayerChoice(Pawn) && !bRecoveringDeath) { return ReportFailure(); }
    bool bVictory=false;
    if(auto* W=JourneyFlow::World(Context)) for(TActorIterator<AAscendSkyCityDungeon> It(W);It;++It) { bVictory|=It->bRunComplete; }
    if(bVictory && !Journey->RecordDungeonVictory(DungeonContext.DungeonId) && !bRecoveringDeath) { return ReportFailure(); }
    if(!Journey->EndDungeon(bDeath ? EAscendJourneyReturnTarget::Camp:EAscendJourneyReturnTarget::Entrance)) { return ReportFailure(); }
    if(auto* W=JourneyFlow::World(Context)) for(TActorIterator<AAscendSkyCityDungeon> It(W);It;++It) { It->PrepareForJourneyDeparture(); }
    if(auto* Director=FindDirector(Context)) { return Director->TravelTo(JourneyFlow::MapName(DungeonContext.WorldMap),false); }
    ClearPlayerTransientState(UGameplayStatics::GetPlayerPawn(Context,0),false);
    UGameplayStatics::OpenLevel(Context,JourneyFlow::MapName(DungeonContext.WorldMap)); return true;
}
FText AAscendJourneyDirector::GetObjectivesText() const
{
    auto* Journey=GetJourney(); if(!Definition || !Journey || !Journey->IsReady()) { return Status; }
    if(bDescentMap) { return FText::FromString(TEXT("镜潮庭 · 观景落脚点\n第一章旅路已完成。水之层将在后续扩展；靠近返程符台回到天穹庭。")); }
    if(bDungeonMap) { return FText::FromString(TEXT("天空城侧殿 · 局部地牢\n清理首领可永久记录首通。成功/撤离回入口，失败回当前旅站；本局构筑随离开结束。")); }
    FString Text=Definition->DisplayName.ToString()+TEXT("\n目标：修复两处旅路并完成遗迹首通，开启降阶门。");
    for(const FName Id:Definition->RequiredRepairIds)
    {
        const auto* Point=Definition->GetPoint(Id); Text+=FString::Printf(TEXT("\n%s %s"),Journey->HasFlag(Id)?TEXT("✓"):TEXT("○"),Point?*Point->Title.ToString():*Id.ToString());
    }
    for(const FName Id:Definition->RequiredDungeonIds)
    {
        const auto* Dungeon=Definition->GetDungeon(Id); const auto* Point=Dungeon ? Definition->GetPoint(Dungeon->EntrancePointId):nullptr;
        Text+=FString::Printf(TEXT("\n%s %s · 首通"),Journey->HasFlag(Id)?TEXT("✓"):TEXT("○"),Point?*Point->Title.ToString():*Id.ToString());
    }
    Text+=Journey->CanDescend()?TEXT("\n降阶门已开启 · 沿主路前往镜潮庭"):TEXT("\n降阶门封印中 · 支路记录可自由阅读");
    for(const auto& Point:Definition->Points) if(Point.Kind==EAscendJourneyPointKind::Camp)
        { Text+=TEXT("\n")+(Journey->GetActiveCampId()==Point.PointId?FString(TEXT("◆ ")):FString(TEXT("◇ ")))+Point.Title.ToString(); }
    return FText::FromString(Text);
}
FText AAscendJourneyDirector::GetInteractionText() const
{
    const FName Id=GetFocusedPointId(); if(Id.IsNone() || !Definition) { return FText::GetEmpty(); }
    const auto* Point=bDescentMap ? &Definition->DescentArrivalPoint:Definition->GetPoint(Id);
    if(!Point) { return FText::GetEmpty(); }
    FString Action=TEXT("查看记录");
    switch(Point->Kind)
    {
    case EAscendJourneyPointKind::Camp:Action=TEXT("记录旅站 / 休整");break;
    case EAscendJourneyPointKind::Repair:Action=GetJourney()->HasFlag(Id)?TEXT("查看已修复设施"):TEXT("修复旅路设施");break;
    case EAscendJourneyPointKind::Dungeon:Action=TEXT("进入侧殿遗迹 · 本次构筑独立");break;
    case EAscendJourneyPointKind::Descent:Action=GetJourney()->CanDescend()?TEXT("下降至镜潮庭"):TEXT("查看开启条件 · 尚未解封");break;
    case EAscendJourneyPointKind::Return:Action=TEXT("返回天穹庭降阶门");break;
    default:break;
    }
    return FText::FromString(Point->Title.ToString()+TEXT("\n[E] / [A] ")+Action);
}
void AAscendJourneyDirector::BuildPointPresentation()
{
    for(const auto& Point:GetVisiblePoints())
    {
        const auto* Style=PointAppearances.Find(Point.Kind); if(!Style || Style->Mesh.IsNull()) { continue; }
        auto* Mesh=Style->Mesh.LoadSynchronous(); if(!Mesh) { continue; }
        auto* Part=NewObject<UStaticMeshComponent>(this); Part->SetupAttachment(RootComponent); Part->SetStaticMesh(Mesh);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); Part->SetCanEverAffectNavigation(false);
        const auto Bounds=Mesh->GetBounds(); const FVector Native=Bounds.BoxExtent*2.;
        const FVector Scale(Style->Size.X/FMath::Max(1.,Native.X),Style->Size.Y/FMath::Max(1.,Native.Y),Style->Size.Z/FMath::Max(1.,Native.Z));
        const FRotator Rotation=Point.Rotation+Style->Rotation;
        const FVector Center=GetPointWorldLocation(Point.PointId)+Style->Offset+FVector(0,0,Style->Size.Z*.5);
        Part->RegisterComponent(); Part->SetWorldTransform(FTransform(Rotation,Center-Rotation.RotateVector(Bounds.Origin*Scale),Scale));
        if(auto* Material=Style->Material.LoadSynchronous()) { Part->SetMaterial(0,Material); }
        if(auto* Material=RuneMaterial.LoadSynchronous())
        {
            auto* Rune=NewObject<UStaticMeshComponent>(this); Rune->SetupAttachment(RootComponent);
            Rune->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
            Rune->SetCollisionEnabled(ECollisionEnabled::NoCollision); Rune->SetCanEverAffectNavigation(false); Rune->SetCastShadow(false);
            Rune->RegisterComponent(); Rune->SetWorldLocation(GetPointWorldLocation(Point.PointId)+FVector(0,0,3)); Rune->SetWorldScale3D(FVector(2,2,1));
            auto* MID=UMaterialInstanceDynamic::Create(Material,this); Rune->SetMaterial(0,MID);
            MID->SetVectorParameterValue(TEXT("Color"),Point.Kind==EAscendJourneyPointKind::Descent?FLinearColor(.25,.65,1):FLinearColor(.2,.8,.65));
            MID->SetScalarParameterValue(TEXT("Glow"),1.4f); MID->SetScalarParameterValue(TEXT("Opacity"),.5f);
        }
    }
}

void AAscendJourneyDirector::ShowMenu(EAscendJourneyMenu InMenu)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0); if(!PC || bTravelling) { return; }
    if(!bMenuCaptured)
    {
        LockedController=PC; bPreviousPaused=PC->IsPaused(); bPreviousCursor=PC->bShowMouseCursor;
        if(FSlateApplication::IsInitialized()) { PreviousFocus=FSlateApplication::Get().GetUserFocusedWidget(0); }
        if(auto* Hero=Cast<AAscendCharacterBase>(PC->GetPawn()))
        {
            if(Hero->MeleeCombat) { Hero->MeleeCombat->ClearBufferedAttackInput(); Hero->MeleeCombat->CancelAttack(); }
            if(auto* ASC=Cast<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent())) { ASC->ClearAbilityInput(); }
        }
        PC->FlushPressedKeys(); PC->SetIgnoreMoveInput(true); PC->SetIgnoreLookInput(true);
        PC->bShowMouseCursor=true; UGameplayStatics::SetGamePaused(this,true); bMenuCaptured=true;
    }
    Menu=InMenu;
    if(!Dialog) { Dialog=CreateWidget<UAscendJourneyMenu>(PC); Dialog->Director=this; Dialog->SetIsFocusable(true); Dialog->AddToViewport(150); }
    Dialog->Refresh(); Dialog->SetUserFocus(PC); Dialog->SetKeyboardFocus();
}
void AAscendJourneyDirector::CloseMenu()
{
    if(Dialog) { Dialog->RemoveFromParent(); Dialog=nullptr; }
    Menu=EAscendJourneyMenu::None;
    if(!bMenuCaptured) { return; }
    if(auto* PC=LockedController.Get())
    {
        PC->FlushPressedKeys(); PC->SetIgnoreMoveInput(false); PC->SetIgnoreLookInput(false); PC->bShowMouseCursor=bPreviousCursor;
        UGameplayStatics::SetGamePaused(this,bPreviousPaused);
        if(FSlateApplication::IsInitialized())
        {
            if(auto Focus=PreviousFocus.Pin()) { FSlateApplication::Get().SetUserFocus(0,Focus); }
            else { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
        }
    }
    PreviousFocus.Reset(); bMenuCaptured=false;
}
int32 AAscendJourneyDirector::GetMenuEntryCount() const
{
    if(Menu==EAscendJourneyMenu::None) { return 0; }
    if(Menu==EAscendJourneyMenu::ConfirmNew || (GetJourney() && !GetJourney()->IsReady())) { return 2; }
    if (Menu == EAscendJourneyMenu::CharacterSelect) { return 3; }
    return bDungeonMap ? 2 : Menu==EAscendJourneyMenu::Camp ? 5:4;
}
FText AAscendJourneyDirector::GetMenuTitle() const
{
    if (Menu == EAscendJourneyMenu::CharacterSelect) { return FText::FromString(TEXT("选择角色")); }
    return FText::FromString(Menu==EAscendJourneyMenu::ConfirmNew ? TEXT("确认开始新旅程") : Menu==EAscendJourneyMenu::Camp ? TEXT("旅站 · 休整与继续"):TEXT("旅程暂停"));
}
FText AAscendJourneyDirector::GetMenuDescription() const
{
    if(Menu==EAscendJourneyMenu::ConfirmNew) { return FText::FromString(TEXT("开始新旅程将覆盖旅程存档：营地、修复、通关与章节进度清空，角色回到等级1，非基础卷轴需要重新掉落获得。此操作不能撤销。各元素配置记录仍保留，未重新获得的卷轴暂不生效。")); }
    if(auto* Journey=GetJourney(); Journey && !Journey->IsReady()) { return Journey->GetLastError(); }
    if(auto* Journey=GetJourney(); Journey && !Journey->GetLastError().IsEmpty())
        { return FText::FromString(TEXT("保存未完成，尚未离开当前地图。请恢复存档写入后重试。\n\n")+Journey->GetLastError().ToString()); }
    if (Menu == EAscendJourneyMenu::CharacterSelect) { return FText::FromString(TEXT("换人后从当前旅站出发，恢复该职业的技能配置。")); }
    return FText::FromString(bDungeonMap ? TEXT("击杀敌人获得经验，等级达标的本元素卷轴才可能掉落并自动学会。经验、已获得卷轴与各元素配置保留；撤离和死亡不计通关。") : TEXT("等级经验、已获得卷轴、旅程进度和各元素技能配置自动保存。达到等级只开启掉落资格。继续游戏从当前旅站出发；临时地牢构筑不存档。"));
}
namespace
{
const FName ProfessionChoices[] = {TEXT("Saber"), TEXT("Fighter"), TEXT("Archer")};
const TCHAR* const ProfessionLabels[] = {TEXT("剑士 · 剑术连招"), TEXT("拳师 · 贴身拳脚"), TEXT("弓箭手 · 远程射击")};
}
FText AAscendJourneyDirector::GetMenuEntryTitle(int32 Index) const
{
    if(Menu==EAscendJourneyMenu::ConfirmNew) { return FText::FromString(Index==0 ? TEXT("取消 · 保留旅程"):TEXT("确认覆盖 · 开始新旅程")); }
    if(auto* Journey=GetJourney(); Journey && !Journey->IsReady()) { return FText::FromString(Index==0 ? TEXT("重试读取旅程存档"):TEXT("开始新旅程…")); }
    if (Menu == EAscendJourneyMenu::CharacterSelect && Index >= 0 && Index < UE_ARRAY_COUNT(ProfessionChoices))
    {
        const bool Current = GetJourney()->GetProfessionId() == ProfessionChoices[Index];
        return FText::FromString(FString(ProfessionLabels[Index]) + (Current ? TEXT("（当前）") : TEXT("")));
    }
    if (!bDungeonMap && Index == GetMenuEntryCount()-1) { return FText::FromString(TEXT("选择角色")); }
    if(Index==0) { return FText::FromString(TEXT("继续旅程")); }
    if(Index==1) { return FText::FromString(bDungeonMap ? TEXT("主动撤离 · 返回遗迹入口"):TEXT("返回当前旅站 · 休整")); }
    if(Index==2 && Menu==EAscendJourneyMenu::Camp) { return FText::FromString(TEXT("魔法书 · 配置技能 1 / 2 / 3")); }
    return FText::FromString(TEXT("开始新旅程…"));
}
bool AAscendJourneyDirector::SelectPlayableProfession(FName Id)
{
    auto* Journey = GetJourney();
    if (!bInitialized || bDungeonMap || bTravelling || !Definition || !Journey || !Journey->IsReady()) { return false; }
    if (Id == Journey->GetProfessionId()) { CloseMenu(); return true; }
    auto* Hero = Cast<AAscendCharacterBase>(UGameplayStatics::GetPlayerPawn(this,0));
    const FName Destination = JourneyFlow::MapName(Definition->WorldMap);
    if (!Hero || !Hero->Elements || !ResolveProfessionPawn(Id) || !FPackageName::DoesPackageExist(Destination.ToString()))
    { Status = FText::FromString(TEXT("角色或旅站尚未就绪。")); return false; }
    if (!Journey->SelectProfession(Id, Hero->Elements->GetElement())) { if (Dialog) { Dialog->Refresh(); } return false; }
    return TravelTo(Destination, false);
}
bool AAscendJourneyDirector::ChooseMenuEntry(int32 Index)
{
    if(Index<0 || Index>=GetMenuEntryCount() || bTravelling) { return false; }
    auto* Journey=GetJourney(); if(!Journey) { return false; }
    if(Menu==EAscendJourneyMenu::ConfirmNew)
    {
        if(Index==0) { ShowMenu(EAscendJourneyMenu::Pause); return true; }
        if(!Journey->NewJourney(Definition)) { Status=Journey->GetLastError(); Dialog->Refresh(); return false; }
        return TravelTo(JourneyFlow::MapName(Definition->WorldMap),false);
    }
    if(!Journey->IsReady())
    {
        if(Index==1) { ShowMenu(EAscendJourneyMenu::ConfirmNew); return true; }
        if(Journey->LoadOrCreate(Definition)) { CloseMenu(); return true; }
        Dialog->Refresh(); return false;
    }
    if (Menu == EAscendJourneyMenu::CharacterSelect)
    {
        const FName Id = ProfessionChoices[Index];
        return SelectPlayableProfession(Id);
    }
    if (!bDungeonMap && Index == GetMenuEntryCount()-1) { ShowMenu(EAscendJourneyMenu::CharacterSelect); return true; }
    if(Index==0) { CloseMenu(); return true; }
    if(Index==1)
    {
        if(bDungeonMap) { return ReturnFromDungeon(this,false); }
        if(Journey->QueueCampArrival()) { return TravelTo(JourneyFlow::MapName(Definition->WorldMap)); }
        return false;
    }
    if(Index==2 && Menu==EAscendJourneyMenu::Camp)
    {
        auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
        auto* Magic=Pawn ? Pawn->FindComponentByClass<UAscendMagicScrollComponent>():nullptr;
        if(!Magic) { Status=FText::FromString(TEXT("当前角色尚未配置魔法书。")); return false; }
        CloseMenu(); Magic->ToggleSpellbook(); return true;
    }
    ShowMenu(EAscendJourneyMenu::ConfirmNew); return true;
}
