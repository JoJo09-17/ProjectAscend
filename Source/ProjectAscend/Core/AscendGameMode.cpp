#include "AscendGameMode.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "Engine/GameInstance.h"
#include "World/AscendDevRoleStation.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

UClass* AAscendGameMode::GetDefaultPawnClassForController_Implementation(AController* Controller)
{
    if (Controller && Controller->IsPlayerController() && UGameplayStatics::GetCurrentLevelName(this) == TEXT("DevelopmentMap"))
    {
        const FString Selection = UGameplayStatics::ParseOption(OptionsString, TEXT("DevCharacter"));
        if (!Selection.IsEmpty())
            for (TActorIterator<AAscendDevRoleStation> It(GetWorld()); It; ++It)
                if (It->Character && It->Character->GetName() == Selection) return It->Character.Get();
    }
    auto* Director = AAscendJourneyDirector::FindDirector(this);
    if (Director && Director->Definition && Controller && Controller->IsPlayerController())
    {
        auto* Journey = GetGameInstance()->GetSubsystem<UAscendJourneySubsystem>();
        if (Journey && Journey->LoadOrCreate(Director->Definition))
        {
            if (auto* PawnClass = Director->ResolveProfessionPawn(Journey->GetProfessionId())) { return PawnClass; }
        }
    }
    return Super::GetDefaultPawnClassForController_Implementation(Controller);
}
