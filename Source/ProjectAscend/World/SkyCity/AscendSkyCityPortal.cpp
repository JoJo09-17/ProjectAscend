#include "World/SkyCity/AscendSkyCityPortal.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Roguelike/AscendRoguelikeRunComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "Player/AscendPlayerController.h"

namespace SkyPortal
{
    const UAscendSkyCityConfig* Config(const AAscendSkyCityPortal* Portal)
    {
        const auto* Dungeon = Portal->Dungeon ? Portal->Dungeon.Get() : Cast<AAscendSkyCityDungeon>(Portal->GetOwner());
        return Dungeon ? Dungeon->Config.Get() : nullptr;
    }
    void Shape(UStaticMeshComponent* Part, UStaticMesh* Mesh, FVector Center, FVector Size, FRotator Rotation = FRotator::ZeroRotator)
    {
        Part->SetStaticMesh(Mesh);
        if (!Mesh) { return; }
        const FBoxSphereBounds Bounds = Mesh->GetBounds();
        const FVector Native = Bounds.BoxExtent * 2.f;
        const FVector Scale(Size.X / FMath::Max(Native.X,1.),Size.Y / FMath::Max(Native.Y,1.),Size.Z / FMath::Max(Native.Z,1.));
        Part->SetRelativeTransform(FTransform(Rotation,Center-Rotation.RotateVector(Bounds.Origin*Scale),Scale));
    }
    FDelegateHandle ArrivalHandle;
    TWeakObjectPtr<UGameInstance> ArrivalInstance;
    float ArrivalDuration = .14f;
    TWeakObjectPtr<UWorld> ReadyCueWorld;
    double LastReadyCueAt = -100.;
    void ClearArrival()
    {
        if (ArrivalHandle.IsValid()) { FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(ArrivalHandle); ArrivalHandle.Reset(); }
        ArrivalInstance.Reset();
    }
    void QueueArrival(UWorld* Source, float Duration)
    {
        ClearArrival();
        if (!Source || !Source->GetGameInstance()) { return; }
        ArrivalInstance = Source->GetGameInstance(); ArrivalDuration = Duration;
        ArrivalHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddLambda([](UWorld* World)
        {
            if (!ArrivalInstance.IsValid()) { ClearArrival(); return; }
            if (!World || World->GetGameInstance()!=ArrivalInstance.Get()) { return; }
            if (auto* PC=UGameplayStatics::GetPlayerController(World,0); PC && PC->PlayerCameraManager)
                { PC->PlayerCameraManager->StartCameraFade(1,0,ArrivalDuration,FLinearColor(.015,.025,.04),false,false); }
            ClearArrival();
        });
    }
}

AAscendSkyCityPortal::AAscendSkyCityPortal()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .1f;
	PortalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
	RootComponent = PortalMesh;
	PortalMesh->SetMobility(EComponentMobility::Movable);
	PortalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PortalMesh->SetCanEverAffectNavigation(false);
	BlockoutLeft=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockoutLeft"));
	BlockoutRight=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockoutRight"));
	BlockoutHeader=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockoutHeader"));
	BlockoutBase=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockoutBase"));
	for (UStaticMeshComponent* Part : {BlockoutLeft.Get(),BlockoutRight.Get(),BlockoutHeader.Get(),BlockoutBase.Get()})
	{
		Part->SetupAttachment(RootComponent); Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); Part->SetCanEverAffectNavigation(false);
	}
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0,0,480));
	Label->SetWorldSize(40.f);
	Label->SetAbsolute(false,false,true);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetTextRenderColor(FColor(230,238,209));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PortalTitle = FText::FromString(TEXT("SKY CITY"));
	Rune=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalRune"));
	Beacon=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalBeacon"));
	BeaconGlow=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalBeaconGlow"));
	Seal=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalFocusRing"));
	for (auto* Part : {Rune.Get(),Beacon.Get(),BeaconGlow.Get(),Seal.Get()})
	{
		Part->SetupAttachment(RootComponent); Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false); Part->SetCastShadow(false); Part->SetVisibility(false);
	}
	FlowMotes=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PortalUpwardFlow"));
	FlowMotes->SetupAttachment(RootComponent); FlowMotes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlowMotes->SetCanEverAffectNavigation(false); FlowMotes->SetCastShadow(false); FlowMotes->SetVisibility(false);
}

void AAscendSkyCityPortal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdatePresentation();
}

void AAscendSkyCityPortal::UpdatePresentation()
{
	if (IsSkyCityPortal() && SkyPortal::Config(this) && SkyPortal::Config(this)->bUsePortalPlatforms)
	{
		BuildPlatformPresentation(); return;
	}
	const float Width=FMath::Clamp(PortalWidth,300.f,1200.f);
	for (UStaticMeshComponent* Part : {BlockoutLeft.Get(),BlockoutRight.Get(),BlockoutHeader.Get(),BlockoutBase.Get()}) { Part->SetVisibility(bUseBlockout); }
	if (bUseBlockout)
	{
		PortalMesh->SetStaticMesh(nullptr); PortalMesh->SetRelativeScale3D(FVector::OneVector);
		UStaticMesh* Mesh=BlockoutMesh.LoadSynchronous();
		if (!Mesh) { Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube")); }
		UMaterialInterface* Material=BlockoutMaterial.LoadSynchronous();
		if (!Material) { Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/LevelPrototyping/Materials/M_Grid.M_Grid")); }
		if (Dungeon && Dungeon->Rooms.IsValidIndex(SourceRoomId) && Dungeon->Rooms.IsValidIndex(TargetRoomId))
		{
			const int32 FloorDelta=Dungeon->Rooms[TargetRoomId].FloorIndex-Dungeon->Rooms[SourceRoomId].FloorIndex;
			if (FloorDelta!=0 && Material)
			{
				auto* Theme=UMaterialInstanceDynamic::Create(Material,this);
				Theme->SetVectorParameterValue(TEXT("Tint"),FloorDelta>0 ? FLinearColor(.64f,.36f,.055f) : FLinearColor(.12f,.24f,.48f));
				Material=Theme;
			}
		}
		auto SetPart=[&](UStaticMeshComponent* Part,const FVector& Center,const FVector& DesiredSize)
		{
			Part->SetStaticMesh(Mesh); if (!Mesh) { return; }
			const auto Bounds=Mesh->GetBounds(); const FVector Native=Bounds.BoxExtent*2.f;
			const FVector Scale(DesiredSize.X/FMath::Max(Native.X,1.),DesiredSize.Y/FMath::Max(Native.Y,1.),DesiredSize.Z/FMath::Max(Native.Z,1.));
			Part->SetRelativeTransform(FTransform(FRotator::ZeroRotator,Center-Bounds.Origin*Scale,Scale));
			if (Material) { Part->SetMaterial(0,Material); }
		};
		SetPart(BlockoutLeft,FVector(-Width*.5f-35,0,140),FVector(70,90,280));
		SetPart(BlockoutRight,FVector(Width*.5f+35,0,140),FVector(70,90,280));
		SetPart(BlockoutHeader,FVector(0,0,300),FVector(Width+140,90,40));
		SetPart(BlockoutBase,FVector(0,0,-6),FVector(Width+180,200,12));
	}
	else { PortalMesh->SetRelativeScale3D(FVector(Width/720.f,1,1)); }
	Label->SetAbsolute(false,false,true);
	Label->SetRelativeLocation(FVector(0,0,FMath::Max(LabelHeight,250.f)));
	Label->SetWorldSize(FMath::Clamp(LabelTextSize,16.f,80.f));
	Label->SetText(PortalTitle);
}

void AAscendSkyCityPortal::BeginPlay()
{
	Super::BeginPlay();
	UpdatePresentation();
	EnableAfter = GetWorld()->GetTimeSeconds() + 1.5;
}

bool AAscendSkyCityPortal::IsAvailableInRange() const
{
	if (!bEnabled || bTravelling || (!Dungeon && DestinationMap.IsNone()) || !GetWorld() || GetWorld()->GetTimeSeconds() < EnableAfter) { return false; }
	if (IsSkyCityPortal() && !IsTravelReady()) { return false; }
	if (Dungeon && !Dungeon->CanUseIslandPortal(SourceRoomId,TargetRoomId)) { return false; }
	if (!Dungeon)
	{
		if (const auto* OwnerDungeon=Cast<AAscendSkyCityDungeon>(GetOwner()); OwnerDungeon && !OwnerDungeon->CanUseReturnPortal(SourceRoomId)) { return false; }
	}
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(Pawn);
	return Pawn && (!Character || !Character->IsDead()) && FVector::DistSquared2D(Pawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(InteractionRadius)
		&& FMath::Abs(Pawn->GetActorLocation().Z - GetActorLocation().Z) < 350.f;
}

bool AAscendSkyCityPortal::CanInteract() const
{
	if (IsSkyCityPortal()) { return GetFocusedAvailablePortal(this)==this; }
	if (!IsAvailableInRange()) { return false; }
	const APawn* Pawn=UGameplayStatics::GetPlayerPawn(this,0);
	const double Distance=FVector::DistSquared2D(Pawn->GetActorLocation(),GetActorLocation());
	for (TActorIterator<AAscendSkyCityPortal> It(GetWorld()); It; ++It)
	{
		if (*It==this || !It->IsAvailableInRange()) { continue; }
		const double OtherDistance=FVector::DistSquared2D(Pawn->GetActorLocation(),It->GetActorLocation());
		if (OtherDistance<Distance || (FMath::IsNearlyEqual(OtherDistance,Distance) && It->GetUniqueID()<GetUniqueID())) { return false; }
	}
	return true;
}

void AAscendSkyCityPortal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsSkyCityPortal()) { UpdatePlatformPresentation(DeltaSeconds); Label->SetVisibility(false); return; }
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	// The project controller arbitrates A against jump and E against skills. Do not
	// also dispatch from this actor, or one press could travel and trigger an ability.
	if (PC && !Cast<AAscendPlayerController>(PC) && !bInputBound)
	{
		EnableInput(PC);
		if (InputComponent)
		{
			// Do not consume global interaction events; Interact checks range and availability.
			InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ThisClass::Interact).bConsumeInput = false;
			InputComponent->BindKey(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed, this, &ThisClass::Interact).bConsumeInput = false;
			bInputBound = true;
		}
	}
	FString Title=PortalTitle.ToString();
	if (Dungeon && Dungeon->Rooms.IsValidIndex(TargetRoomId))
	{
		const auto& Destination=Dungeon->Rooms[TargetRoomId];
		// TextRender uses an offline Latin font; the Slate minimap provides Chinese labels.
		Title+=Destination.bVisited ? (Destination.State==EAscendSkyRoomState::Cleared ? TEXT(" / CLEAR") : TEXT(" / VISITED")) : TEXT(" / NEW");
		if (Dungeon->CurrentRoomId==SourceRoomId && Dungeon->AreCurrentDoorsLocked()) { Title+=TEXT("\nDEFEAT ENEMIES TO UNLOCK"); }
		else if (Dungeon->Rooms.IsValidIndex(SourceRoomId) && Destination.FloorIndex>Dungeon->Rooms[SourceRoomId].FloorIndex && Dungeon->IsFloorExplored(Dungeon->Rooms[SourceRoomId].FloorIndex)) { Title+=TEXT("\nFLOOR EXPLORED / ASCEND"); }
	}
	Label->SetText(FText::FromString(CanInteract() ? Title+TEXT("\n[E] / [A]  TRAVEL") : Title));
	Label->SetVisibility(bEnabled && (!Dungeon || Dungeon->CurrentRoomId==SourceRoomId));
	if (PC && PC->PlayerCameraManager)
	{
		const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - Label->GetComponentLocation();
		Label->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
	}
}

void AAscendSkyCityPortal::Interact()
{
	if (!CanInteract()) { return; }
	if(IsSkyCityPortal() && !Dungeon && AAscendJourneyDirector::IsJourneyDungeon(this))
		{ bTravelling=AAscendJourneyDirector::ReturnFromDungeon(this,false); return; }
	if (IsSkyCityPortal())
	{
		bTravelling=true;
		const auto* Settings=SkyPortal::Config(this);
		const float Duration=Settings ? FMath::Clamp(Settings->PortalTransitionSeconds,.08f,.3f):.12f;
		if (auto* PC=UGameplayStatics::GetPlayerController(this,0))
		{
			PC->SetIgnoreMoveInput(true); bIgnoredMoveInput=true;
			if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(0,1,Duration,FLinearColor(.015,.025,.04),false,true); }
		}
		if (auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0))
			{ if (auto* Movement=Pawn->GetMovementComponent()) { Movement->StopMovementImmediately(); } }
		LastTravelAt=GetWorld()->GetTimeSeconds();
		GetWorldTimerManager().SetTimer(TravelTimer,this,&ThisClass::CompleteSkyCityTravel,Duration,false);
		return;
	}
	if (Dungeon)
	{
		if (Dungeon->TravelThroughIslandPortal(SourceRoomId,TargetRoomId)) { EnableAfter=GetWorld()->GetTimeSeconds()+1.5; }
		return;
	}
	if (auto* OwnerDungeon=Cast<AAscendSkyCityDungeon>(GetOwner()))
	{
		bTravelling=true;
		OwnerDungeon->ReturnToMainCity();
		return;
	}
	const FString MapName = DestinationMap.ToString();
	if (!FPackageName::DoesPackageExist(MapName))
	{
		UE_LOG(LogTemp, Error, TEXT("[SkyCity] Portal destination does not exist: %s"), *MapName);
		Label->SetText(FText::FromString(TEXT("DESTINATION UNAVAILABLE")));
		return;
	}
	bTravelling = true;
	FString Options;
	if (bRememberOrigin)
	{
		const FString Origin = FPackageName::GetLongPackagePath(GetWorld()->GetOutermost()->GetName()) + TEXT("/") + UGameplayStatics::GetCurrentLevelName(this, true);
		Options = TEXT("ReturnMap=") + Origin;
	}
	if (auto* Player = Cast<AAscendCharacterBase>(UGameplayStatics::GetPlayerPawn(this, 0)); Player && Player->Elements)
		Player->Elements->SaveForLevelTravel();
	UGameplayStatics::OpenLevel(this, DestinationMap, true, Options);
}

void AAscendSkyCityPortal::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorldTimerManager().ClearTimer(TravelTimer);
    if (bIgnoredMoveInput)
        if (auto* PC=UGameplayStatics::GetPlayerController(this,0)) { PC->SetIgnoreMoveInput(false); bIgnoredMoveInput=false; }
    if (Reason!=EEndPlayReason::LevelTransition && GetWorld() && SkyPortal::ArrivalInstance.Get()==GetWorld()->GetGameInstance()) { SkyPortal::ClearArrival(); }
    if (bTravelling && Reason!=EEndPlayReason::LevelTransition)
        if (auto* PC=UGameplayStatics::GetPlayerController(this,0); PC && PC->PlayerCameraManager) { PC->PlayerCameraManager->StopCameraFade(); }
    Super::EndPlay(Reason);
}

AAscendSkyCityDungeon* AAscendSkyCityPortal::GetOwningDungeon() const
{ return Dungeon ? Dungeon.Get() : Cast<AAscendSkyCityDungeon>(GetOwner()); }
bool AAscendSkyCityPortal::IsSkyCityPortal() const { return GetOwningDungeon()!=nullptr; }
bool AAscendSkyCityPortal::IsInCurrentRoom() const
{ const auto* OwnerDungeon=GetOwningDungeon(); return OwnerDungeon && OwnerDungeon->CurrentRoomId==SourceRoomId; }
bool AAscendSkyCityPortal::IsTravelReady() const
{
    if (!bEnabled || bTravelling || !GetWorld() || GetWorld()->GetTimeSeconds()<EnableAfter) { return false; }
    const auto* OwnerDungeon=GetOwningDungeon();
    return OwnerDungeon && (Dungeon ? OwnerDungeon->CanUseIslandPortal(SourceRoomId,TargetRoomId):OwnerDungeon->CanUseReturnPortal(SourceRoomId));
}
EAscendSkyPortalKind AAscendSkyCityPortal::GetDestinationKind() const
{
    if (!Dungeon || !Dungeon->Rooms.IsValidIndex(TargetRoomId)) { return EAscendSkyPortalKind::Return; }
    switch (Dungeon->Rooms[TargetRoomId].Kind)
    {
    case EAscendSkyRoomKind::Elite:return EAscendSkyPortalKind::Elite;
    case EAscendSkyRoomKind::Rest:return EAscendSkyPortalKind::Rest;
    case EAscendSkyRoomKind::Boss:return EAscendSkyPortalKind::Boss;
    case EAscendSkyRoomKind::Start:return EAscendSkyPortalKind::Start;
    default:return EAscendSkyPortalKind::Combat;
    }
}
bool AAscendSkyCityPortal::IsAscending() const
{ return Dungeon && Dungeon->Rooms.IsValidIndex(SourceRoomId) && Dungeon->Rooms.IsValidIndex(TargetRoomId) && Dungeon->Rooms[TargetRoomId].FloorIndex>Dungeon->Rooms[SourceRoomId].FloorIndex; }
bool AAscendSkyCityPortal::IsDescending() const
{ return Dungeon && Dungeon->Rooms.IsValidIndex(SourceRoomId) && Dungeon->Rooms.IsValidIndex(TargetRoomId) && Dungeon->Rooms[TargetRoomId].FloorIndex<Dungeon->Rooms[SourceRoomId].FloorIndex; }
EAscendSkyPortalState AAscendSkyCityPortal::GetVisualState() const
{
    if (bTravelling) { return EAscendSkyPortalState::Travelling; }
    const auto* OwnerDungeon=GetOwningDungeon();
    if (OwnerDungeon && IsInCurrentRoom() && (OwnerDungeon->AreCurrentDoorsLocked() ||
        (OwnerDungeon->RoguelikeRun && OwnerDungeon->RoguelikeRun->IsBlockingProgress()))) { return EAscendSkyPortalState::Sealed; }
    if (Dungeon && Dungeon->Rooms.IsValidIndex(TargetRoomId))
    {
        const auto& Target=Dungeon->Rooms[TargetRoomId];
        if (Target.State==EAscendSkyRoomState::Cleared) { return EAscendSkyPortalState::Cleared; }
        return Target.bVisited ? EAscendSkyPortalState::Visited:EAscendSkyPortalState::Unexplored;
    }
    return EAscendSkyPortalState::Cleared;
}
FString AAscendSkyCityPortal::KindText(EAscendSkyPortalKind Kind)
{
    switch(Kind)
    {
    case EAscendSkyPortalKind::Elite:return TEXT("精英战斗");
    case EAscendSkyPortalKind::Rest:return TEXT("休息岛");
    case EAscendSkyPortalKind::Boss:return TEXT("首领战斗");
    case EAscendSkyPortalKind::Start:return TEXT("起始岛");
    case EAscendSkyPortalKind::Return:return TEXT("返回主城");
    default:return TEXT("普通战斗");
    }
}
FText AAscendSkyCityPortal::GetDestinationText() const
{
    if (!Dungeon || !Dungeon->Rooms.IsValidIndex(TargetRoomId)) { return FText::FromString(TEXT("返回主城")); }
    const auto& Target=Dungeon->Rooms[TargetRoomId];
    return FText::FromString(FString::Printf(TEXT("%s%s · 第%d层 · 岛%02d"),IsAscending()?TEXT("上行 / "):(IsDescending()?TEXT("下行 / "):TEXT("")),
        *KindText(GetDestinationKind()),Target.FloorIndex+1,TargetRoomId+1));
}
FText AAscendSkyCityPortal::GetBlockedReason() const
{
    const auto* OwnerDungeon=GetOwningDungeon();
    if (!bEnabled) { return FText::FromString(TEXT("入口尚未启用")); }
    if (bTravelling) { return FText::FromString(TEXT("正在传送…")); }
    if (OwnerDungeon && OwnerDungeon->AreCurrentDoorsLocked())
        { return FText::FromString(FString::Printf(TEXT("封印中 · 清除剩余%d名敌人"),OwnerDungeon->GetAliveEnemyCount())); }
    if (OwnerDungeon && OwnerDungeon->RoguelikeRun && OwnerDungeon->RoguelikeRun->IsBlockingProgress())
        { return FText::FromString(OwnerDungeon->RoguelikeRun->GetScreen()==EAscendBuildScreen::Reward ? TEXT("领取本房奖励后解锁"):TEXT("关闭当前界面后传送")); }
    if (!IsTravelReady()) { return FText::FromString(TEXT("传送准备中，请稍候")); }
    const auto State=GetVisualState();
    return FText::FromString(State==EAscendSkyPortalState::Cleared ? TEXT("已清理 · 可返回"):State==EAscendSkyPortalState::Visited ? TEXT("已探索"):TEXT("未探索"));
}
FLinearColor AAscendSkyCityPortal::GetPortalColor() const
{
    if (GetVisualState()==EAscendSkyPortalState::Sealed) { return FLinearColor(.24,.28,.36); }
    if (GetVisualState()==EAscendSkyPortalState::Cleared) { return FLinearColor(.16,.65,.52); }
    switch(GetDestinationKind())
    {
    case EAscendSkyPortalKind::Boss:return FLinearColor(1,.24,.20);
    case EAscendSkyPortalKind::Elite:return FLinearColor(1,.65,.16);
    case EAscendSkyPortalKind::Rest:return FLinearColor(.38,.86,.50);
    case EAscendSkyPortalKind::Return:return FLinearColor(.80,.74,.48);
    default:return FLinearColor(.20,.78,.90);
    }
}
TArray<TArray<FVector2D>> AAscendSkyCityPortal::GetKindGlyph(EAscendSkyPortalKind Kind)
{
    switch(Kind)
    {
    case EAscendSkyPortalKind::Elite:return {{{0,-1},{.8,0},{0,1},{-.8,0},{0,-1}},{{0,-.45},{0,.45}}};
    case EAscendSkyPortalKind::Rest:return {{{0,-.85},{0,.85}},{{-.85,0},{.85,0}}};
    case EAscendSkyPortalKind::Boss:return {{{-.95,.65},{-.95,-.65},{-.45,-.15},{0,-.95},{.45,-.15},{.95,-.65},{.95,.65},{-.95,.65}}};
    case EAscendSkyPortalKind::Return:return {{{.8,0},{-.8,0}},{{-.25,-.6},{-.85,0},{-.25,.6}}};
    case EAscendSkyPortalKind::Start:return {{{0,-1},{.85,.65},{-.85,.65},{0,-1}}};
    default:return {{{-.8,-.8},{.8,.8}},{{-.8,.8},{.8,-.8}},{{-.9,-.35},{-.35,-.9}},{{.35,.9},{.9,.35}}};
    }
}

AAscendSkyCityPortal* AAscendSkyCityPortal::GetFocusedPortal(const UObject* WorldContextObject, bool bRequireAvailable)
{
    UWorld* World=GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject,EGetWorldErrorMode::ReturnNull):nullptr;
    auto* PC=World ? UGameplayStatics::GetPlayerController(World,0):nullptr;
    const APawn* Pawn=PC ? PC->GetPawn<APawn>():nullptr;
    if (!Pawn || PC->IsPaused()) { return nullptr; }
    const auto* Hero=Cast<AAscendCharacterBase>(Pawn); if (Hero && Hero->IsDead()) { return nullptr; }
    int32 SizeX=0,SizeY=0; PC->GetViewportSize(SizeX,SizeY);
    AAscendSkyCityPortal* Best=nullptr; double BestDistance=TNumericLimits<double>::Max(); float BestFacing=-2;
    for(TActorIterator<AAscendSkyCityPortal> It(World);It;++It)
    {
        auto* Portal=*It;
        if (!Portal->IsSkyCityPortal() || !Portal->bEnabled || !Portal->IsInCurrentRoom() || Portal->bTravelling || (bRequireAvailable && !Portal->IsAvailableInRange())) { continue; }
        const auto* Settings=SkyPortal::Config(Portal);
        const double Distance=FVector::DistSquared2D(Pawn->GetActorLocation(),Portal->GetActorLocation());
        const float Radius=bRequireAvailable ? Portal->InteractionRadius:(Settings ? Settings->PortalPromptRadius:560.f);
        if (Distance>FMath::Square(Radius) || FMath::Abs(Pawn->GetActorLocation().Z-Portal->GetActorLocation().Z)>=350.f) { continue; }
        const float Facing=FVector::DotProduct(Pawn->GetActorForwardVector().GetSafeNormal2D(),(Portal->GetActorLocation()-Pawn->GetActorLocation()).GetSafeNormal2D());
        if (Facing<-.17f) { continue; }
        FVector2D Screen;
        if (SizeX<=0 || SizeY<=0 || !PC->ProjectWorldLocationToScreen(Portal->GetActorLocation()+FVector(0,0,70),Screen,true) ||
            Screen.X<0 || Screen.Y<0 || Screen.X>SizeX || Screen.Y>SizeY) { continue; }
        if (!Best || Distance<BestDistance-1. || (FMath::Abs(Distance-BestDistance)<=1. &&
            (Facing>BestFacing+.01f || (FMath::IsNearlyEqual(Facing,BestFacing,.01f) && Portal->GetUniqueID()<Best->GetUniqueID()))))
            { Best=Portal; BestDistance=Distance; BestFacing=Facing; }
    }
    return Best;
}
AAscendSkyCityPortal* AAscendSkyCityPortal::GetFocusedAvailablePortal(const UObject* WorldContextObject)
{ return GetFocusedPortal(WorldContextObject,true); }
bool AAscendSkyCityPortal::TryInteractFocusedPortal(const UObject* WorldContextObject)
{
    UWorld* World=GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject,EGetWorldErrorMode::ReturnNull):nullptr;
    if (!World) { return false; }
    for(TActorIterator<AAscendSkyCityPortal> It(World);It;++It) { if (It->IsSkyCityPortal() && It->bTravelling) { return true; } }
    if (auto* Portal=GetFocusedAvailablePortal(WorldContextObject)) { Portal->Interact(); return Portal->bTravelling; }
	// Authored hub entrances have no dungeon owner. They use the same controller
	// route as island portals so the consumed A press can never become a jump.
	for(TActorIterator<AAscendSkyCityPortal> It(World);It;++It)
		if (!It->IsSkyCityPortal() && It->CanInteract()) { It->Interact(); return true; }
	// A sealed platform is still an interaction target inside its usable radius.
	// Consuming the press here prevents an unexpected jump while doors are locked.
	if (auto* Portal=GetFocusedPortal(WorldContextObject,false))
		if (const auto* Pawn=UGameplayStatics::GetPlayerPawn(WorldContextObject,0);
			Pawn && FVector::DistSquared2D(Pawn->GetActorLocation(),Portal->GetActorLocation())<=FMath::Square(Portal->InteractionRadius)) { return true; }
    return false;
}

void AAscendSkyCityPortal::CompleteSkyCityTravel()
{
    const auto* Settings=SkyPortal::Config(this);
    const float Duration=Settings ? FMath::Clamp(Settings->PortalTransitionSeconds,.08f,.3f):.12f;
    bool bSuccess=false;
    if (Dungeon) { bSuccess=Dungeon->TravelThroughIslandPortal(SourceRoomId,TargetRoomId); }
    else if (auto* OwnerDungeon=GetOwningDungeon(); OwnerDungeon && OwnerDungeon->CanUseReturnPortal(SourceRoomId))
    {
        const FName ReturnMap=OwnerDungeon->GetReturnMap().IsNone() && Settings ? Settings->MainCityMap:OwnerDungeon->GetReturnMap();
        if (FPackageName::DoesPackageExist(ReturnMap.ToString()))
            { SkyPortal::QueueArrival(GetWorld(),Duration); OwnerDungeon->ReturnToMainCity(); bSuccess=true; }
    }
    if (bSuccess)
    {
        if (Settings && !Settings->PortalTravelSound.IsNull()) { UGameplayStatics::PlaySound2D(this,Settings->PortalTravelSound.LoadSynchronous(),.5f); }
        for(TActorIterator<AAscendSkyCityPortal> It(GetWorld());It;++It)
            if (It->SourceRoomId==TargetRoomId && It->TargetRoomId==SourceRoomId) { It->LastTravelAt=GetWorld()->GetTimeSeconds(); }
    }
    if (auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        if (bIgnoredMoveInput) { PC->SetIgnoreMoveInput(false); bIgnoredMoveInput=false; }
        if (PC->PlayerCameraManager) { PC->PlayerCameraManager->StartCameraFade(1,0,Duration,FLinearColor(.015,.025,.04),false,false); }
    }
    if (!bSuccess) { EnableAfter=GetWorld()->GetTimeSeconds()+.35; }
    bTravelling=false;
}

void AAscendSkyCityPortal::BuildPlatformPresentation()
{
    const auto* Settings=SkyPortal::Config(this); if (!Settings) { return; }
    PortalMesh->SetStaticMesh(nullptr); PortalMesh->SetRelativeScale3D(FVector::OneVector);
    BlockoutLeft->SetVisibility(false); BlockoutRight->SetVisibility(false); BlockoutHeader->SetVisibility(false);
    const float Radius=FMath::Clamp(Settings->PortalPlatformRadius,100.f,260.f), Height=FMath::Clamp(Settings->PortalPlatformHeight,8.f,40.f);
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Cone=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cone.Cone"));
    UStaticMesh* Platform=Settings->PortalPlatformMesh.LoadSynchronous(); if (!Platform) { Platform=Cylinder; }
    SkyPortal::Shape(BlockoutBase,Platform,FVector(0,0,Height*.5),FVector(Radius*2,Radius*2,Height)); BlockoutBase->SetVisibility(true);
    if (auto* Stone=Settings->PortalStoneMaterial.LoadSynchronous()) { BlockoutBase->SetMaterial(0,Stone); }
    const float BeaconHeight=FMath::Clamp(Settings->PortalBeaconHeight,100.f,260.f);
    auto* BeaconMesh=Settings->PortalBeaconMesh.LoadSynchronous(); if (!BeaconMesh) { BeaconMesh=Cone; }
    SkyPortal::Shape(Beacon,BeaconMesh,FVector(Radius*.65,Radius*.65,BeaconHeight*.5+Height),FVector(64,64,BeaconHeight));
    Beacon->SetVisibility(true);
    SkyPortal::Shape(BeaconGlow,Cone,FVector(Radius*.65,Radius*.65,BeaconHeight*.82+Height),FVector(42,42,65)); BeaconGlow->SetVisibility(true);
    SkyPortal::Shape(Rune,Plane,FVector(0,0,Height+2),FVector(Radius*1.65,Radius*1.65,1)); Rune->SetVisibility(true);
    SkyPortal::Shape(Seal,Plane,FVector(0,0,Height+3),FVector(Radius*2,Radius*2,1));
    if (bPlatformBuilt) { return; }
    UMaterialInterface* RuneMaterial=Settings->PortalRuneMaterial.LoadSynchronous();
    if (!RuneMaterial) { RuneMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Roguelike/Elements/M_SceneElementSource.M_SceneElementSource")); }
    UMaterialInterface* BeamMaterial=Settings->PortalBeamMaterial.LoadSynchronous(); if (!BeamMaterial) { BeamMaterial=RuneMaterial; }
    if (RuneMaterial)
    {
        RuneMID=UMaterialInstanceDynamic::Create(RuneMaterial,this); Rune->SetMaterial(0,RuneMID); GlowMaterials.Add(RuneMID);
        SealMID=UMaterialInstanceDynamic::Create(RuneMaterial,this); Seal->SetMaterial(0,SealMID); GlowMaterials.Add(SealMID);
        SealMID->SetScalarParameterValue(TEXT("Sealed"),1.f);
    }
    if (BeamMaterial)
    {
        auto* BeaconMID=UMaterialInstanceDynamic::Create(BeamMaterial,this); BeaconGlow->SetMaterial(0,BeaconMID); GlowMaterials.Add(BeaconMID);
        auto* FlowMID=UMaterialInstanceDynamic::Create(BeamMaterial,this); FlowMotes->SetMaterial(0,FlowMID); GlowMaterials.Add(FlowMID);
    }
    if (Cube)
    {
        auto* Solid=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Roguelike/Elements/M_SceneElementSource.M_SceneElementSource"));
        auto* GlyphMID=Solid ? UMaterialInstanceDynamic::Create(Solid,this):RuneMID.Get();
        if (GlyphMID && GlyphMID!=RuneMID) { GlowMaterials.Add(GlyphMID); }
        for (const auto& Stroke : GetKindGlyph(GetDestinationKind())) for(int32 I=1;I<Stroke.Num();++I)
        {
            auto* Part=NewObject<UStaticMeshComponent>(this); Part->SetupAttachment(RootComponent);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision); Part->SetCanEverAffectNavigation(false); Part->SetCastShadow(false);
            const FVector2D A=Stroke[I-1]*Radius*.39,B=Stroke[I]*Radius*.39, Delta=B-A;
            SkyPortal::Shape(Part,Cube,FVector((A.X+B.X)*.5,(A.Y+B.Y)*.5,Height+5),FVector(Delta.Size(),7,3),FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X)),0));
            if (GlyphMID) { Part->SetMaterial(0,GlyphMID); }
            Part->RegisterComponent(); GlyphParts.Add(Part);
        }
        SkyPortal::Shape(BlockoutLeft,Cube,FVector(0,0,Height+8),FVector(Radius*1.1,11,4),FRotator(0,45,0));
        SkyPortal::Shape(BlockoutRight,Cube,FVector(0,0,Height+8),FVector(Radius*1.1,11,4),FRotator(0,-45,0));
        if (GlyphMID) { BlockoutLeft->SetMaterial(0,GlyphMID); BlockoutRight->SetMaterial(0,GlyphMID); }
    }
    FlowMotes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    for(int32 I=0;I<6;++I) { FlowMotes->AddInstance(FTransform(FVector(0,0,Height+20))); }
    bPlatformBuilt=true;
}

void AAscendSkyCityPortal::UpdatePlatformPresentation(float DeltaSeconds)
{
    const auto* Settings=SkyPortal::Config(this); if (!Settings || !Settings->bUsePortalPlatforms) { return; }
    if (!bPlatformBuilt) { BuildPlatformPresentation(); }
    InteractionRadius=FMath::Clamp(Settings->PortalInteractionRadius,180.f,350.f);
    const float Time=GetWorld()->GetTimeSeconds(); const bool bCurrent=IsInCurrentRoom(), bReady=IsTravelReady();
    const bool bSealed=GetVisualState()==EAscendSkyPortalState::Sealed;
    const bool bFocused=bCurrent && GetFocusedAvailablePortal(this)==this;
    SetActorTickInterval(bCurrent ? 1.f/30.f:.3f);
    if (bReady && !bWasReady && bCurrent)
    {
        LastReadyAt=Time;
        if (SkyPortal::ReadyCueWorld.Get()!=GetWorld() || Time-SkyPortal::LastReadyCueAt>.25)
        {
            SkyPortal::ReadyCueWorld=GetWorld(); SkyPortal::LastReadyCueAt=Time;
            if (auto* Sound=Settings->PortalReadySound.LoadSynchronous()) { UGameplayStatics::PlaySound2D(this,Sound,.18f); }
        }
    }
    bWasReady=bReady;
    const float ReadyPulse=FMath::Clamp(1.f-(Time-LastReadyAt)/2.f,0.f,1.f);
    const float TravelPulse=FMath::Clamp(1.f-(Time-LastTravelAt)/.6f,0.f,1.f);
    const float Pulse=FMath::Max(TravelPulse,ReadyPulse*.65f)+.08f*FMath::Sin(Time*2.4f);
    const FLinearColor Color=GetPortalColor();
    for(UMaterialInstanceDynamic* Material:GlowMaterials)
    {
        Material->SetVectorParameterValue(TEXT("Color"),Color);
        Material->SetScalarParameterValue(TEXT("Glow"),bSealed ? .18f:(bFocused ? 3.3f:1.6f)+Pulse*1.8f);
        Material->SetScalarParameterValue(TEXT("Opacity"),bSealed ? .28f:.65f);
        Material->SetScalarParameterValue(TEXT("Pulse"),Pulse);
    }
    if(RuneMID) { RuneMID->SetScalarParameterValue(TEXT("Sealed"),bSealed?1.f:0.f); RuneMID->SetScalarParameterValue(TEXT("RoomKind"),float(GetDestinationKind())); }
    Seal->SetVisibility(bCurrent && bFocused); BlockoutLeft->SetVisibility(bCurrent && bSealed); BlockoutRight->SetVisibility(bCurrent && bSealed);
    FlowMotes->SetVisibility(bCurrent && bReady);
    const float Radius=Settings->PortalPlatformRadius, Height=Settings->PortalPlatformHeight;
    for(int32 I=0;bCurrent && bReady && I<FlowMotes->GetInstanceCount();++I)
    {
        const float Phase=FMath::Frac(Time*.36f+I/6.f),Angle=I*2.399f+Time*.18f;
        const FVector Position(FMath::Cos(Angle)*Radius*.55,FMath::Sin(Angle)*Radius*.55,Height+15+Phase*180);
        const float Size=(1.f-FMath::Abs(Phase-.5f)*1.6f)*.055f;
        FlowMotes->UpdateInstanceTransform(I,FTransform(FRotator::ZeroRotator,Position,FVector(Size,Size,Size*1.9)),false,I==FlowMotes->GetInstanceCount()-1,true);
    }
    BeaconGlow->SetVisibility(!bSealed || !bCurrent);
}
