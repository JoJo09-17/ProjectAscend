#include "World/AscendLevelVisuals.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "ComponentReregisterContext.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "UObject/UObjectIterator.h"
#endif

namespace
{
    // Copy lighting properties, never component ownership, attachment, tick or delegates.
    void CopyLightingProperties(USceneComponent* Source, USceneComponent* Target)
    {
        for (TFieldIterator<FProperty> It(Source->GetClass()); It; ++It)
        {
            FProperty* Property = *It;
            const UClass* Owner = Property->GetOwnerClass();
            if (!Owner || !Owner->IsChildOf(USceneComponent::StaticClass()) || Owner == USceneComponent::StaticClass())
                continue;
            if (Property->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated) ||
                !Property->HasAnyPropertyFlags(CPF_Edit | CPF_Interp | CPF_BlueprintVisible) ||
                Property->IsA<FDelegateProperty>() || Property->IsA<FMulticastDelegateProperty>())
                continue;
            Property->CopyCompleteValue_InContainer(Target, Source);
        }
        Target->SetRelativeTransform(Source->GetRelativeTransform());
        Target->SetVisibility(Source->IsVisible());
        Target->SetHiddenInGame(Source->bHiddenInGame);
    }

    template <typename T>
    void ApplyComponent(AActor* Actor, T* Template)
    {
        if (T* Component = Actor->FindComponentByClass<T>(); Component && Template)
        {
            // Re-registration rebuilds render proxies and component-specific cached data.
            FComponentReregisterContext Reregister(Component);
            CopyLightingProperties(Template, Component);
        }
    }

#if WITH_EDITOR
    template <typename T>
    void CaptureComponent(AActor* Actor, T* Template)
    {
        if (T* Component = Actor->FindComponentByClass<T>(); Component && Template)
        {
            Template->Modify();
            CopyLightingProperties(Component, Template);
        }
    }
#endif
}

UAscendLightingPreset::UAscendLightingPreset()
{
    DirectionalLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("DirectionalLightSettings"));
    SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLightSettings"));
    HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFogSettings"));
    PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcessSettings"));
}

#if WITH_EDITOR
void UAscendLightingPreset::PostEditChangeChainProperty(FPropertyChangedChainEvent& Event)
{
    Super::PostEditChangeChainProperty(Event);
    for (TObjectIterator<AAscendLevelVisuals> It; It; ++It)
    {
        if (It->GetWorld() && !It->IsTemplate() && It->DAList.IsValidIndex(It->TimeIndex) && It->DAList[It->TimeIndex] == this)
            It->ApplyLighting();
    }
}
#endif

bool AAscendLevelVisuals::SetTimeIndex(int32 Index)
{
    if (!DAList.IsValidIndex(Index) || !DAList[Index])
        return false;
    TimeIndex = Index;
    return ApplyLighting();
}

bool AAscendLevelVisuals::ApplyLighting()
{
    if (!DAList.IsValidIndex(TimeIndex) || !DAList[TimeIndex])
        return false;
    const UAscendLightingPreset* Preset = DAList[TimeIndex];
    ApplyComponent(this, Preset->DirectionalLight.Get());
    ApplyComponent(this, Preset->SkyLight.Get());
    ApplyComponent(this, Preset->HeightFog.Get());
    ApplyComponent(this, Preset->PostProcess.Get());
    if (USkyLightComponent* Sky = FindComponentByClass<USkyLightComponent>(); Sky && !Sky->bRealTimeCapture)
        Sky->RecaptureSky();
    return true;
}

void AAscendLevelVisuals::CaptureCurrentLighting()
{
#if WITH_EDITOR
    if (!DAList.IsValidIndex(TimeIndex) || !DAList[TimeIndex])
        return;
    UAscendLightingPreset* Preset = DAList[TimeIndex];
    Preset->Modify();
    CaptureComponent(this, Preset->DirectionalLight.Get());
    CaptureComponent(this, Preset->SkyLight.Get());
    CaptureComponent(this, Preset->HeightFog.Get());
    CaptureComponent(this, Preset->PostProcess.Get());
    Preset->MarkPackageDirty();
#endif
}

void AAscendLevelVisuals::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyLighting();
}

void AAscendLevelVisuals::BeginPlay()
{
    Super::BeginPlay();
    ApplyLighting();
}
