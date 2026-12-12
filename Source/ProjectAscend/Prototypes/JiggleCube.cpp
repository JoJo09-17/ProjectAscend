#include "JiggleCube.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"

AJiggleCube::AJiggleCube()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
    SetRootComponent(Body);
    Body->SetBoxExtent(FVector(26));
    Body->SetCollisionProfileName(TEXT("PhysicsActor"));
    Body->SetAngularDamping(0.7f);
    Body->SetSimulatePhysics(true);
    Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Surface"));
    Surface->SetupAttachment(Body);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->BoundsScale = 2;
    Simulation = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Simulation"));
    Simulation->SetupAttachment(Body);
    Simulation->SetAutoActivate(false);
    Grab = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("Grab"));
}
void AJiggleCube::BeginPlay()
{
    Super::BeginPlay();
    Offsets = NewObject<UTextureRenderTarget2D>(this);
    Offsets->bCanCreateUAV = true;
    Offsets->Filter = TF_Bilinear;
    Offsets->ClearColor = FLinearColor::Transparent;
    Offsets->InitCustomFormat(3,3,PF_FloatRGBA,true);
    Offsets->UpdateResourceImmediate(true);
    if (auto* Mat = Surface->CreateDynamicMaterialInstance(0))
        Mat->SetTextureParameterValue(TEXT("Offsets"), Offsets);
    Simulation->SetVariableTextureRenderTarget(TEXT("User.FinOffsets"),Offsets);
    Simulation->SetVariableVec3(TEXT("User.Motion"),FVector::ZeroVector);
    Simulation->SetRenderingEnabled(false);
    Simulation->Activate(true);
    PreviousLocation = GetActorTransform().TransformPosition(MotionSample);
    PreviousVelocity = Body->GetPhysicsLinearVelocityAtPoint(PreviousLocation);
    if (auto* PC = GetWorld()->GetFirstPlayerController(); bPreviewControls && PC)
        PC->bShowMouseCursor = true;
}
void AJiggleCube::HandleControls(float Dt)
{
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
    {
        FHitResult Hit;
        if (PC->GetHitResultUnderCursor(ECC_Visibility,false,Hit) && Hit.GetComponent()==Body)
        {
            FVector Origin, Direction;
            if (PC->DeprojectMousePositionToWorld(Origin,Direction))
            {
                GrabDistance = FVector::DotProduct(Hit.ImpactPoint-Origin, Direction);
                Grab->GrabComponentAtLocation(Body,NAME_None,Hit.ImpactPoint);
            }
        }
    }
    if (Grab->GetGrabbedComponent())
    {
        FVector Origin, Direction;
        if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) Grab->ReleaseComponent();
        else if (PC->DeprojectMousePositionToWorld(Origin,Direction))
            Grab->SetTargetLocation(Origin+Direction*GrabDistance);
    }
    // A repeatable keyboard alternative to dragging and releasing.
    const float Side = float(PC->IsInputKeyDown(EKeys::Right))-float(PC->IsInputKeyDown(EKeys::Left));
    const FVector Right = PC->PlayerCameraManager->GetCameraRotation().RotateVector(FVector::RightVector).GetSafeNormal2D();
    if (Side != 0)
        Body->AddForce(Right*(Side*1800-FVector::DotProduct(Body->GetPhysicsLinearVelocity(),Right)*10),NAME_None,true);
    if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) && !Grab->GetGrabbedComponent())
        Body->AddImpulse(FVector(0,0,440),NAME_None,true);
}
void AJiggleCube::UpdateAirSpin()
{
    if (!Body->IsSimulatingPhysics() || Grab->GetGrabbedComponent())
    {
        bSpinApplied = false;
        return;
    }
    const FVector Centre = Body->Bounds.Origin;
    const FVector Below = Centre - FVector(0,0,Body->Bounds.BoxExtent.Z + 3);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(JiggleGround),false,this);
    if (GetWorld()->LineTraceTestByChannel(Centre,Below,ECC_Visibility,Query))
    {
        bSpinApplied = false;
    }
    else if (!bSpinApplied)
    {
        Body->AddAngularImpulseInDegrees(GetActorQuat().RotateVector(AirSpin),NAME_None,true);
        bSpinApplied = true;
    }
}
void AJiggleCube::Tick(float Dt)
{
    Super::Tick(Dt);
    if (Dt <= SMALL_NUMBER) return;
    UpdateAirSpin();
    const FVector Location = GetActorTransform().TransformPosition(MotionSample);
    const FVector Velocity = Body->IsSimulatingPhysics() ? Body->GetPhysicsLinearVelocityAtPoint(Location) : (Location-PreviousLocation)/Dt;
    const FVector Acceleration = (Velocity-PreviousVelocity)/Dt;
    const float Alpha = 1-FMath::Exp(-Dt/0.055f);
    FilteredAcceleration += Alpha*(Acceleration-FilteredAcceleration);
    FVector Target = -FilteredAcceleration*0.009;
    Target.Z += FMath::Clamp(-Body->GetPhysicsLinearVelocity().Z*0.014,0.,6.);
    Target = GetActorQuat().UnrotateVector(Target);
    Simulation->SetVariableVec3(TEXT("User.Motion"),Target.GetClampedToMaxSize(21));
    PreviousVelocity = Velocity;
    PreviousLocation = Location;
    if (bPreviewControls) HandleControls(Dt);
}
