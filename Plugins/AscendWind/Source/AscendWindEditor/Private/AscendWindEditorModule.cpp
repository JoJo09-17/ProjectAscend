#include "Modules/ModuleManager.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "Editor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Selection.h"
#include "EngineUtils.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/SlateBrush.h"
#include "ComponentVisualizer.h"
#include "PrimitiveDrawingUtils.h"
#include "UnrealEdGlobals.h"
#include "Editor/UnrealEdEngine.h"

static const FName WindPreviewTabId(TEXT("AscendWindPreview"));

class FAscendWindMotorVisualizer final : public FComponentVisualizer
{
public:
    virtual void DrawVisualization(const UActorComponent* Component, const FSceneView* View, FPrimitiveDrawInterface* PDI) override
    {
        const UAscendWindMotorComponent* Motor = Cast<UAscendWindMotorComponent>(Component);
        if (!Motor) { return; }
        const UAscendWindMotorProfile* Profile = Motor->Profile;
        const EAscendWindMotorType Type = Motor->GetEffectiveType();
        const EAscendWindMotorShape Shape = Profile ? Profile->Shape : Motor->Shape;
        const float Radius = Profile ? Profile->Radius : Motor->Radius;
        const FTransform Transform = Motor->GetComponentTransform();
        const FVector Center = Transform.GetLocation();
        const FQuat Rotation = Transform.GetRotation();
        const FLinearColor Color = Type == EAscendWindMotorType::Blocker ? FLinearColor::Red : FLinearColor(FColor::Cyan);
        if (Shape == EAscendWindMotorShape::Sphere)
        {
            DrawWireSphere(PDI, Center, Color, Radius, 24, SDPG_World, 2.f);
        }
        else
        {
            const FVector Extent = Profile ? Profile->BoxExtent : Motor->BoxExtent;
            DrawWireBox(PDI, Transform.ToMatrixNoScale(), FBox(-Extent, Extent), Color, SDPG_World, 2.f);
        }
        auto Arrow = [&](FVector Start, FVector Direction, float Length)
        {
            const FVector End = Start + Direction * Length;
            PDI->DrawLine(Start, End, Color, SDPG_World, 2.f);
            const FVector Side = FVector::CrossProduct(Direction, Rotation.GetAxisZ()).GetSafeNormal();
            PDI->DrawLine(End, End - Direction * 25.f + Side * 15.f, Color, SDPG_World, 2.f);
            PDI->DrawLine(End, End - Direction * 25.f - Side * 15.f, Color, SDPG_World, 2.f);
        };
        if (Type == EAscendWindMotorType::Directional || Type == EAscendWindMotorType::Wave)
        {
            Arrow(Center, Rotation.GetAxisX(), Radius);
        }
        else if (Type == EAscendWindMotorType::Omni)
        {
            for (const FVector Axis : { Rotation.GetAxisX(), Rotation.GetAxisY(), Rotation.GetAxisZ() })
            {
                Arrow(Center, Axis, Radius);
                Arrow(Center, -Axis, Radius);
            }
        }
        else if (Type == EAscendWindMotorType::Vortex)
        {
            const FVector Y = Rotation.GetAxisY(), Z = Rotation.GetAxisZ();
            for (int32 I = 0; I < 24; ++I)
            {
                const float A = 2.f * PI * I / 24.f, B = 2.f * PI * (I + 1) / 24.f;
                PDI->DrawLine(Center + Radius * (Y * FMath::Cos(A) + Z * FMath::Sin(A)),
                    Center + Radius * (Y * FMath::Cos(B) + Z * FMath::Sin(B)), Color, SDPG_World, 2.f);
            }
            Arrow(Center + Y * Radius, Z, 80.f);
        }
    }
};

class SAscendWindPreview final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SAscendWindPreview) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.ImageSize = FVector2D(1024, 128);
        ChildSlot
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(8)
            [SNew(STextBlock).Text(this, &SAscendWindPreview::GetCaption)]
            + SVerticalBox::Slot().AutoHeight().Padding(8)
            [SNew(SButton).Text(FText::FromString(TEXT("Toggle RGB / magnitude"))).OnClicked(this, &SAscendWindPreview::ToggleMode)]
            + SVerticalBox::Slot().FillHeight(1).Padding(8)
            [SNew(SBox).MinDesiredWidth(512).MinDesiredHeight(128)
                [SNew(SImage).Image_Lambda([this]() { return &Brush; })]]
        ];
    }

    virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override
    {
        SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
        if (AAscendWindFieldActor* Actor = FindField())
        {
            Actor->Field->UpdateFieldOnce(FMath::Clamp(DeltaTime, 0.f, .05f));
            UObject* Preview = Actor->Field->GetSlicePreview();
            if (Brush.GetResourceObject() != Preview)
            {
                Brush.SetResourceObject(Preview);
                Invalidate(EInvalidateWidgetReason::Paint);
            }
        }
        else if (Brush.GetResourceObject())
        {
            Brush.SetResourceObject(nullptr);
            Invalidate(EInvalidateWidgetReason::Paint);
        }
    }

private:
    FSlateBrush Brush;

    AAscendWindFieldActor* FindField() const
    {
        if (!GEditor) { return nullptr; }
        if (USelection* Selection = GEditor->GetSelectedActors())
        {
            for (FSelectionIterator It(*Selection); It; ++It)
            {
                if (AAscendWindFieldActor* Actor = Cast<AAscendWindFieldActor>(*It)) { return Actor; }
            }
        }
        UWorld* World = GEditor->GetEditorWorldContext().World();
        if (World)
        {
            for (TActorIterator<AAscendWindFieldActor> It(World); It; ++It) { return *It; }
        }
        return nullptr;
    }

    FText GetCaption() const
    {
        if (const AAscendWindFieldActor* Actor = FindField())
        {
            const UAscendWindFieldComponent* Field = Actor->Field;
            return FText::FromString(FString::Printf(TEXT("%s | %d x %d x %d | %d motors | %s | atlas: X*Z by Y"),
                *Actor->GetName(), Field->GridResolution.X, Field->GridResolution.Y, Field->GridResolution.Z,
                Field->LastMotorCount,
                Field->bPreviewMagnitude ? TEXT("magnitude") : TEXT("signed XYZ (grey = zero)")));
        }
        return FText::FromString(TEXT("Place an AscendWindFieldActor in the level to preview its slices."));
    }

    FReply ToggleMode()
    {
        if (AAscendWindFieldActor* Actor = FindField())
        {
            Actor->Field->bPreviewMagnitude = !Actor->Field->bPreviewMagnitude;
        }
        return FReply::Handled();
    }
};

class FAscendWindEditorModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        if (GUnrealEd)
        {
            TSharedPtr<FAscendWindMotorVisualizer> Visualizer = MakeShared<FAscendWindMotorVisualizer>();
            GUnrealEd->RegisterComponentVisualizer(UAscendWindMotorComponent::StaticClass()->GetFName(), Visualizer);
            Visualizer->OnRegister();
        }
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(WindPreviewTabId,
            FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
            {
                return SNew(SDockTab).TabRole(ETabRole::NomadTab)
                    [SNew(SAscendWindPreview)];
            }))
            .SetDisplayName(FText::FromString(TEXT("Wind Field Preview")))
            .SetTooltipText(FText::FromString(TEXT("Live 2D atlas of the signed wind velocity volume.")));
    }
    virtual void ShutdownModule() override
    {
        if (GUnrealEd) { GUnrealEd->UnregisterComponentVisualizer(UAscendWindMotorComponent::StaticClass()->GetFName()); }
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(WindPreviewTabId);
    }
};

IMPLEMENT_MODULE(FAscendWindEditorModule, AscendWindEditor)
