#include "FluidNinjaScalarOverride.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "UObject/UnrealType.h"

TArray<FName> UFluidNinjaCppComponent::GetRuntimeScalarNames()
{
    TArray<FName> Names;
    for (TFieldIterator<FNumericProperty> It(UFluidNinjaPresetAsset::StaticClass()); It; ++It)
        if (It->IsFloatingPoint())
            if (auto* Target = FindFProperty<FNumericProperty>(StaticClass(), It->GetFName()); Target && Target->IsFloatingPoint())
                Names.Add(It->GetFName());
    Names.Sort(FNameLexicalLess());
    return Names;
}

int32 UFluidNinjaCppComponent::AddScalarOverride(const TArray<FFluidNinjaScalarOverride>& Values, int32 Priority)
{
    const int32 Handle = ++NextScalarHandle;
    ScalarLayers.Add(Handle, {Priority, Values});
    ResolveScalarOverrides();
    return Handle;
}

bool UFluidNinjaCppComponent::UpdateScalarOverride(int32 Handle, const TArray<FFluidNinjaScalarOverride>& Values)
{
    auto* Layer = ScalarLayers.Find(Handle);
    if (!Layer) return false;
    Layer->Values = Values;
    ResolveScalarOverrides();
    return true;
}

void UFluidNinjaCppComponent::RemoveScalarOverride(int32 Handle)
{
    if (ScalarLayers.Remove(Handle)) ResolveScalarOverrides();
}

void UFluidNinjaCppComponent::ResolveScalarOverrides()
{
    if (ScalarLayers.IsEmpty() && ScalarFallbacks.IsEmpty()) return;
    static const TArray<FName> Allowed = GetRuntimeScalarNames();
    TArray<int32> Order;
    ScalarLayers.GetKeys(Order);
    Order.Sort([&](int32 A, int32 B) {
        const int32 PA = ScalarLayers[A].Priority, PB = ScalarLayers[B].Priority;
        return PA == PB ? A < B : PA < PB;
    });
    TMap<FName, FFluidNinjaScalarOverride> Winners;
    for (int32 Handle : Order)
        for (const auto& Value : ScalarLayers[Handle].Values)
            if (Allowed.Contains(Value.Parameter) && FMath::IsFinite(Value.Value))
                Winners.Add(Value.Parameter, Value);
    for (const auto& Pair : Winners)
        if (!ScalarFallbacks.Contains(Pair.Key))
        {
            auto* P = FindFProperty<FNumericProperty>(GetClass(), Pair.Key);
            ScalarFallbacks.Add(Pair.Key, P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(this)));
        }
    for (auto It = ScalarFallbacks.CreateIterator(); It; ++It)
    {
        auto* P = FindFProperty<FNumericProperty>(GetClass(), It.Key());
        double Base = It.Value();
        if (IsValid(LoadedPresetAsset))
            if (auto* PresetP = FindFProperty<FNumericProperty>(LoadedPresetAsset->GetClass(), It.Key()))
                Base = PresetP->GetFloatingPointPropertyValue(PresetP->ContainerPtrToValuePtr<void>(LoadedPresetAsset));
        double Value = Base;
        if (const auto* Winner = Winners.Find(It.Key()))
        {
            switch (Winner->Mode)
            {
            case EFluidNinjaScalarMode::Multiply: Value = Base * Winner->Value; break;
            case EFluidNinjaScalarMode::Add: Value = Base + Winner->Value; break;
            default: Value = Winner->Value; break;
            }
        }
        if (FMath::IsFinite(Value)) P->SetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(this), Value);
        if (!Winners.Contains(It.Key())) It.RemoveCurrent();
    }
    // Refresh existing MIDs only. Never rebuild the simulation or its shared RT.
    SetAdditionalFluidsimParams();
    ApplyDelayedSimulationSpeed(0);
}
