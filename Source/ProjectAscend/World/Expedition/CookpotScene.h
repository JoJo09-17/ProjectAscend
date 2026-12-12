#pragma once
#include "CoreMinimal.h"
#include "PreviewScene.h"
#include "Combat/Slime/SlimeSimulation.h"
#include "Combat/Slime/SlimeMarchingCubes.h"
#include "Combat/Slime/SlimeReconstruction.h"

class UProceduralMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UPointLightComponent;
class UStaticMeshComponent;
class FCookpotScene : private FPreviewScene
{
public:
    FCookpotScene(UMaterialInterface* Surface,UMaterialInterface* Cel,UStaticMesh* Meat);
    UTextureRenderTarget2D* Texture() const;
    void StepLiquid(FVector (&Pos)[2],FVector (&Speed)[2],FVector Target,bool Lift,bool Stir,float Delta);
    void Draw(const FVector (&Particles)[2],const FVector (&Drops)[3],FVector Hand,int Held,FIntVector Stock,int MeatStock,bool Sky,bool Fire);
private:
    UMaterialInterface* SurfaceMaterial;
    USceneCaptureComponent2D* Camera;
    UPointLightComponent* Hearth;
    UProceduralMeshComponent* Mucus;
    FSlimeSimulation Sampling;
    FSlimeReconstruction Recon;
    FSlimeMarchingCubes Cubes;
    FVector PreviousParticles[2]={FVector(1000),FVector(1000)};
    struct FProp {UStaticMeshComponent* Mesh;FVector Offset;};
    TArray<FProp> Foods[6][2];
    UMaterialInstanceDynamic* Color(FColor Tint,float Rough=.7f);
    UStaticMeshComponent* Part(UStaticMesh* Mesh,FVector P,FVector Scale,UMaterialInterface* Mat,FRotator Rot=FRotator::ZeroRotator);
    void Revolve(const TArray<FVector2D>& Profile,FVector Center,FRotator Rotation,FVector Scale,UMaterialInterface* Mat);
    void BuildLiquid(const FVector (&Particles)[2]);
    UStaticMeshComponent* MeatProps[5];
#if WITH_EDITOR
public:
    void SaveMeatComparison();
#endif
private:
    UStaticMesh *Sphere,*Cube,*Cylinder;
};
