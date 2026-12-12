#include "Combat/Magic/AscendMagicScrollLibrary.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Character/Base/AscendCharacterBase.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AAscendMagicScrollLibrary::AAscendMagicScrollLibrary()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .5f;
    Stand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stand"));
    RootComponent = Stand;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Mesh.Succeeded()) { Stand->SetStaticMesh(Mesh.Object); }
    Stand->SetRelativeScale3D(FVector(1.2, .6, 1.2));
    Stand->SetCollisionProfileName(TEXT("BlockAll"));
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
    Label->SetupAttachment(RootComponent);
    Label->SetRelativeLocation(FVector(0, 0, 85));
    Label->SetWorldSize(22.f);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetTextRenderColor(FColor(110, 220, 210));
    Title = FText::FromString(TEXT("旅人卷轴书架"));
}

void AAscendMagicScrollLibrary::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RefreshLabel();
}

void AAscendMagicScrollLibrary::BeginPlay()
{
    Super::BeginPlay();
    RefreshLabel(); // Also refresh labels serialized by maps before world interaction existed.
}

void AAscendMagicScrollLibrary::RefreshLabel()
{
    // Engine's default world font has no CJK glyphs; the full Chinese title is in the spellbook.
    Label->SetText(FText::FromString(TEXT("SCROLL LIBRARY\n[E] / [A] Spellbook\n[K] Open anywhere")));
}

bool AAscendMagicScrollLibrary::IsInRange(const AActor* Reader) const
{
    return IsValid(Reader) && FMath::IsFinite(SafeRadius) && SafeRadius >= 50.f
        && FVector::DistSquared(Reader->GetActorLocation(), GetActorLocation()) <= FMath::Square(SafeRadius);
}

AAscendMagicScrollLibrary* AAscendMagicScrollLibrary::GetFocusedLibrary(const UObject* WorldContextObject)
{
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    auto* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
    auto* Hero = PC ? PC->GetPawn<AAscendCharacterBase>() : nullptr;
    if (!World || World->GetNetMode() != NM_Standalone || !Hero || Hero->IsDead() ||
        !PC->IsLocalController() || PC->IsPaused()) { return nullptr; }
    if (const auto* Director = AAscendJourneyDirector::FindDirector(World);
        Director && (Director->IsTravelling() || Director->GetMenu() != EAscendJourneyMenu::None)) { return nullptr; }

    AAscendMagicScrollLibrary* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    for (TActorIterator<AAscendMagicScrollLibrary> It(World); It; ++It)
    {
        auto* Library = *It;
        if (Library->IsActorBeingDestroyed() || Library->IsHidden() || !Library->IsInRange(Hero)) { continue; }
        const FVector Delta = Library->GetActorLocation() - Hero->GetActorLocation();
        if (FVector::DotProduct(Hero->GetActorForwardVector().GetSafeNormal2D(), Delta.GetSafeNormal2D()) < .1f) { continue; }
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ScrollLibraryInteractSight), false, Hero);
        Query.AddIgnoredActor(Library); // Its own solid stand must not occlude the interaction target.
        if (World->LineTraceSingleByChannel(Hit, Hero->GetActorLocation() + FVector(0, 0, 35),
            Library->GetActorLocation() + FVector(0, 0, 80), ECC_Visibility, Query)) { continue; }
        const double Distance = Delta.SizeSquared();
        if (!Best || Distance < BestDistance - 1. ||
            (FMath::Abs(Distance - BestDistance) <= 1. && Library->GetUniqueID() < Best->GetUniqueID()))
        { Best = Library; BestDistance = Distance; }
    }
    return Best;
}

bool AAscendMagicScrollLibrary::TryInteractFocusedLibrary(const UObject* WorldContextObject)
{
    auto* Library = GetFocusedLibrary(WorldContextObject);
    if (!Library) { return false; }
    auto* Pawn = UGameplayStatics::GetPlayerPawn(WorldContextObject, 0);
    auto* Magic = Pawn ? Pawn->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
    FText Reason;
    if (Magic && Magic->CanConfigure(Reason))
    {
        // Progression libraries are configuration points, never a learning bypass.
        if (auto* Book = Magic->GetSpellbook(); Book && Book->GetCatalog() && !Book->GetCatalog()->bUnlockByDungeonCompletions && !Book->GetCatalog()->bUnlockByLevelDrops)
        { Book->LearnScrolls(Library->ScrollIds); }
        Magic->ToggleSpellbook();
    }
    return true;
}

void AAscendMagicScrollLibrary::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority() || GetNetMode() != NM_Standalone) { return; }
    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        auto* PC = It->Get();
        APawn* Pawn = PC ? PC->GetPawn() : nullptr;
        if (!IsInRange(Pawn)) { continue; }
        if (auto* Magic = Pawn->FindComponentByClass<UAscendMagicScrollComponent>())
        {
            FText Reason;
            if (!Magic->CanConfigure(Reason)) { continue; }
            if (auto* Book = Magic->GetSpellbook(); Book && Book->GetCatalog() && !Book->GetCatalog()->bUnlockByDungeonCompletions && !Book->GetCatalog()->bUnlockByLevelDrops)
            { Book->LearnScrolls(ScrollIds); }
        }
    }
}
