#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindWorldSubsystem.h"

AAscendWindFieldActor::AAscendWindFieldActor()
{
    Field = CreateDefaultSubobject<UAscendWindFieldComponent>(TEXT("WindField"));
    RootComponent = Field;
    SetActorEnableCollision(false);
}

AAscendWindMotorActor::AAscendWindMotorActor()
{
    Motor = CreateDefaultSubobject<UAscendWindMotorComponent>(TEXT("WindMotor"));
    RootComponent = Motor;
    SetActorEnableCollision(false);
}

void AAscendWindMotorActor::BeginPlay()
{
    Super::BeginPlay();
    if (UWorld* World = GetWorld())
        if (UAscendWindWorldSubsystem* Registry = World->GetSubsystem<UAscendWindWorldSubsystem>())
            Registry->BindPresetNiagara(this);
}
