#include "World/Expedition/CookpotScene.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
// UI simulation is Y-up. One culinary unit occupies 25 cm in the orthographic scene.
FVector WorldPoint(FVector P){return FVector(-P.Z,P.X,P.Y)*25.;}
}
UMaterialInstanceDynamic* FCookpotScene::Color(FColor Tint,float Rough){
    auto* M=UMaterialInstanceDynamic::Create(SurfaceMaterial,GetWorld());
    M->SetVectorParameterValue("Tint",FLinearColor(Tint));M->SetScalarParameterValue("Roughness",Rough);return M;
}
UStaticMeshComponent* FCookpotScene::Part(UStaticMesh* Mesh,FVector P,FVector Scale,UMaterialInterface* Mat,FRotator Rot){
    auto* C=NewObject<UStaticMeshComponent>(GetWorld());C->SetStaticMesh(Mesh);C->SetMaterial(0,Mat);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AddComponent(C,FTransform(Rot,WorldPoint(P),Scale));return C;
}
void FCookpotScene::Revolve(const TArray<FVector2D>& Profile,FVector Center,FRotator Rotation,FVector Scale,UMaterialInterface* Mat){
    TArray<FVector> V,N;TArray<int32> Idx;
    constexpr int Segments=64;
    for(int J=0;J<Profile.Num();++J){
        auto Tangent=(Profile[FMath::Min(J+1,Profile.Num()-1)]-Profile[FMath::Max(0,J-1)]).GetSafeNormal();
        for(int I=0;I<Segments;++I){
            double A=I*2.*PI/Segments,C=FMath::Cos(A),S=FMath::Sin(A);
            V.Emplace(C*Profile[J].X,S*Profile[J].X,Profile[J].Y);
            N.Emplace(C*Tangent.Y,S*Tangent.Y,-Tangent.X);
            if(J){int A0=(J-1)*Segments+I,B0=(J-1)*Segments+(I+1)%Segments;
                Idx.Append({A0,A0+Segments,B0,A0+Segments,B0+Segments,B0});}
        }
    }
    auto* C=NewObject<UProceduralMeshComponent>(GetWorld());C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->CreateMeshSection_LinearColor(0,V,Idx,N,{}, {},{},false);C->SetMaterial(0,Mat);
    AddComponent(C,FTransform(Rotation,WorldPoint(Center),Scale));
}
FCookpotScene::FCookpotScene(UMaterialInterface* Surface,UMaterialInterface* Cel,UStaticMesh* Meat)
:FPreviewScene(ConstructionValues().SetEditor(false).SetTransactional(false).SetCreateDefaultLighting(false).SetCreatePhysicsScene(false).AllowAudioPlayback(false)),
SurfaceMaterial(Surface)
{
    Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Wood=Color(FColor(154,115,81));auto* Paper=Color(FColor(228,207,158));
    for(int I=-2;I<=2;++I)Part(Cube,FVector(0,-.36,I*1.45),FVector(.359,3.5,.045),Wood);
    for(int Side:{-1,1}){
        Part(Cube,FVector(Side*4.08,-.18,0),FVector(.98,.57,.035),Color(FColor(143,119,83)));
        Part(Cube,FVector(Side*4.08,-.075,-.025),FVector(.96,.56,.028),Paper);
    }
    auto* Iron=Color(FColor(58,65,70),.48);auto* Lip=Color(FColor(91,96,94),.45);
    auto* Stone=Color(FColor(111,111,88));auto* Ember=Color(FColor(217,104,47));
    for(int I=0;I<10;++I){double A=2.*PI*I/10;
        Part(Sphere,FVector(1.96*FMath::Cos(A),-.02,1.96*FMath::Sin(A)),FVector(.23,.26,.14),Stone);
        Part(Cube,FVector(1.82*FMath::Cos(A+.28),.07,1.82*FMath::Sin(A+.28)),FVector(.19,.10,.065),Ember,FRotator(0,I*36,0));}
    Revolve({{.1,0},{24,1},{36,6},{46,16},{49,23},{48,24},{46,21},{42,13},{29,5},{.1,3}},FVector::ZeroVector,FRotator::ZeroRotator,FVector::OneVector,Iron);
    auto Ring=[this](float Radius,float Tube,FVector Center,FVector Scale,UMaterialInterface* M){
        TArray<FVector2D> Profile;for(int I=0;I<=12;++I){double A=I*2.*PI/12;Profile.Emplace(Radius+Tube*FMath::Cos(A),Tube*FMath::Sin(A));}
        Revolve(Profile,Center,FRotator::ZeroRotator,Scale,M);};
    Ring(48,1.55,FVector(0,.95,0),FVector::OneVector,Lip);
    for(int Side:{-1,1})Ring(9,1.75,FVector(Side*2.02,.74,0),FVector(1.05,.85,1),Iron);
    Part(Cylinder,FVector(0,.66,0),FVector(.915,.915,.013),Color(FColor(218,140,58),.34));
    auto* Leaf=Color(FColor(111,150,68));auto* Cap=Color(FColor(161,111,73));
    auto* Stem=Color(FColor(232,207,156));auto* Carrot=Color(FColor(239,127,47));
    for(int I=0;I<3;++I){double A=.42+I*2.18;FVector P(FMath::Cos(A)*1.22,.71,FMath::Sin(A)*1.13);
        Part(Sphere,P,FVector(.135,.103,.052),Cap,FRotator(0,I*47,0));
        Part(Sphere,P+FVector(.13,0,.12),FVector(.078,.048,.046),Stem);
        Part(Cylinder,P+FVector(-.27,0,-.22),FVector(.064,.067,.016),Carrot);
        Part(Sphere,P+FVector(-.35,0,.23),FVector(.032,.11,.016),Leaf,FRotator(0,I*55,0));}
    auto* Spoon=Color(FColor(159,111,61));Part(Sphere,FVector(-2.63,0,1.1),FVector(.16,.095,.038),Spoon,FRotator(0,20,0));
    Part(Cube,FVector(-2.82,0,1.7),FVector(.29,.026,.018),Spoon,FRotator(0,20,0));
    auto* Red=Color(FColor(182,57,48),.4);auto* Gel=Color(FColor(97,173,169),.3);
    for(int Group=0;Group<6;++Group){
        auto AddFood=[&](int Id,FVector Offset,FVector Scale,UMaterialInterface* M){
            auto* C=Part(Sphere,Offset,Scale,M);Foods[Group][Id].Add({C,Offset});C->SetVisibility(false);};
        AddFood(0,FVector(-.15,0,0),FVector(.115),Red);AddFood(0,FVector(.15,.02,.10),FVector(.11),Red);
        AddFood(0,FVector(0,.01,-.19),FVector(.11),Red);AddFood(0,FVector(.05,.19,-.15),FVector(.095,.036,.017),Leaf);
        AddFood(1,FVector::ZeroVector,FVector(.15,.18,.15),Gel);AddFood(1,FVector(.16,-.04,.12),FVector(.095),Gel);
    }
    for(auto& C:MeatProps){C=Part(Meat,FVector::ZeroVector,FVector(.73),Meat->GetMaterial(0));C->SetVisibility(false);}
    Mucus=NewObject<UProceduralMeshComponent>(GetWorld());Mucus->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mucus->SetMaterial(0,Color(FColor(69,189,157),.21));AddComponent(Mucus,FTransform::Identity);
    Sampling.Init(1.f,2);
    auto Light=[this](FRotator R,float Intensity,FColor Tint){
        auto* L=NewObject<UDirectionalLightComponent>(GetWorld());L->SetMobility(EComponentMobility::Movable);
        L->SetIntensity(Intensity);L->SetLightColor(FLinearColor(Tint));AddComponent(L,FTransform(R));return L;};
    DirectionalLight=Light(FRotator(-54,32,0),3.5,FColor(255,238,207));
    Light(FRotator(-65,-143,0),1.2,FColor(193,211,237));
    Hearth=NewObject<UPointLightComponent>(GetWorld());Hearth->SetMobility(EComponentMobility::Movable);
    Hearth->SetLightColor(FLinearColor(FColor(255,151,60)));Hearth->SetIntensity(850);Hearth->SetAttenuationRadius(165);
    AddComponent(Hearth,FTransform(FVector(-48,-22,35)));
    Camera=NewObject<USceneCaptureComponent2D>(GetWorld());Camera->bCaptureEveryFrame=false;Camera->bCaptureOnMovement=false;
    Camera->ProjectionType=ECameraProjectionMode::Orthographic;Camera->OrthoWidth=300;
    Camera->TextureTarget=NewObject<UTextureRenderTarget2D>(Camera);Camera->TextureTarget->InitCustomFormat(864,396,PF_B8G8R8A8,false);
    Camera->CaptureSource=SCS_FinalColorLDR;Camera->ShowFlags.SetEyeAdaptation(false);
    Camera->ShowFlags.SetBloom(false);Camera->PostProcessSettings.bOverride_FilmGrainIntensity=true;Camera->PostProcessSettings.FilmGrainIntensity=0;Camera->ShowFlags.SetFog(false);Camera->ShowFlags.SetAtmosphere(false);Camera->ShowFlags.SetMotionBlur(false);
    Camera->ShowFlags.SetDynamicShadows(true);Camera->ShowFlags.SetTemporalAA(false);
    Camera->PostProcessSettings.bOverride_AutoExposureBias=true;Camera->PostProcessSettings.AutoExposureBias=0;
    if(Cel)Camera->PostProcessSettings.AddBlendable(Cel,1.f);
    AddComponent(Camera,FTransform(FRotator(-80,0,0),FVector(-38,0,220)));
}
UTextureRenderTarget2D* FCookpotScene::Texture() const{return Camera->TextureTarget;}
void FCookpotScene::BuildLiquid(const FVector (&Particles)[2]){
    if(PreviousParticles[0].Equals(Particles[0],.002)&&PreviousParticles[1].Equals(Particles[1],.002))return;
    for(int I=0;I<2;++I){Sampling.Particles[I].Position=FVector3f(Particles[I]/.54);PreviousParticles[I]=Particles[I];}
    Sampling.RebuildSpatialLookup();Recon.Reconstruct(Sampling,false);
    TArray<FVector3f> Points,Norms;Cubes.Triangulate(Recon.Keys,Recon.GridLut,Recon.GridBlurred,.11f,Points,Norms);
    TArray<FVector> V,N;TArray<int32> T;
    for(int I=0;I<Points.Num();++I){
        V.Add(WorldPoint(FVector(Recon.MinPos+Points[I])*.54));N.Add(WorldPoint(FVector(Norms[I])).GetSafeNormal());
        T.Add(I%3==0?I:I%3==1?I+1:I-1);
    }
    Mucus->CreateMeshSection_LinearColor(0,V,T,N,{}, {},{},false);
}
void FCookpotScene::Draw(const FVector (&Particles)[2],const FVector (&Drops)[3],FVector Hand,int Held,FIntVector Stock,int MeatStock,bool Sky,bool Fire){
    DirectionalLight->SetVisibility(Sky);Hearth->SetVisibility(Fire);
    const FVector Props[]={FVector(-4.08,.23,-1.1),FVector(4.08,.20,-1.10),
      FVector(Drops[0].X,.82,Drops[0].Z),FVector(Drops[1].X,.82,Drops[1].Z),FVector(Drops[2].X,.82,Drops[2].Z),Hand};
    const int Ids[]={Stock.X>0&&Held!=0?0:-1,Stock.Y>0&&Held!=1?1:-1,int(Drops[0].Y),int(Drops[1].Y),int(Drops[2].Y),Held};
    for(int G=0;G<6;++G)for(int Id=0;Id<2;++Id)for(const FProp& P:Foods[G][Id]){
        const bool Visible=Ids[G]==Id;P.Mesh->SetVisibility(Visible);
        if(Visible)P.Mesh->SetWorldLocation(WorldPoint(Props[G]+P.Offset));}
    for(int I=0;I<5;++I){
        const bool Visible=I==0?(MeatStock>0&&Held!=3):I==4?Held==3:int(Drops[I-1].Y)==3;
        MeatProps[I]->SetVisibility(Visible);
        if(Visible){FVector P=I==0?FVector(-4.08,0,1.12):I==4?Hand:FVector(Drops[I-1].X,.72,Drops[I-1].Z);
            MeatProps[I]->SetWorldLocation(WorldPoint(P));}
    }
    Mucus->SetVisibility(Stock.Z!=0);if(Stock.Z)BuildLiquid(Particles);
    GetWorld()->SendAllEndOfFrameUpdates();Camera->CaptureScene();
}

void FCookpotScene::StepLiquid(FVector (&Pos)[2],FVector (&Speed)[2],FVector Target,bool Lift,bool Stir,float Delta)
{
    Sampling.Controllers.Reset();
    Sampling.Gravity=-12; Sampling.ViscosityStrength=12;
    Sampling.FloorY=Lift?.12f/.54f:.78f/.54f;
    constexpr float Kernel=.54f;
    for(int I=0;I<2;++I){
        if(Lift||Stir){
            FVector Goal=Target+FVector((I-.5)*.27,0,(I-.5)*.12);
            Speed[I]=(Speed[I]+(Goal-Pos[I])*115*Delta)*.77;
        }
        Sampling.Particles[I].Position=FVector3f(Pos[I]/Kernel);
        Sampling.Velocity[I]=FVector3f(Speed[I]/Kernel);
    }
    Sampling.Step();
    for(int I=0;I<2;++I){
        Pos[I]=FVector(Sampling.Particles[I].Position)*Kernel;
        Speed[I]=FVector(Sampling.Velocity[I])*Kernel;
        if(!Lift){
            FVector2D XZ(Pos[I].X,Pos[I].Z);
            if(XZ.Size()>1.53){
                const FVector2D N=XZ.GetSafeNormal();
                Pos[I].X=N.X*1.53;Pos[I].Z=N.Y*1.53;
                const double Out=FMath::Max(0.,Speed[I].X*N.X+Speed[I].Z*N.Y);
                Speed[I].X-=Out*N.X;Speed[I].Z-=Out*N.Y;
            }
        }
    }
}

#if WITH_EDITOR
#include "ImageUtils.h"
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#include "Misc/FileHelper.h"
#include "HAL/IConsoleManager.h"
void FCookpotScene::SaveMeatComparison()
{
    auto* Meat=MeatProps[0];
    Meat->SetWorldTransform(FTransform::Identity);Meat->SetVisibility(true);
    Camera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Camera->ShowOnlyComponent(Meat);
    Camera->OrthoWidth=44;
    const FRotator Angle(-55,0,0);
    Camera->SetWorldLocationAndRotation(-Angle.Vector()*200,Angle);
    Camera->TextureTarget->ResizeTarget(440,255);
    Hearth->SetVisibility(false);
    FAssetCompilingManager::Get().FinishAllCompilation();
    if(GShaderCompilingManager)GShaderCompilingManager->FinishAllCompilation();
    GetWorld()->SendAllEndOfFrameUpdates();Camera->CaptureScene();
    FlushRenderingCommands();
    Camera->CaptureScene();
    FImage Image;
    if(FImageUtils::GetRenderTargetImage(Camera->TextureTarget,Image)){
        FImageCore::SetAlphaOpaque(Image);
        FImageUtils::SaveImageByExtension(*(FPaths::ProjectSavedDir()/TEXT("Screenshots/SaltedMeat_ReferenceView.png")),Image);
    }
}
static FAutoConsoleCommand CookMeatComparison(TEXT("ascend.Cookbook.CaptureMeat"),TEXT("Render the salt pork from the matching illustration camera."),FConsoleCommandDelegate::CreateLambda([]{
    auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Expedition/UI/M_Cookware.M_Cookware"));
    auto* Cel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Expedition/UI/M_CookbookCel.M_CookbookCel"));
    auto* Meat=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Expedition/Art/SaltedMeat/SM_SaltedMeat/StaticMeshes/SM_SaltedMeat.SM_SaltedMeat"));
    if(Mat&&Cel&&Meat){FCookpotScene Scene(Mat,Cel,Meat);Scene.SaveMeatComparison();}
}));
#endif
