// Editor-only ticking runs on the authored actor. Only parameter backups are detached.
#include "GameFramework/Actor.h"
#include "FluidNinjaCppComponent.h"
#if WITH_EDITOR
#include "FluidNinjaPresetAsset.h"
#include "FluidNinjaWaterPreset.h"
#include "FluidNinjaWaterSimulation.h"
#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "TickableEditorObject.h"
#include "LevelEditorViewport.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "NiagaraComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/UnrealType.h"
#include "UObject/StrongObjectPtr.h"

void UFluidNinjaCppComponent::PrepareEditorPreview()
{
    // The manager restores authored parameters before editing, saving and PIE.
    StartupPending = false;
    // Scoped overrides must not replace the values displayed in Actor Details.
    TGuardValue<bool> Enabled(DisableComponent, false);
    TGuardValue<bool> Unblocked(TickBlocker, false);
    TGuardValue<bool> Proximity(ComponentActivatedByPawnProximity, false);
    TGuardValue<FName> FirstTag(Apply1stOutMatToActorsWithTag, NAME_None);
    TGuardValue<FName> SecondTag(Apply2ndOutMatToActorsWithTag, NAME_None);
    TGuardValue<FName> ThirdTag(Apply3rdOutMatToActorsWithTag, NAME_None);
    TGuardValue<FName> NiagaraTag(FeedTaggedActorNiagaraComponent, NAME_None);
    TGuardValue<decltype(SetInternalParamsToMaterialParamCollection)> Collection(SetInternalParamsToMaterialParamCollection, nullptr);
    TGuardValue<bool> Surface(TraceMeshInvisible, false);
    InitializeSimulation();
    GetWorld()->GetLatentActionManager().RemoveActionsForObject(this);
    CompletePainterInputBinding(0);
    CompletePainterStartup(0);
    if (NiagaraBasedPainter)
    {
        NiagaraBasedPainter->SetFlags(RF_Transient | RF_DuplicateTransient | RF_TextExportTransient);
        NiagaraBasedPainter->SetForceSolo(true);
        NiagaraBasedPainter->SetComponentTickEnabled(false);
    }
    SetComponentTickEnabled(false);
}

void UFluidNinjaCppComponent::AdvanceEditorPreview(float DeltaTime, double Time, bool bBrush)
{
    if (!InitDone) return;
    TGuardValue<bool> Enabled(DisableComponent, false);
    TGuardValue<bool> Unblocked(TickBlocker, false);
    TGuardValue<bool> Proximity(ComponentActivatedByPawnProximity, false);
    TGuardValue<bool> Interaction(InteractionVolumeIsPresent, false);
    TGuardValue<decltype(WorldSpaceOffset)> OffsetDelegate(WorldSpaceOffset, decltype(WorldSpaceOffset){});
    BeginActorInputCollection();
    if (bBrush)
    {
        const FVector2D Previous(0.5 + 0.22 * FMath::Cos(Time - DeltaTime), 0.5 + 0.22 * FMath::Sin(Time - DeltaTime));
        const FVector2D Current(0.5 + 0.22 * FMath::Cos(Time), 0.5 + 0.22 * FMath::Sin(Time));
        InjectTrackedLineUV(Previous, Current, BrushSize * TraceMeshSizeCoeff * 0.5, BrushStrength, 1);
        HitValid = true;
    }
    StepSimulation(DeltaTime);
    // Editor worlds do not run the game's latent action scheduler.
    GetWorld()->GetLatentActionManager().RemoveActionsForObject(this);
    if (!UsesWaterSolver()) ApplyDelayedSimulationSpeed(0);
    if (NiagaraBasedPainter) NiagaraBasedPainter->AdvanceSimulation(1, DeltaTime);
}

void UFluidNinjaCppComponent::ReleaseEditorPreview()
{
    if (GetWorld()) GetWorld()->GetLatentActionManager().RemoveActionsForObject(this);
    if (NiagaraBasedPainter)
    {
        GetOwner()->RemoveInstanceComponent(NiagaraBasedPainter);
        NiagaraBasedPainter->DestroyComponent(); NiagaraBasedPainter = nullptr;
    }
    RenderTargetsMap.Reset(); PendingInjections.Reset(); InitDone = false;
    WaterSimulation = nullptr;
    LastPainterTrackIds.Reset(); StartupPending = false; CustomTickStarted = false;
    ActorInputCollection = false; LODInitialized = false; LODElapsed = 0;
}

class FFluidNinjaEditorPreviewManager final : public FTickableEditorObject
{
    struct FPreview
    {
        TWeakObjectPtr<UFluidNinjaCppComponent> Component;
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        TStrongObjectPtr<UFluidNinjaCppComponent> Parameters;
        TStrongObjectPtr<UStaticMeshComponent> MeshParameters;
        FTransform RelativeTransform;
        bool AbsoluteLocation = false, AbsoluteRotation = false, AbsoluteScale = false;
        bool Visible = false, Overlaps = false, TickEnabled = false;
        float TickInterval = 0;
        int32 SortPriority = 0;
        ECollisionEnabled::Type CollisionEnabled = ECollisionEnabled::NoCollision;
        ECollisionChannel ObjectType = ECC_WorldStatic;
        FCollisionResponseContainer Responses;
        double Elapsed = 0;
        double Accumulator = 0;
    };
    TMap<TWeakObjectPtr<UFluidNinjaCppComponent>, FPreview> Previews;
    FDelegateHandle BeginPIE, EndPIE, SaveWorld, SavedWorld, PropertyChanged, PrePropertyChanged, WorldCleanup;
    bool bSuspendPIE = false;
    bool bSuspendSave = false;
    bool bRebuild = false;
    bool bBusy = false;

    static void CopyParameters(UObject* Source, UObject* Target)
    {
        for (TFieldIterator<FProperty> It(UFluidNinjaCppComponent::StaticClass()); It; ++It)
            // Back up only FluidNinja data, never engine registration/ownership state.
            if (It->GetOwnerClass() &&
                It->GetOwnerClass()->IsChildOf(UFluidNinjaOriginalComponentParameters::StaticClass()) &&
                !It->HasAnyPropertyFlags(CPF_EditorOnly))
                It->CopyCompleteValue_InContainer(Target, Source);
    }

    void Remove(TWeakObjectPtr<UFluidNinjaCppComponent> Source, FPreview& Preview)
    {
        if (UFluidNinjaCppComponent* Original = Source.Get())
        {
            Original->bEditorPreviewRunning = false;
            Original->EditorPreviewDensity = nullptr;
        }
        if (UFluidNinjaCppComponent* Component = Preview.Component.Get())
        {
            Component->ReleaseEditorPreview();
            CopyParameters(Preview.Parameters.Get(), Component);
            Component->SetComponentTickInterval(Preview.TickInterval);
            Component->SetComponentTickEnabled(Preview.TickEnabled);
        }
        if (UStaticMeshComponent* Mesh = Preview.Mesh.Get())
        {
            FProperty* Materials = FindFProperty<FProperty>(UStaticMeshComponent::StaticClass(), TEXT("OverrideMaterials"));
            Materials->CopyCompleteValue_InContainer(Mesh, Preview.MeshParameters.Get());
            Mesh->SetAbsolute(Preview.AbsoluteLocation, Preview.AbsoluteRotation, Preview.AbsoluteScale);
            Mesh->SetRelativeTransform(Preview.RelativeTransform);
            Mesh->SetVisibility(Preview.Visible);
            Mesh->SetGenerateOverlapEvents(Preview.Overlaps);
            Mesh->SetCollisionEnabled(Preview.CollisionEnabled);
            Mesh->SetCollisionObjectType(Preview.ObjectType);
            Mesh->SetCollisionResponseToChannels(Preview.Responses);
            Mesh->SetTranslucentSortPriority(Preview.SortPriority);
            Mesh->MarkRenderStateDirty();
        }
    }

    FPreview Create(UFluidNinjaCppComponent* Source)
    {
        FPreview Result;
        UFluidNinjaCppComponent* Component = Source;
        UStaticMeshComponent* Mesh = Source->ResolveTraceMesh();
        Result.Component = Component; Result.Mesh = Mesh;
        // Unregistered data backups, not preview components or actors in the world.
        Result.Parameters.Reset(NewObject<UFluidNinjaCppComponent>(GetTransientPackage(), NAME_None, RF_Transient));
        Result.MeshParameters.Reset(NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient));
        CopyParameters(Component, Result.Parameters.Get());
        FindFProperty<FProperty>(UStaticMeshComponent::StaticClass(), TEXT("OverrideMaterials"))->CopyCompleteValue_InContainer(Result.MeshParameters.Get(), Mesh);
        Result.RelativeTransform = Mesh->GetRelativeTransform();
        Result.AbsoluteLocation = Mesh->IsUsingAbsoluteLocation();
        Result.AbsoluteRotation = Mesh->IsUsingAbsoluteRotation();
        Result.AbsoluteScale = Mesh->IsUsingAbsoluteScale();
        Result.Visible = Mesh->IsVisible(); Result.Overlaps = Mesh->GetGenerateOverlapEvents();
        Result.CollisionEnabled = Mesh->GetCollisionEnabled(); Result.ObjectType = Mesh->GetCollisionObjectType();
        Result.Responses = Mesh->GetCollisionResponseToChannels(); Result.SortPriority = Mesh->TranslucencySortPriority;
        Result.TickEnabled = Component->IsComponentTickEnabled(); Result.TickInterval = Component->GetComponentTickInterval();
        Component->TraceMeshComponent = Mesh;
        Component->PrepareEditorPreview();
        Source->bEditorPreviewRunning = Component->InitDone;
        Source->EditorPreviewSteps = 0;
        Source->EditorPreviewDensity = Component->GetDensityRenderTarget();
        return Result;
    }

    static bool AffectsPreview(UObject* Object)
    {
        if (!Object || Object->HasAnyFlags(RF_Transient)) return false;
        if (Object->IsA<UFluidNinjaCppComponent>() || Object->IsA<UFluidNinjaPresetAsset>() || Object->IsA<UFluidNinjaWaterPreset>()) return true;
        AActor* Owner = Cast<AActor>(Object);
        if (!Owner) Owner = Object->GetTypedOuter<AActor>();
        return Owner && !Owner->HasAnyFlags(RF_Transient) && Owner->FindComponentByClass<UFluidNinjaCppComponent>();
    }

public:
    FFluidNinjaEditorPreviewManager()
    {
        BeginPIE = FEditorDelegates::PreBeginPIE.AddLambda([this](bool){ bSuspendPIE = true; Clear(); });
        EndPIE = FEditorDelegates::EndPIE.AddLambda([this](bool){ bSuspendPIE = false; });
        SaveWorld = FEditorDelegates::PreSaveWorldWithContext.AddLambda([this](UWorld*, FObjectPreSaveContext){ bSuspendSave = true; Clear(); });
        SavedWorld = FEditorDelegates::PostSaveWorldWithContext.AddLambda([this](UWorld*, FObjectPostSaveContext){ bSuspendSave = false; });
        WorldCleanup = FWorldDelegates::OnWorldCleanup.AddLambda([this](UWorld*, bool, bool){ Clear(); });
        PrePropertyChanged = FCoreUObjectDelegates::OnPreObjectPropertyChanged.AddLambda(
            [this](UObject* Object, const FEditPropertyChain&)
            {
                if (!bBusy && AffectsPreview(Object))
                    Clear(); // Restore authored values BEFORE applying the user's edit.
            });
        PropertyChanged = FCoreUObjectDelegates::OnObjectPropertyChanged.AddLambda(
            [this](UObject* Object, FPropertyChangedEvent& Change)
            {
                if (bBusy || !Object || Object->HasAnyFlags(RF_Transient)) return;
                if (UFluidNinjaCppComponent* Source = Cast<UFluidNinjaCppComponent>(Object))
                    if (Source->bEnableEditorPreview && Change.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UFluidNinjaCppComponent, bEnableEditorPreview) && GEditor)
                        for (FLevelEditorViewportClient* View : GEditor->GetLevelViewportClients())
                            if (View && View->GetWorld() == Source->GetWorld()) View->SetRealtime(true);
                if (AffectsPreview(Object))
                    bRebuild = true;
            });
    }
    ~FFluidNinjaEditorPreviewManager()
    {
        FEditorDelegates::PreBeginPIE.Remove(BeginPIE);
        FEditorDelegates::EndPIE.Remove(EndPIE);
        FEditorDelegates::PreSaveWorldWithContext.Remove(SaveWorld);
        FEditorDelegates::PostSaveWorldWithContext.Remove(SavedWorld);
        FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChanged);
        FCoreUObjectDelegates::OnPreObjectPropertyChanged.Remove(PrePropertyChanged);
        FWorldDelegates::OnWorldCleanup.Remove(WorldCleanup);
        Clear();
    }
    void Clear()
    {
        TGuardValue<bool> Guard(bBusy, true);
        for (auto& Pair : Previews) Remove(Pair.Key, Pair.Value);
        Previews.Reset();
    }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(FluidNinjaEditorPreview, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { return !IsRunningCommandlet() && GEditor && !IsGarbageCollecting(); }
    virtual void Tick(float DeltaTime) override
    {
        if (bBusy) return;
        TGuardValue<bool> Guard(bBusy, true);
        if (bSuspendSave || bSuspendPIE || GEditor->PlayWorld) { Clear(); return; }
        if (bRebuild) { Clear(); bRebuild = false; }
        // Blueprint component viewports have their own EditorPreview world.
        // Only worlds with an active realtime viewport may drive a preview.
        TSet<UWorld*> RealtimeWorlds;
        for (FEditorViewportClient* View : GEditor->GetAllViewportClients())
            if (View && View->IsRealtime())
                if (UWorld* World = View->GetWorld(); World &&
                    (World->WorldType == EWorldType::Editor || World->WorldType == EWorldType::EditorPreview))
                    RealtimeWorlds.Add(World);
        for (auto It = Previews.CreateIterator(); It; ++It)
        {
            UFluidNinjaCppComponent* Source = It.Key().Get();
            if (!Source || !Source->IsRegistered() || !RealtimeWorlds.Contains(Source->GetWorld()) || !Source->bEnableEditorPreview || Source->DisableComponent || Source->ResolveTraceMesh() != It.Value().Mesh.Get())
            {
                Remove(It.Key(), It.Value()); It.RemoveCurrent();
            }
        }
        TArray<UFluidNinjaCppComponent*> Sources;
        for (UWorld* World : RealtimeWorlds)
        {
            for (TActorIterator<AActor> It(World); It; ++It)
            {
                if (It->IsTemplate() || (World->WorldType != EWorldType::EditorPreview && It->HasAnyFlags(RF_Transient))) continue;
                TInlineComponentArray<UFluidNinjaCppComponent*> Components(*It);
                for (UFluidNinjaCppComponent* Component : Components)
                    if (Component->IsRegistered() && !Component->IsTemplate() && Component->bEnableEditorPreview && !Component->DisableComponent)
                        Sources.Add(Component);
            }
        }
        for (UFluidNinjaCppComponent* Source : Sources)
        {
            const TWeakObjectPtr<UFluidNinjaCppComponent> Key(Source);
            if (!Previews.Contains(Key))
            {
                UStaticMeshComponent* Mesh = Source->ResolveTraceMesh();
                if (!IsValid(Mesh) || !Mesh->IsRegistered()) continue;
                bool bAlreadyDriven = false;
                for (const auto& Pair : Previews)
                    if (Pair.Value.Mesh.Get() == Mesh) { bAlreadyDriven = true; break; }
                if (bAlreadyDriven) continue; // Two solvers must not overwrite the same mesh.
                Previews.Add(Key, Create(Source));
            }
            FPreview& State = Previews.FindChecked(Key);
            UFluidNinjaCppComponent* Component = State.Component.Get();
            if (!Component || !Source->bEditorPreviewRunning) continue;
            State.Accumulator += FMath::Min(DeltaTime, 0.1f);
            const double Step = 1.0 / FMath::Clamp(Source->EditorPreviewFPS, 1, 60);
            if (State.Accumulator < Step) continue;
            State.Accumulator = FMath::Fmod(State.Accumulator, Step);
            State.Elapsed += Step;
            Component->AdvanceEditorPreview(Step, State.Elapsed, Source->bEditorPreviewBrush);
            ++Source->EditorPreviewSteps;
        }
    }
};

static TUniquePtr<FFluidNinjaEditorPreviewManager> Manager;
void StartFluidNinjaEditorPreview() { if (!IsRunningCommandlet()) Manager = MakeUnique<FFluidNinjaEditorPreviewManager>(); }
void StopFluidNinjaEditorPreview() { Manager.Reset(); }
#endif
