#include "Roguelike/AscendBuildBurst.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AAscendBuildBurst::AAscendBuildBurst()
{
    PrimaryActorTick.bCanEverTick = true;
    Surface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Burst"));
    RootComponent = Surface;
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCastShadow(false);
    Surface->bVisibleInRayTracing = false;
    SetActorEnableCollision(false);
}

void AAscendBuildBurst::Initialize(UMaterialInterface* Material, float Radius)
{
    BurstRadius = Radius;
    if (Material)
    {
        TArray<FVector> V = {{-100,-100,0},{100,-100,0},{100,100,0},{-100,100,0},
            {-100,0,-100},{100,0,-100},{100,0,100},{-100,0,100}};
        TArray<int32> I = {0,1,2,0,2,3,4,5,6,4,6,7};
        TArray<FVector2D> UV = {{0,0},{1,0},{1,1},{0,1},{0,0},{1,0},{1,1},{0,1}};
        Surface->CreateMeshSection_LinearColor(0,V,I,{},UV,{}, {},false);
        MaterialInstance = UMaterialInstanceDynamic::Create(Material,this);
        Surface->SetMaterial(0,MaterialInstance);
    }
    SetActorScale3D(FVector(BurstRadius / 100.f * .3f));
    SetLifeSpan(.45f);
}

void AAscendBuildBurst::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    const float Alpha = FMath::Clamp(Age / .45f,0.f,1.f);
    SetActorScale3D(FVector(BurstRadius / 100.f * FMath::Lerp(.3f,1.f,Alpha)));
    if (MaterialInstance) { MaterialInstance->SetScalarParameterValue(TEXT("Age"),Alpha); }
}
