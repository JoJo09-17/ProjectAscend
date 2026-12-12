#include "AscendWindWorldSubsystem.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NiagaraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

bool UAscendWindWorldSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->GetNetMode() != NM_DedicatedServer &&
        (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE || World->WorldType == EWorldType::Editor);
}

void UAscendWindWorldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (InWorld.GetNetMode() == NM_DedicatedServer) { return; }
    // Editor preview actors are implementation details, never authored fields.
    for (TActorIterator<AAscendWindFieldActor> It(&InWorld); It; ++It)
        if (It->HasAnyFlags(RF_Transient)) It->Destroy();
    ActiveField = nullptr;
    EnsureActiveField();
    UpdateManagedBounds();
    if (IsValid(ActiveField.Get()) && IsValid(ActiveField->Field.Get()))
        ActiveField->Field->DiscoverNiagaraConsumers();
    for (TActorIterator<AAscendWindMotorActor> It(&InWorld); It; ++It) BindPresetNiagara(*It);
}

void UAscendWindWorldSubsystem::BindPresetNiagara(AAscendWindMotorActor* MotorActor)
{
    if (!IsValid(MotorActor) || !IsValid(ActiveField.Get()) || !IsValid(ActiveField->Field.Get())) return;
    TArray<UNiagaraComponent*> Visuals;
    MotorActor->GetComponents<UNiagaraComponent>(Visuals);
    for (UNiagaraComponent* Visual : Visuals)
        if (IsValid(Visual)) ActiveField->Field->BindNiagara(Visual);
}

void UAscendWindWorldSubsystem::RegisterMotor(UAscendWindMotorComponent* Motor)
{
    if (IsValid(Motor)) { Motors.AddUnique(Motor); }
}

void UAscendWindWorldSubsystem::UnregisterMotor(UAscendWindMotorComponent* Motor)
{
    Motors.Remove(Motor);
}

void UAscendWindWorldSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UWorld* World = GetWorld();
    if (!World || !World->PersistentLevel || World->bIsTearingDown) return;
    Motors.RemoveAll([](const TWeakObjectPtr<UAscendWindMotorComponent>& Motor) { return !Motor.IsValid(); });
    DiscoveryElapsed += DeltaTime;
    if (DiscoveryElapsed >= 1.f || !IsValid(ActiveField.Get()))
    {
        DiscoveryElapsed = 0.f;
        EnsureActiveField();
    }
    UpdateManagedBounds();
}

void UAscendWindWorldSubsystem::EnsureActiveField()
{
    UWorld* World = GetWorld();
    if (!World || World->bIsTearingDown) return;
    // Existing explicitly authored fields keep their settings and take priority.
    for (TActorIterator<AAscendWindFieldActor> It(World); It; ++It)
    {
        if (It->HasAnyFlags(RF_Transient)) continue;
        if (bManagedField && IsValid(ActiveField.Get()) && ActiveField != *It) ActiveField->Destroy();
        ActiveField = *It;
        bManagedField = false;
        return;
    }
    if (IsValid(ActiveField.Get())) return;
    if (!World->IsGameWorld() && Motors.IsEmpty()) return;
    FActorSpawnParameters Parameters;
    Parameters.ObjectFlags |= RF_Transient | RF_DuplicateTransient | RF_TextExportTransient;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
#if WITH_EDITOR
    Parameters.bHideFromSceneOutliner = true;
    Parameters.bTemporaryEditorActor = !World->IsGameWorld();
#endif
    ActiveField = World->SpawnActor<AAscendWindFieldActor>(FVector::ZeroVector, FRotator::ZeroRotator, Parameters);
    bManagedField = IsValid(ActiveField.Get());
    if (bManagedField) ActiveField->Field->EnvironmentWind = FVector(110,35,0);
}

void UAscendWindWorldSubsystem::UpdateManagedBounds()
{
    if (!bManagedField || !IsValid(ActiveField.Get()) || !ActiveField->Field) return;
    FBox Bounds(ForceInit);
    for (const TWeakObjectPtr<UAscendWindMotorComponent>& WeakMotor : Motors)
    {
        UAscendWindMotorComponent* Motor = WeakMotor.Get();
        if (!Motor || !Motor->bEnabled) continue;
        Bounds += Motor->GetManagedFieldBounds();
    }
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        if (APawn* Pawn = PC->GetPawn()) Bounds += Pawn->GetActorLocation();
    if (!Bounds.IsValid) Bounds = FBox(FVector(-1600), FVector(1600));
    UAscendWindFieldComponent* Field = ActiveField->Field;
    const FVector Size = Bounds.GetSize();
    Field->WorldSize = FVector(
        FMath::Max(3200.0, FMath::CeilToDouble(Size.X / 800.0) * 800.0),
        FMath::Max(3200.0, FMath::CeilToDouble(Size.Y / 800.0) * 800.0),
        FMath::Max(3200.0, FMath::CeilToDouble(Size.Z / 800.0) * 800.0));
    Field->GridResolution = FIntVector(
        FMath::Clamp(FMath::CeilToInt(Field->WorldSize.X / 100.0),32,128),
        FMath::Clamp(FMath::CeilToInt(Field->WorldSize.Y / 100.0),32,128),
        FMath::Clamp(FMath::CeilToInt(Field->WorldSize.Z / 100.0),16,48));
    Field->SetFieldCenter(Bounds.GetCenter());
}
