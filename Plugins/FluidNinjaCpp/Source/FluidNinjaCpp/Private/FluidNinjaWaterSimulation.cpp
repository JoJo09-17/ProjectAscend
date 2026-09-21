#include "FluidNinjaWaterSimulation.h"
#include "FluidNinjaWaterPreset.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "TextureResource.h"

bool UFluidNinjaWaterSimulation::Initialize(UFluidNinjaWaterPreset* Settings, UStaticMeshComponent* Mesh)
{
    if (!Settings || !Mesh) return false;
    UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FluidNinjaLive/Cpp/Water2D/M_Water2D.M_Water2D"));
    if (!Base)
    {
        UE_LOG(LogTemp, Error, TEXT("Water2D: M_Water2D is missing. Run Scripts/SetupFluidNinjaWater2D.py in the editor."));
        return false;
    }
    Preset = Settings;
    Grid.Initialize(Preset->GridWidth, Preset->GridHeight, Preset->DomainWidthMeters, Preset->InitialWaterRect, Preset->SolidRects);
    Buffer = NewObject<UTextureRenderTarget2D>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
    Buffer->RenderTargetFormat = RTF_RGBA32f;
    Buffer->ClearColor = FLinearColor::Transparent;
    Buffer->AddressX = Buffer->AddressY = TA_Clamp;
    Buffer->Filter = TF_Bilinear;
    Buffer->InitAutoFormat(Grid.Width, Grid.Height);
    Buffer->UpdateResourceImmediate(true);
    Material = UMaterialInstanceDynamic::Create(Base, this);
    Material->SetTextureParameterValue(TEXT("WaterState"), Buffer);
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
    Grid.Initialize(Grid.Width, Grid.Height, Preset->DomainWidthMeters, Preset->InitialWaterRect, Preset->SolidRects);
    Accumulator = 0; Upload();
}

void UFluidNinjaWaterSimulation::Inject(FVector2D UV, float Radius, float Fill, FVector2D Velocity)
{
    Grid.Inject(UV, Radius, Fill, Velocity);
}

void UFluidNinjaWaterSimulation::Step(float DeltaTime)
{
    if (!Preset || !Buffer || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0) return;
    const double Fixed = FMath::Clamp(double(Preset->FixedTimeStep), 0.001, 1.0 / 60);
    const int32 Limit = FMath::Clamp(Preset->MaxSubsteps, 1, 16);
    Accumulator = FMath::Min(Accumulator + DeltaTime, Fixed * Limit);
    for (int32 I = 0; I < Limit && Accumulator + 1.e-9 >= Fixed; ++I)
    {
        Grid.Step(Fixed, FMath::Clamp(Preset->Gravity, 0.f, 50.f), Preset->VelocityDamping, Preset->PressureIterations);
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
