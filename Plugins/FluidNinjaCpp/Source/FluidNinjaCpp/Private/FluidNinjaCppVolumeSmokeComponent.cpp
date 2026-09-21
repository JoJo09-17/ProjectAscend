#include "FluidNinjaCppVolumeSmokeComponent.h"
#include "FluidNinjaCppActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "UObject/ConstructorHelpers.h"

UFluidNinjaCppVolumeSmokeComponent::UFluidNinjaCppVolumeSmokeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_DuringPhysics;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/FluidNinjaLive/Volumetrics/Meshes/SM_CameraPlane.SM_CameraPlane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> NullMaterial(TEXT("/Game/FluidNinjaLive/OutputMaterials/BaseMaterials/M_Null.M_Null"));
    DepthSlicer = Mesh.Object; PreviousMaterial = NullMaterial.Object;
}

void UFluidNinjaCppVolumeSmokeComponent::BeginPlay()
{
    Super::BeginPlay();
    if (Disable) return;
    if (!OwnerIsVolumeSmokeActor)
    {
        DepthSlicerComponent = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("VolumeDepthSlicer"));
        DepthSlicerComponent->SetupAttachment(GetOwner()->GetRootComponent());
        DepthSlicerComponent->SetMobility(EComponentMobility::Movable);
        DepthSlicerComponent->SetStaticMesh(DepthSlicer);
        DepthSlicerComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        DepthSlicerComponent->SetGenerateOverlapEvents(false);
        GetOwner()->AddInstanceComponent(DepthSlicerComponent);
        DepthSlicerComponent->RegisterComponent();
    }
    if (!DepthSlicerComponent) return;
    DepthSlicerComponent->SetAbsolute(false, true, false);
    InitialRotation = GetOwner()->GetActorRotation();
    if (AFluidNinjaCppActor* Container = Cast<AFluidNinjaCppActor>(GetOwner()))
        DepthSlicerComponent->SetWorldRotation(Container->TraceMesh->GetComponentRotation());
    if (DirectlySetMaterialByNinja && ComponentTagToGetDirectlyIdentifiedByNinja != NullTag)
        DepthSlicerComponent->ComponentTags = {ComponentTagToGetDirectlyIdentifiedByNinja};
    else
    {
        DepthSlicerComponent->ComponentTags = {TEXT("LeaveMeAloneNinja")};
        if (VolumeSmokeMaterial && InputRenderTarget) { InitializeLocallySetMaterial(); RefreshLighting(); }
    }
}

void UFluidNinjaCppVolumeSmokeComponent::ApplyMaterialParameters()
{
    if (!DynamicMaterialInstance) return;
    if (OwnerIsVolumeSmokeActor && VolumeVisualizeBox)
    {
        const float Height = DynamicMaterialInstance->K2_GetScalarParameterValue(TEXT("Extrude")) + DynamicMaterialInstance->K2_GetScalarParameterValue(TEXT("ExtrudeSoften"));
        VolumeVisualizeBox->SetBoxExtent(FVector(50, 50, Height * 100));
    }
    DynamicMaterialInstance->SetVectorParameterValue(TEXT("PositionOffset"), FLinearColor(PositionOffset));
    DynamicMaterialInstance->SetScalarParameterValue(TEXT("Boxsize"), VolumeSizeMultiplier);
    DynamicMaterialInstance->SetScalarParameterValue(TEXT("SideRatio"), VolumeSideRatio);
}

void UFluidNinjaCppVolumeSmokeComponent::InitializeLocallySetMaterial()
{
    if (!DepthSlicerComponent || !VolumeSmokeMaterial) return;
    DynamicMaterialInstance = DepthSlicerComponent->CreateDynamicMaterialInstance(0, VolumeSmokeMaterial);
    if (!DynamicMaterialInstance || !InputRenderTarget) return;
    DynamicMaterialInstance->SetTextureParameterValue(TEXT("VelocityDensityBuffer"), InputRenderTarget);
    ApplyMaterialParameters();
}

void UFluidNinjaCppVolumeSmokeComponent::InitializeRemotelySetMaterial()
{
    if (!DepthSlicerComponent) return;
    DynamicMaterialInstance = Cast<UMaterialInstanceDynamic>(DepthSlicerComponent->GetMaterial(0));
    ApplyMaterialParameters();
}

void UFluidNinjaCppVolumeSmokeComponent::RefreshLighting()
{
    if (DepthSlicerComponent && IsValid(TrackThisActorAsPointLight))
        DepthSlicerComponent->SetVectorParameterValueOnMaterials(TEXT("LightPosition"), TrackThisActorAsPointLight->GetActorLocation() + PointLightPositionOffset);
}

void UFluidNinjaCppVolumeSmokeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (Disable || !DepthSlicerComponent) return;
    if (DynamicMaterialInstance)
    {
        if (LockRotation) DepthSlicerComponent->SetWorldRotation(InitialRotation);
        RefreshLighting();
        if (!LockRotation && CameraFacing)
            if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
            {
                const FRotator Look = UKismetMathLibrary::FindLookAtRotation(static_cast<AActor*>(Camera)->GetActorLocation(), DepthSlicerComponent->GetComponentLocation());
                const FRotator Rotation = CameraFacingLockY ? UKismetMathLibrary::ComposeRotators(FRotator(Look.Yaw, 0, 0), InitialRotation) :
                    (UseLegacyCameraFacing ? FRotator(0, Look.Yaw + 90, Look.Pitch + 90) : UKismetMathLibrary::ComposeRotators(FRotator(0, 90, 90), Camera->GetCameraRotation()));
                DepthSlicerComponent->SetWorldRotation(Rotation);
            }
    }
    if (DirectlySetMaterialByNinja && ComponentTagToGetDirectlyIdentifiedByNinja != NullTag && DepthSlicerComponent->GetMaterial(0) != PreviousMaterial)
    {
        PreviousMaterial = DepthSlicerComponent->GetMaterial(0);
        InitializeRemotelySetMaterial(); RefreshLighting();
        DepthSlicerComponent->SetScalarParameterValueOnMaterials(TEXT("UseTraceMeshPositionAndScale"), DirectlySetPositionAndScaleByNinja);
        DepthSlicerComponent->SetScalarParameterValueOnMaterials(TEXT("AnchorVolume"), AnchorVolume);
        if (DynamicMaterialInstance && DirectlySetPositionAndScaleByNinja)
        {
            const FLinearColor Scale = DynamicMaterialInstance->K2_GetVectorParameterValue(TEXT("TraceMeshSize"));
            DepthSlicerComponent->SetWorldScale3D(FVector(Scale.R, Scale.G, Scale.R));
        }
    }
}
