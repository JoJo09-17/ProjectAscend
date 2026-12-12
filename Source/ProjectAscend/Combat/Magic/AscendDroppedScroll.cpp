#include "Combat/Magic/AscendDroppedScroll.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AAscendDroppedScroll::AAscendDroppedScroll()
{
    Scene = CreateDefaultSubobject<USceneComponent>(TEXT("Scene")); RootComponent = Scene;
    Parchment = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Parchment"));
    TopRoll = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopRoll"));
    BottomRoll = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BottomRoll"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    for (auto* Mesh : {Parchment.Get(), TopRoll.Get(), BottomRoll.Get()})
    { Mesh->SetupAttachment(Scene); Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->SetCastShadow(true); }
    Parchment->SetStaticMesh(Cube.Object); Parchment->SetRelativeScale3D(FVector(.42,.30,.025));
    TopRoll->SetStaticMesh(Cylinder.Object); BottomRoll->SetStaticMesh(Cylinder.Object);
    for (auto* Roll : {TopRoll.Get(), BottomRoll.Get()})
    { Roll->SetRelativeRotation(FRotator(90,0,0)); Roll->SetRelativeScale3D(FVector(.07,.07,.48)); }
    TopRoll->SetRelativeLocation(FVector(0,16,0)); BottomRoll->SetRelativeLocation(FVector(0,-16,0));
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label")); Label->SetupAttachment(Scene);
    Label->SetRelativeLocation(FVector(0,0,40)); Label->SetWorldSize(16); Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetText(FText::FromString(TEXT("SCROLL\n[E] / [A] Pick up")));
}

void AAscendDroppedScroll::InitializeScroll(UAscendSpellbookSubsystem* InBook, UAscendMagicScrollDefinition* InScroll)
{
    Book = InBook; Scroll = InScroll;
    FLinearColor Color(1.f,.72f,.18f);
    if (Scroll) switch (Scroll->Element)
    {
        case EAscendElement::Wind: Color=FLinearColor(.2f,1.f,.6f); break;
        case EAscendElement::Water: Color=FLinearColor(.15f,.6f,1.f); break;
        case EAscendElement::Fire: Color=FLinearColor(1.f,.25f,.06f); break;
        case EAscendElement::Thunder: Color=FLinearColor(.65f,.3f,1.f); break;
        default: break;
    }
    Label->SetTextRenderColor(Color.ToFColor(true));
    for (auto* Mesh : {TopRoll.Get(), BottomRoll.Get()})
        if (auto* Material = Mesh->CreateAndSetMaterialInstanceDynamic(0))
        { Material->SetVectorParameterValue(TEXT("Color"),Color); }
}

AAscendDroppedScroll* AAscendDroppedScroll::FindFocused(const UObject* Context)
{
    auto* PC = UGameplayStatics::GetPlayerController(Context,0);
    auto* Hero = PC ? Cast<AAscendCharacterBase>(PC->GetPawn()) : nullptr;
    if (!PC || !PC->IsLocalController() || PC->IsPaused() || !Hero || Hero->IsDead() || Hero->IsStaggered()) return nullptr;
    if (const auto* Director = AAscendJourneyDirector::FindDirector(Context);
        Director && (Director->IsTravelling() || Director->GetMenu()!=EAscendJourneyMenu::None)) return nullptr;
    AAscendDroppedScroll* Best=nullptr; double Distance=MAX_dbl;
    for (TActorIterator<AAscendDroppedScroll> It(Hero->GetWorld()); It; ++It)
    {
        auto* Item=*It;
        if (!Item->Scroll || !Item->Book || Item->IsActorBeingDestroyed() || Item->IsHidden()) continue;
        const double D=FVector::DistSquared(Hero->GetActorLocation(),Item->GetActorLocation());
        if (D>FMath::Square(Item->PickupRadius) || D>=Distance) continue;
        FHitResult Hit; FCollisionQueryParams Query(SCENE_QUERY_STAT(ScrollPickupSight),false,Hero); Query.AddIgnoredActor(Item);
        if (Hero->GetWorld()->LineTraceSingleByChannel(Hit,Hero->GetActorLocation(),Item->GetActorLocation(),ECC_Visibility,Query)) continue;
        Best=Item; Distance=D;
    }
    return Best;
}

bool AAscendDroppedScroll::TryCollect(APawn* Player)
{
    if (!Player || FindFocused(Player)!=this || !Book || !HasAuthority()) return false;
    auto* Magic=Player->FindComponentByClass<UAscendMagicScrollComponent>();
    return Magic && Magic->GetSpellbook()==Book && Book->CollectWorldScroll(this);
}

bool AAscendDroppedScroll::TryInteract(const UObject* Context)
{
    auto* Item=FindFocused(Context); if (!Item) return false;
    Item->TryCollect(UGameplayStatics::GetPlayerPawn(Context,0));
    return true; // Consume A even when save fails; leave the item for retry.
}
