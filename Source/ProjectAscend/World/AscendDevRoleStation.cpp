#include "World/AscendDevRoleStation.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AAscendDevRoleStation::AAscendDevRoleStation()
{
    auto* Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pedestal"));
    SetRootComponent(Base);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
    Base->SetStaticMesh(Cylinder.Object);
    Base->SetWorldScale3D(FVector(.9,.9,.35));
    Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CharacterLabel"));
    Sign->SetupAttachment(Base);
    Sign->SetAbsolute(false,false,true);
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetWorldSize(20);
    Sign->SetRelativeLocation(FVector(0,0,170));
}

void AAscendDevRoleStation::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    Sign->SetText(FText::Format(NSLOCTEXT("Development", "RolePrompt", "{0}\n[E / A]"), Label));
}

bool AAscendDevRoleStation::TryInteract(APlayerController* Controller)
{
    if (!Controller || !Controller->GetPawn() || UGameplayStatics::GetCurrentLevelName(Controller) != TEXT("DevelopmentMap")) return false;
    AAscendDevRoleStation* Nearest = nullptr;
    double Best = FMath::Square(180.);
    for (TActorIterator<AAscendDevRoleStation> It(Controller->GetWorld()); It; ++It)
    {
        const double Distance = FVector::DistSquared(It->GetActorLocation(), Controller->GetPawn()->GetActorLocation());
        if (It->Character && Distance < Best) { Best = Distance; Nearest = *It; }
    }
    return Nearest && Nearest->SelectCharacter(Controller);
}

bool AAscendDevRoleStation::SelectCharacter(APlayerController* Controller) const
{
    auto* Hero = Controller ? Cast<AAscendPlayerCharacter>(Controller->GetPawn()) : nullptr;
    if (!Character || !Hero || !Hero->Elements) return false;
    if (Hero->GetClass() == Character.Get()) return true;
    if (!Hero->Elements->SaveForLevelTravel()) return false;
    UGameplayStatics::OpenLevel(Controller, TEXT("DevelopmentMap"), true,
        FString::Printf(TEXT("DevCharacter=%s"), *Character->GetName()));
    return true;
}
