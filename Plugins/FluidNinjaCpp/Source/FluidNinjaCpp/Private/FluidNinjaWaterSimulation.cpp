#include "FluidNinjaWaterSimulation.h"
#include "FluidNinjaWaterPreset.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "TextureResource.h"
#include "AscendWindNinjaBridge.h"

bool UFluidNinjaWaterSimulation::Initialize(UFluidNinjaWaterPreset* Settings, UStaticMeshComponent* Mesh, bool bUseFlip)
{
    if (!Settings || !Mesh) return false;
    UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FluidNinjaLive/Cpp/Water2D/M_Water2D.M_Water2D"));
    if (!Base)
    {
        UE_LOG(LogTemp, Error, TEXT("Water2D: M_Water2D is missing. Run Scripts/SetupFluidNinjaWater2D.py in the editor."));
        return false;
    }
    Preset = Settings;
    bFlip = bUseFlip;
    Grid.Initialize(Preset->GridWidth, Preset->GridHeight, Preset->DomainWidthMeters, bFlip ? FVector4(0,0,0,0) : Preset->InitialWaterRect, Preset->SolidRects);
    Buffer = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
    Buffer->RenderTargetFormat = RTF_RGBA32f;
    Buffer->ClearColor = FLinearColor::Transparent;
    Buffer->AddressX = Buffer->AddressY = TA_Clamp;
    Buffer->Filter = TF_Bilinear;
    Buffer->InitAutoFormat(Grid.Width, Grid.Height);
    Buffer->UpdateResourceImmediate(true);
    Material = UMaterialInstanceDynamic::Create(Base, this);
    Material->SetTextureParameterValue(TEXT("WaterState"), Buffer);
    if (bFlip && !IsRunningDedicatedServer() && !GUsingNullRHI && !InitializeSurface(Mesh)) return false;
    Mesh->SetMaterial(0, Material);
    Mesh->SetVisibility(true);
    Accumulator = 0;
    Upload();
    return true;
}

void UFluidNinjaWaterSimulation::Reset()
{
    if (!Preset) return;
    // Resolution changes require full initialization; reset only re-seeds this grid.
    Grid.Initialize(Grid.Width, Grid.Height, Preset->DomainWidthMeters, bFlip ? FVector4(0,0,0,0) : Preset->InitialWaterRect, Preset->SolidRects);
    ResetSurface();
    Accumulator = 0; Upload();
}

void UFluidNinjaWaterSimulation::Inject(FVector2D UV, float Radius, float Fill, FVector2D Velocity)
{
    Grid.Inject(UV, Radius, Fill, Velocity);
}

void UFluidNinjaWaterSimulation::ApplyWindMotors(const TArray<FAscendWindMotorGPU>& Motors,
    UStaticMeshComponent* Canvas, float DeltaSeconds, float ForceScale)
{
    if (!Canvas || !Canvas->GetStaticMesh() || Motors.IsEmpty() || Grid.Width < 2 || Grid.Height < 2) { return; }
    const FBox Bounds = Canvas->GetStaticMesh()->GetBoundingBox();
    const FVector Size = Bounds.GetSize();
    const FTransform Transform = Canvas->GetComponentTransform();
    const FVector AxisU = Transform.GetRotation().GetAxisX();
    const FVector AxisV = Transform.GetRotation().GetAxisY();
    const float DtScale = FMath::Clamp(DeltaSeconds, 0.f, .05f) * .01f * ForceScale;
    auto ApplyAt = [&](double U, double V, const FVector& Axis, float& FaceVelocity)
    {
        const FVector P = Transform.TransformPosition(FVector(Bounds.Min.X + U * Size.X,
            Bounds.Min.Y + V * Size.Y, Bounds.GetCenter().Z));
        for (const FAscendWindMotorGPU& Motor : Motors)
        {
            const float Weight = GetAscendWindMotorWeight(Motor, P);
            if (Weight <= 0.f) { continue; }
            if (FMath::RoundToInt(Motor.BoxExtentType.W) == 3)
            {
                FaceVelocity *= 1.f - Weight;
            }
            else
            {
                FaceVelocity += FVector::DotProduct(GetAscendWindMotorAcceleration(Motor, P), Axis) * Weight * DtScale;
            }
        }
    };
    for (int32 J = 0; J < Grid.Height; ++J)
    {
        for (int32 I = 1; I < Grid.Width; ++I)
        {
            if (!Grid.IsSolid(I - 1, J) && !Grid.IsSolid(I, J))
            {
                ApplyAt(double(I) / Grid.Width, (double(J) + .5) / Grid.Height,
                    AxisU, Grid.U[J * (Grid.Width + 1) + I]);
            }
        }
    }
    for (int32 J = 1; J < Grid.Height; ++J)
    {
        for (int32 I = 0; I < Grid.Width; ++I)
        {
            if (!Grid.IsSolid(I, J - 1) && !Grid.IsSolid(I, J))
            {
                ApplyAt((double(I) + .5) / Grid.Width, double(J) / Grid.Height,
                    AxisV, Grid.V[J * Grid.Width + I]);
            }
        }
    }
}

void UFluidNinjaWaterSimulation::Step(float DeltaTime)
{
    if (!Preset || !Buffer || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0) return;
    if (SurfaceWindow) AdvanceSurface(DeltaTime);
    const double Fixed = FMath::Clamp(double(Preset->FixedTimeStep), 0.001, 1.0 / 60);
    const int32 Limit = FMath::Clamp(Preset->MaxSubsteps, 1, 16);
    Accumulator = FMath::Min(Accumulator + DeltaTime, Fixed * Limit);
    for (int32 I = 0; I < Limit && Accumulator + 1.e-9 >= Fixed; ++I)
    {
        if (bFlip)
            Grid.StepFlip(Fixed, Preset->Gravity, Preset->VelocityDamping, Preset->PressureIterations, Preset->FlipBlend, Preset->FlipParticleLifetime);
        else Grid.Step(Fixed, FMath::Clamp(Preset->Gravity, 0.f, 50.f), Preset->VelocityDamping, Preset->PressureIterations);
        Accumulator -= Fixed;
    }
    Upload();
}

void UFluidNinjaWaterSimulation::Upload()
{
    if (!Buffer || !Material) return;
    Material->SetVectorParameterValue(TEXT("WaterColor"), Preset->WaterColor);
    Material->SetScalarParameterValue(TEXT("WaterOpacity"), Preset->Opacity);
    TArray<FLinearColor> Pixels;
    Pixels.SetNumUninitialized(Grid.Mass.Num());
    for (int32 J = 0; J < Grid.Height; ++J) for (int32 I = 0; I < Grid.Width; ++I)
    {
        const int32 K = J * Grid.Width + I;
        Pixels[K] = FLinearColor(Grid.Mass[K], (Grid.U[J * (Grid.Width + 1) + I] + Grid.U[J * (Grid.Width + 1) + I + 1]) * 0.5f,
            (Grid.V[J * Grid.Width + I] + Grid.V[(J + 1) * Grid.Width + I]) * 0.5f, Grid.Solid[K]);
    }
    FTextureRenderTargetResource* Resource = Buffer->GameThread_GetRenderTargetResource();
    const int32 W = Grid.Width, H = Grid.Height;
    ENQUEUE_RENDER_COMMAND(FluidNinjaWaterUpload)([Resource, W, H, Data = MoveTemp(Pixels)](FRHICommandListImmediate& RHICmdList)
    {
        FRHITexture* Texture = Resource->GetRenderTargetTexture();
        if (Texture) RHICmdList.UpdateTexture2D(Texture, 0, FUpdateTextureRegion2D(0, 0, 0, 0, W, H), W * sizeof(FLinearColor), reinterpret_cast<const uint8*>(Data.GetData()));
    });
}
