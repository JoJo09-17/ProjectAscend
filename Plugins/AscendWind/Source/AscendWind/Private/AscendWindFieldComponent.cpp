#include "AscendWindFieldComponent.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindRenderer.h"
#include "AscendWindNiagaraDataInterface.h"
#include "Engine/TextureRenderTargetVolume.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/TextureRenderTarget.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/MeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "RenderingThread.h"
#include "UnrealClient.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"
#if WITH_EDITOR
#include "UObject/ObjectSaveContext.h"
#endif

static TAutoConsoleVariable<int32> CVarWindEnabled(TEXT("r.Wind.Enabled"), 1, TEXT("Master local wind field switch."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarWindInjection(TEXT("r.Wind.Injection"), 1, TEXT("Enable wind motor injection."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarWindSimulation(TEXT("r.Wind.Simulation"), 1, TEXT("Enable advection and diffusion."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarWindScrolling(TEXT("r.Wind.Scrolling"), 1, TEXT("Enable rolling volume updates."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarWindPreview(TEXT("r.Wind.Preview"), 1, TEXT("Write the 2D slice atlas."), ECVF_Default);
static TAutoConsoleVariable<int32> CVarWindDebugWireframe(TEXT("r.Wind.DebugWireframe"), 0, TEXT("Draw wind bounds and registered motor shapes."), ECVF_Default);

UAscendWindFieldComponent::UAscendWindFieldComponent()
{
    static ConstructorHelpers::FObjectFinderOptional<UMaterialParameterCollection> DefaultCoordinates(TEXT("/Game/Combat/Wind/MPC_WindField.MPC_WindField"));
    CoordinateCollection = DefaultCoordinates.Get();
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    bTickInEditor = true;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    bHiddenInGame = true;
}

FBoxSphereBounds UAscendWindFieldComponent::CalcBounds(const FTransform& LocalToWorld) const
{
    return FBoxSphereBounds(FBox(GridMin, GridMin + WorldSize));
}

FVector UAscendWindFieldComponent::ResolveCenter() const
{
    if (bUseManualCenter) { return ManualCenter; }
    if (IsValid(FollowActor)) { return FollowActor->GetActorLocation(); }
    if (const UWorld* World = GetWorld())
    {
        if (const APlayerController* PC = World->GetFirstPlayerController())
        {
            if (const APawn* Pawn = PC->GetPawn()) { return Pawn->GetActorLocation(); }
            if (PC->PlayerCameraManager) { return PC->PlayerCameraManager->GetCameraLocation(); }
        }
    }
    return GetComponentLocation();
}

void UAscendWindFieldComponent::SetFieldCenter(FVector Center)
{
    bUseManualCenter = true;
    ManualCenter = Center;
}

void UAscendWindFieldComponent::SetFollowActor(AActor* Actor)
{
    FollowActor = Actor;
    bUseManualCenter = false;
}

void UAscendWindFieldComponent::EnsureTargets()
{
    if (GetWorld() && GetWorld()->GetNetMode() == NM_DedicatedServer) { return; }
    GridResolution.X = FMath::Max(1, FMath::DivideAndRoundUp(GridResolution.X, 8)) * 8;
    GridResolution.Y = FMath::Max(1, FMath::DivideAndRoundUp(GridResolution.Y, 8)) * 8;
    GridResolution.Z = FMath::Max(1, FMath::DivideAndRoundUp(GridResolution.Z, 8)) * 8;
    WorldSize.X = FMath::Max(WorldSize.X, 8.0);
    WorldSize.Y = FMath::Max(WorldSize.Y, 8.0);
    WorldSize.Z = FMath::Max(WorldSize.Z, 8.0);
    const auto NeedsVolume = [&](UTextureRenderTargetVolume* RT) { return !RT || RT->SizeX != GridResolution.X || RT->SizeY != GridResolution.Y || RT->SizeZ != GridResolution.Z; };
    if (NeedsVolume(WindVolume) || NeedsVolume(ScratchVolume))
    {
        WindVolume = NewObject<UTextureRenderTargetVolume>(this);
        ScratchVolume = NewObject<UTextureRenderTargetVolume>(this);
        for (UTextureRenderTargetVolume* RT : { WindVolume.Get(), ScratchVolume.Get() })
        {
            RT->bSupportsUAV = true;
            RT->Init(GridResolution.X, GridResolution.Y, GridResolution.Z, PF_FloatRGBA);
            RT->UpdateResourceImmediate(true);
        }
        bInitialized = false;
    }
    const int32 PreviewWidth = GridResolution.X * GridResolution.Z;
    if (!SlicePreview || SlicePreview->SizeX != PreviewWidth || SlicePreview->SizeY != GridResolution.Y)
    {
        SlicePreview = NewObject<UTextureRenderTarget2D>(this);
        SlicePreview->bSupportsUAV = true;
        SlicePreview->InitCustomFormat(PreviewWidth, GridResolution.Y, PF_FloatRGBA, true);
        SlicePreview->UpdateResourceImmediate(true);
    }
    if (!NiagaraInterface) { NiagaraInterface = NewObject<UAscendWindNiagaraDataInterface>(this); }
    NiagaraInterface->Texture = WindVolume;
}

void UAscendWindFieldComponent::OnRegister()
{
    Super::OnRegister();
    if (!IsTemplate())
    {
        SetComponentTickEnabled(GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer);
        EnsureTargets();
#if WITH_EDITOR
        if (GetWorld() && GetWorld()->WorldType == EWorldType::Editor)
        {
            FCoreUObjectDelegates::OnObjectPreSave.RemoveAll(this);
            FCoreUObjectDelegates::OnObjectPreSave.AddUObject(this, &UAscendWindFieldComponent::OnEditorObjectPreSave);
        }
#endif
    }
}

void UAscendWindFieldComponent::OnUnregister()
{
#if WITH_EDITOR
    FCoreUObjectDelegates::OnObjectPreSave.RemoveAll(this);
    RestoreEditorPreviewMaterials();
#endif
    Super::OnUnregister();
}

void UAscendWindFieldComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
#if WITH_EDITOR
    if (GetWorld() && GetWorld()->WorldType == EWorldType::Editor && !bPreviewInEditor)
    {
        RestoreEditorPreviewMaterials();
        return;
    }
#endif
    NiagaraDiscoveryElapsed += DeltaTime;
    if (NiagaraDiscoveryElapsed >= 1.f)
    {
        NiagaraDiscoveryElapsed = 0.f;
        if (GetWorld() && GetWorld()->IsGameWorld()) DiscoverNiagaraConsumers();
        DiscoverMaterialConsumers();
    }
    UpdateFieldOnce(DeltaTime);
}

void UAscendWindFieldComponent::UpdateFieldOnce(float DeltaTime)
{
    UWorld* World = GetWorld();
    if (!World || World->GetNetMode() == NM_DedicatedServer || !CVarWindEnabled.GetValueOnGameThread()) { return; }
    UTextureRenderTargetVolume* PreviousVolume = bInitialized ? WindVolume.Get() : nullptr;
    const FVector PreviousMin = GridMin;
    EnsureTargets();
    if (!WindVolume || !ScratchVolume || !SlicePreview) { return; }

    const FVector CellSize = WorldSize / FVector(GridResolution);
    const FVector Desired = ResolveCenter() - WorldSize * .5;
    const FVector NewGridMin(
        FMath::FloorToDouble(Desired.X / CellSize.X) * CellSize.X,
        FMath::FloorToDouble(Desired.Y / CellSize.Y) * CellSize.Y,
        FMath::FloorToDouble(Desired.Z / CellSize.Z) * CellSize.Z);
    FVector ShiftCells = FVector::ZeroVector;
    if (bInitialized && CVarWindScrolling.GetValueOnGameThread())
    {
        const FVector RawShift = (NewGridMin - GridMin) / CellSize;
        ShiftCells = FVector(FMath::RoundToDouble(RawShift.X), FMath::RoundToDouble(RawShift.Y), FMath::RoundToDouble(RawShift.Z));
    }
    if (!bInitialized || CVarWindScrolling.GetValueOnGameThread()) { GridMin = NewGridMin; }
    if (NiagaraInterface) { NiagaraInterface->SetBounds(GridMin, GridMin + WorldSize); }
    if (CoordinateCollection) { UpdateMaterialCoordinates(CoordinateCollection); }
    for (int32 I = MaterialConsumers.Num() - 1; I >= 0; --I)
    {
        if (UMaterialInstanceDynamic* Material = MaterialConsumers[I].Material.Get())
        {
            Material->SetTextureParameterValue(MaterialConsumers[I].TextureParameter, WindVolume);
            Material->SetVectorParameterValue(TEXT("WindGridMin"), FLinearColor(GridMin));
            Material->SetVectorParameterValue(TEXT("WindGridSize"), FLinearColor(WorldSize));
            Material->SetVectorParameterValue(TEXT("WindEnvironmentWind"), FLinearColor(EnvironmentWind));
        }
        else { MaterialConsumers.RemoveAtSwap(I); }
    }
    for (int32 I = NiagaraConsumers.Num() - 1; I >= 0; --I)
    {
        if (UNiagaraComponent* Niagara = NiagaraConsumers[I].Get())
        {
            SyncNiagaraInterface(Niagara);
            Niagara->SetVariableObject(TEXT("User.WindVolume"), WindVolume);
            Niagara->SetVariableVec3(TEXT("User.WindGridMin"), GridMin);
            Niagara->SetVariableVec3(TEXT("User.WindGridSize"), WorldSize);
            Niagara->SetVariableVec3(TEXT("User.WindGridDimensions"), FVector(GridResolution));
        }
        else { NiagaraConsumers.RemoveAtSwap(I); }
    }
    const bool bShift = bInitialized && !ShiftCells.IsNearlyZero();
    const float ClampedDt = FMath::Clamp(DeltaTime, 0.f, .05f);
    FAscendWindFrame Frame;
    // Resizing for a travelling motor must not erase the air it just stirred.
    if (PreviousVolume && (PreviousVolume != WindVolume.Get() || !PreviousCellSize.Equals(CellSize)))
    {
        Frame.History = PreviousVolume->GameThread_GetRenderTargetResource()->GetRenderTargetTexture();
        Frame.HistoryMin = FVector3f(PreviousMin);
        Frame.HistoryCellSize = FVector3f(PreviousCellSize);
    }
    PreviousCellSize = CellSize;
    Frame.GridSize = GridResolution;
    Frame.GridMin = FVector3f(GridMin);
    Frame.CellSize = FVector3f(CellSize);
    Frame.EnvironmentWind = FVector3f(EnvironmentWind);
    Frame.ShiftCells = FVector3f(ShiftCells);
    Frame.DeltaSeconds = ClampedDt;
    const double K = FMath::Max(0.f, Diffusivity) * ClampedDt;
    Frame.DiffusionFactors = FVector3f(
        static_cast<float>(K / FMath::Max(1.0, CellSize.X * CellSize.X)),
        static_cast<float>(K / FMath::Max(1.0, CellSize.Y * CellSize.Y)),
        static_cast<float>(K / FMath::Max(1.0, CellSize.Z * CellSize.Z)));
    Frame.PreviewVelocityScale = PreviewVelocityScale;
    Frame.PreviewMode = bPreviewMagnitude ? 1u : 0u;
    Frame.bInitialize = !bInitialized || (bShift && (FMath::Abs(ShiftCells.X) >= GridResolution.X || FMath::Abs(ShiftCells.Y) >= GridResolution.Y || FMath::Abs(ShiftCells.Z) >= GridResolution.Z));
    Frame.bShift = bShift && !Frame.bInitialize;
    Frame.bInjection = CVarWindInjection.GetValueOnGameThread() != 0;
    Frame.bSimulation = CVarWindSimulation.GetValueOnGameThread() != 0;
    Frame.bPreview = bUpdatePreview && CVarWindPreview.GetValueOnGameThread() != 0;
    bInitialized = true;

    const FBox GridBounds(GridMin, GridMin + WorldSize);
    if (const UAscendWindWorldSubsystem* Registry = World->GetSubsystem<UAscendWindWorldSubsystem>())
    {
        TArray<FAscendWindMotorGPU> Waves, Blockers;
        for (const TWeakObjectPtr<UAscendWindMotorComponent>& WeakMotor : Registry->GetMotors())
        {
            UAscendWindMotorComponent* Motor = WeakMotor.Get();
            if (!IsValid(Motor)) { continue; }
            const float ConservativeRadius = Motor->GetConservativeRadius();
            if (!GridBounds.ExpandBy(ConservativeRadius).IsInsideOrOn(Motor->GetComponentLocation())) { continue; }
            FAscendWindMotorGPU GPU;
            if (Motor->BuildGPUData(GPU, World->GetTimeSeconds(), ClampedDt))
            {
                if (Motor->GetEffectiveType() == EAscendWindMotorType::Blocker) { Blockers.Add(GPU); }
                else if (Motor->GetEffectiveType() == EAscendWindMotorType::Wave) { Waves.Add(GPU); }
                else { Frame.Motors.Add(GPU); }
            }
        }
        // Ambient waves first, interactive impulses next, blockers last.
        Waves.Append(Frame.Motors); Frame.Motors = MoveTemp(Waves);
        Frame.Motors.Append(Blockers);
    }
    LastMotorCount = Frame.Motors.Num();
    if (CVarWindDebugWireframe.GetValueOnGameThread())
    {
        DrawDebugBox(World, GridBounds.GetCenter(), GridBounds.GetExtent(), FColor::Cyan, false, 0.f, 0, 2.f);
        for (const FAscendWindMotorGPU& M : Frame.Motors)
        {
            const FVector P(M.PositionRadius.X, M.PositionRadius.Y, M.PositionRadius.Z);
            const FColor Color = M.BoxExtentType.W == 3.f ? FColor::Red : FColor::Yellow;
            DrawDebugDirectionalArrow(World, P, P + FVector(M.DirectionStrength.X, M.DirectionStrength.Y, M.DirectionStrength.Z).GetClampedToMaxSize(200), 40.f, Color, false, 0.f, 0, 2.f);
            if (M.ShapeAndFalloff.X < .5f) { DrawDebugSphere(World, P, M.PositionRadius.W, 16, Color, false, 0.f); }
        }
    }
    // This component explicitly requires game-thread end-of-frame updates. Never fetch resources from a worker thread.
    Frame.Volumes[0] = WindVolume->GameThread_GetRenderTargetResource()->GetRenderTargetTexture();
    Frame.Volumes[1] = ScratchVolume->GameThread_GetRenderTargetResource()->GetRenderTargetTexture();
    Frame.Preview = SlicePreview->GameThread_GetRenderTargetResource()->GetRenderTargetTexture();
    ENQUEUE_RENDER_COMMAND(AscendWindFrame)([Frame = MoveTemp(Frame)](FRHICommandListImmediate& RHICmdList) mutable
    {
        RenderAscendWindFrame(RHICmdList, MoveTemp(Frame));
    });
}

void UAscendWindFieldComponent::BindMaterial(UMaterialInstanceDynamic* Material, FName TextureParameter)
{
    if (!Material || !WindVolume) { return; }
    if (!MaterialConsumers.ContainsByPredicate([&](const FMaterialConsumer& C) { return C.Material == Material && C.TextureParameter == TextureParameter; }))
        MaterialConsumers.Add({Material, TextureParameter});
    Material->SetScalarParameterValue(TEXT("WindFieldBound"), 1.f);
    Material->SetTextureParameterValue(TextureParameter, WindVolume);
    Material->SetVectorParameterValue(TEXT("WindGridMin"), FLinearColor(GridMin));
    Material->SetVectorParameterValue(TEXT("WindGridSize"), FLinearColor(WorldSize));
    Material->SetVectorParameterValue(TEXT("WindEnvironmentWind"), FLinearColor(EnvironmentWind));
}

void UAscendWindFieldComponent::BindNiagara(UNiagaraComponent* Niagara)
{
    if (!Niagara || !WindVolume || !Niagara->GetAsset()) { return; }
    const FNiagaraVariable WindParameter(
        FNiagaraTypeDefinition(UAscendWindNiagaraDataInterface::StaticClass()), TEXT("User.WindField"));
    if (Niagara->GetAsset()->GetExposedParameters().IndexOf(WindParameter) == INDEX_NONE) return;
    const bool bWasBound = IsNiagaraBound(Niagara);
    NiagaraConsumers.AddUnique(Niagara);
    SyncNiagaraInterface(Niagara);
    Niagara->SetVariableObject(TEXT("User.WindVolume"), WindVolume);
    Niagara->SetVariableVec3(TEXT("User.WindGridMin"), GridMin);
    Niagara->SetVariableVec3(TEXT("User.WindGridSize"), WorldSize);
    Niagara->SetVariableVec3(TEXT("User.WindGridDimensions"), FVector(GridResolution));
    // A placed Niagara actor can already be active when the field discovers it.
    // Restart once so its system instance captures the newly assigned data interface.
    if (!bWasBound && Niagara->IsActive()) Niagara->ReinitializeSystem();
}

void UAscendWindFieldComponent::DiscoverNiagaraConsumers()
{
    UWorld* World = GetWorld();
    if (!World || !WindVolume || World->GetNetMode() == NM_DedicatedServer) return;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        TArray<UNiagaraComponent*> Components;
        It->GetComponents<UNiagaraComponent>(Components);
        for (UNiagaraComponent* Niagara : Components)
        {
            if (IsValid(Niagara) && !IsNiagaraBound(Niagara)) BindNiagara(Niagara);
        }
    }
}

void UAscendWindFieldComponent::SyncNiagaraInterface(UNiagaraComponent* Niagara) const
{
    if (!Niagara || !NiagaraInterface || !Niagara->GetAsset()) return;
    const FNiagaraVariable WindParameter(
        FNiagaraTypeDefinition(UAscendWindNiagaraDataInterface::StaticClass()), TEXT("User.WindField"));
    if (Niagara->GetAsset()->GetExposedParameters().IndexOf(WindParameter) == INDEX_NONE) return;
    FNiagaraUserRedirectionParameterStore& Parameters = Niagara->GetOverrideParameters();
    if (Parameters.IndexOf(WindParameter) == INDEX_NONE) Parameters.AddParameter(WindParameter);
    if (Parameters.GetDataInterface(WindParameter) != NiagaraInterface.Get())
        Parameters.SetDataInterface(NiagaraInterface.Get(), WindParameter);
}

bool UAscendWindFieldComponent::IsNiagaraBound(const UNiagaraComponent* Niagara) const
{
    if (!Niagara || !NiagaraInterface || !NiagaraConsumers.Contains(Niagara)) return false;
    const FNiagaraVariable WindParameter(
        FNiagaraTypeDefinition(UAscendWindNiagaraDataInterface::StaticClass()), TEXT("User.WindField"));
    return Niagara->GetOverrideParameters().GetDataInterface(WindParameter) == NiagaraInterface.Get();
}

void UAscendWindFieldComponent::UpdateMaterialCoordinates(UMaterialParameterCollection* Collection) const
{
    if (!Collection || !GetWorld()) { return; }
    if (UMaterialParameterCollectionInstance* Instance = GetWorld()->GetParameterCollectionInstance(Collection))
    {
        Instance->SetVectorParameterValue(TEXT("WindGridMin"), FLinearColor(GridMin));
        Instance->SetVectorParameterValue(TEXT("WindGridSize"), FLinearColor(WorldSize));
        Instance->SetVectorParameterValue(TEXT("WindEnvironmentWind"), FLinearColor(EnvironmentWind));
        Instance->SetVectorParameterValue(TEXT("WindGridDimensions"), FLinearColor(FVector(GridResolution)));
    }
}

#if WITH_EDITOR
void UAscendWindFieldComponent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);
    EnsureTargets();
}
#endif

UMaterialInstanceDynamic* UAscendWindFieldComponent::GetSharedMaterialInstance(UMaterialInterface* Source)
{
    if (!Source) return nullptr;
    if (const TObjectPtr<UMaterialInstanceDynamic>* Existing = SharedMaterialInstances.Find(Source))
        if (IsValid(Existing->Get())) return Existing->Get();
    // An MID cannot be the parent of another MID. Editor-generated foliage may
    // already carry per-floor RVT parameters; clone its overrides onto its valid
    // constant/material parent instead of losing both the shader and those values.
    UMaterialInstanceDynamic* SourceMID = Cast<UMaterialInstanceDynamic>(Source);
    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(SourceMID ? SourceMID->Parent.Get() : Source, this);
    if (MID)
    {
        if (SourceMID)
        {
            MID->CopyInterpParameters(SourceMID);
            // CopyInterpParameters omits RVTs in this engine version.
            for (const auto& Parameter : SourceMID->RuntimeVirtualTextureParameterValues)
                MID->SetRuntimeVirtualTextureParameterValueByInfo(Parameter.ParameterInfo, Parameter.ParameterValue);
        }
        MID->SetFlags(RF_Transient);
        SharedMaterialInstances.Add(Source, MID);
    }
    return MID;
}

void UAscendWindFieldComponent::DiscoverMaterialConsumers()
{
    UWorld* World = GetWorld();
    if (!World || !WindVolume || World->GetNetMode() == NM_DedicatedServer) return;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        TArray<UMeshComponent*> Components;
        It->GetComponents<UMeshComponent>(Components);
        for (UMeshComponent* Mesh : Components)
        {
            if (!IsValid(Mesh)) continue;
            for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
            {
                UMaterialInterface* Source = Mesh->GetMaterial(Slot);
                UTexture* Texture = nullptr;
                if (!Source || !Source->GetTextureParameterValue(FMaterialParameterInfo(TEXT("WindVolume")), Texture)) continue;
                UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Source);
                if (MID && MaterialConsumers.ContainsByPredicate([&](const FMaterialConsumer& C) { return C.Material == MID; })) continue;
#if WITH_EDITOR
                if (World->WorldType == EWorldType::Editor)
                {
                    if (!bPreviewInEditor) continue;
                    MID = GetSharedMaterialInstance(Source);
                    if (MID)
                    {
                        Mesh->SetMaterial(Slot, MID);
                        EditorPreviewMaterials.Add({Mesh, Slot, MID, TStrongObjectPtr<UMaterialInterface>(Source)});
                    }
                }
                else
#endif
                if (!MID)
                {
                    MID = GetSharedMaterialInstance(Source);
                    if (MID) Mesh->SetMaterial(Slot, MID);
                }
                BindMaterial(MID);
            }
        }
    }
}

#if WITH_EDITOR
void UAscendWindFieldComponent::RestoreEditorPreviewMaterials()
{
    for (const FEditorPreviewMaterial& Binding : EditorPreviewMaterials)
    {
        if (UMeshComponent* Mesh = Binding.Mesh.Get())
        {
            if (Mesh->GetMaterial(Binding.Slot) == Binding.Preview.Get())
                Mesh->SetMaterial(Binding.Slot, Binding.Original.Get());
        }
        MaterialConsumers.RemoveAll([&](const FMaterialConsumer& C) { return C.Material == Binding.Preview; });
    }
    EditorPreviewMaterials.Empty();
    SharedMaterialInstances.Empty();
    NiagaraDiscoveryElapsed = 1.f;
}

void UAscendWindFieldComponent::OnEditorObjectPreSave(UObject* Object, FObjectPreSaveContext Context)
{
    // Never serialize a transient preview MID into a map or external foliage actor.
    // The next editor tick rebinds it after saving has completed.
    if (Object && GetWorld() && (Object == GetWorld() || Object->GetWorld() == GetWorld()))
        RestoreEditorPreviewMaterials();
}
#endif
