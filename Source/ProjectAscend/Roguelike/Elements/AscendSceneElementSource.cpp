#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Energy/AscendEnergyComponent.h"
#include "Energy/AscendEnergyOrb.h"
#include "Energy/AscendEnergyProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/PackageName.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "AscendWindNinjaBridge.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "Kismet/GameplayStatics.h"

namespace
{
FLinearColor SourceColor(EAscendElement Element)
{
    switch(Element)
    {
    case EAscendElement::Fire: return FLinearColor(1.f,.12f,.015f);
    case EAscendElement::Water: return FLinearColor(.03f,.35f,1.f);
    case EAscendElement::Wind: return FLinearColor(.08f,1.f,.6f);
    case EAscendElement::Thunder: return FLinearColor(.6f,.08f,1.f);
    case EAscendElement::Earth: return FLinearColor(.55f,.3f,.075f);
    default: return FLinearColor(.2f,.8f,1.f);
    }
}
}

AAscendSceneElementSource::AAscendSceneElementSource()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickInterval = .2f;
    Collision = CreateDefaultSubobject<USphereComponent>(TEXT("SourceCollision"));
    SetRootComponent(Collision);
    Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Collision->SetCollisionObjectType(ECC_WorldDynamic);
    Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
    Collision->SetGenerateOverlapEvents(false);
    Collision->SetCanEverAffectNavigation(false);
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SourceMesh"));
    Mesh->SetupAttachment(Collision);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    Mesh->SetHiddenInGame(true);
    SourceFX=CreateDefaultSubobject<UNiagaraComponent>(TEXT("ElementSourceFX"));
    SourceFX->SetupAttachment(Collision);
    SourceFX->SetAutoActivate(false);
    SourceFX->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SourceFX->SetCanEverAffectNavigation(false);
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SourceLabel"));
    Label->SetupAttachment(Collision);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetVerticalAlignment(EVRTA_TextCenter);
    Label->SetWorldSize(18.f);
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Label->SetCastShadow(false);
    Label->SetVisibility(false);
}

void AAscendSceneElementSource::Initialize(EAscendElement InElement, float InQuantity, float InRadius, float InLifetime,
    AActor* InOwner, bool bInBreakableRock, bool bInEnergyCrystal, int32 InRoomId)
{
    if (!HasAuthority() || !FMath::IsFinite(InQuantity) || InQuantity <= 0.f || !FMath::IsFinite(InRadius) || InRadius <= 0.f ||
        !FMath::IsFinite(InLifetime) || InLifetime < 0.f || (InElement == EAscendElement::None && !bInEnergyCrystal))
    { Destroy(); return; }
    SetOwner(InOwner);
    Element = bInBreakableRock ? EAscendElement::Earth : InElement;
    Quantity = InitialQuantity = FMath::Clamp(InQuantity,.01f,1000.f);
    if(Element==EAscendElement::Earth)
    {
        Quantity=InitialQuantity=FMath::FloorToFloat(Quantity);
        if(Quantity<1.f) {Destroy();return;}
    }
    Radius = FMath::Clamp(InRadius,10.f,1000.f);
    RoomId = InRoomId;
    bBreakableRock = bInBreakableRock;
    bEnergyCrystal = bInEnergyCrystal;
    bBroken = false;
    ThunderPulseElapsed=.5f;
    SetActorTickEnabled(BoundWind.IsValid() || (Element==EAscendElement::Thunder && !bEnergyCrystal && GetNetMode()!=NM_DedicatedServer));
    PresentationProfile=nullptr;
    BreakHealth = FMath::IsFinite(BreakHealth) ? FMath::Clamp(BreakHealth,1.f,10000.f) : 15.f;
    SetLifeSpan(InLifetime > 0.f ? FMath::Clamp(InLifetime,.1f,120.f) : 0.f);
    if(Element==EAscendElement::Water)
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ElementWaterGround),false,this);
        if(InOwner) Query.AddIgnoredActor(InOwner);
        FHitResult Ground;
        if(GetWorld()->LineTraceSingleByChannel(Ground,GetActorLocation()+FVector(0,0,80),GetActorLocation()-FVector(0,0,700),ECC_Visibility,Query))
        {SetActorLocation(Ground.ImpactPoint+Ground.ImpactNormal*2.f);SetActorRotation(FRotationMatrix::MakeFromZ(Ground.ImpactNormal).Rotator());}
    }
    if (auto* Scene = GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>()) Scene->RegisterSource(this);
    UpdatePresentation();
}

void AAscendSceneElementSource::EndPlay(const EEndPlayReason::Type Reason)
{
    if(bOwnsWind && BoundWind.IsValid())
    {
        BoundWind->SetMotorEnabled(false);
        if(AActor* MotorOwner=BoundWind->GetOwner(); MotorOwner && MotorOwner!=GetOwner()) MotorOwner->Destroy();
    }
    if (UWorld* World = GetWorld())
        if (auto* Scene = World->GetSubsystem<UAscendSceneElementSubsystem>()) Scene->UnregisterSource(this);
    Super::EndPlay(Reason);
}

bool AAscendSceneElementSource::IsGatherable() const
{
    return Quantity > KINDA_SMALL_NUMBER && !IsActorBeingDestroyed() && !bEnergyCrystal && (!bBreakableRock || bBroken) &&
        !bWindWaiting && (!BoundWind.IsValid() || (BoundWind->bEnabled && !BoundWind->bPlaybackFinished));
}

float AAscendSceneElementSource::TakeQuantity(float Requested)
{
    if (!HasAuthority() || !IsGatherable() || !FMath::IsFinite(Requested) || Requested <= 0.f) return 0.f;
    float Taken = FMath::Min(Quantity,Requested);
    if (Element == EAscendElement::Earth) Taken = FMath::FloorToFloat(Taken + KINDA_SMALL_NUMBER);
    if (Taken <= 0.f) return 0.f;
    Quantity = FMath::Max(0.f,Quantity-Taken);
    if (Quantity <= KINDA_SMALL_NUMBER) Destroy();
    else UpdatePresentation();
    return Taken;
}

bool AAscendSceneElementSource::ApplyWeaponHit(AActor* Attacker, float Damage)
{
    const auto* Character = Cast<AAscendCharacterBase>(Attacker);
    if (!HasAuthority() || !IsValid(Attacker) || !Attacker->HasAuthority() || (Character && Character->IsDead()) || bBroken ||
        (!bBreakableRock && !bEnergyCrystal) || !FMath::IsFinite(Damage) || Damage <= 0.f) return false;
    BreakHealth -= Damage;
    if (BreakHealth > 0.f) return true;
    if (bEnergyCrystal)
    {
        const auto* Energy = Attacker->FindComponentByClass<UAscendEnergyComponent>();
        const UAscendEnergyProfile* EnergyProfile = Energy ? Energy->ResolveProfile() : nullptr;
        if (!EnergyProfile) EnergyProfile = LoadObject<UAscendEnergyProfile>(nullptr,TEXT("/Game/Combat/Energy/DA_EnergyDrop.DA_EnergyDrop"));
        UClass* OrbClass = EnergyProfile && EnergyProfile->OrbClass ? EnergyProfile->OrbClass.Get() : AAscendEnergyOrb::StaticClass();
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AAscendEnergyOrb* Orb = GetWorld()->SpawnActor<AAscendEnergyOrb>(OrbClass,GetActorLocation()+FVector(0,0,30),FRotator::ZeroRotator,Params);
        if (!Orb) { BreakHealth = 1.f; return false; }
        Orb->InitializeOrb(10.f,EnergyProfile,1); // One ordinary, LT-collectable Mana orb, once.
        bBroken = true;
        Destroy();
        return true;
    }
    bBroken = true;
    if(BoundInstances.IsValid() && BoundInstances->IsValidInstance(BoundInstanceIndex))
    {
        FTransform Hidden=BoundInstanceTransform;
        Hidden.SetScale3D(FVector::ZeroVector);
        BoundInstances->UpdateInstanceTransform(BoundInstanceIndex,Hidden,true,true,true);
    }
    if(BoundRockCollision.IsValid()) BoundRockCollision->DestroyComponent();
    if(BoundRockBounds.IsValid) SetActorLocation(FVector(BoundRockBounds.GetCenter().X,BoundRockBounds.GetCenter().Y,BoundRockBounds.Min.Z+18.f));
    if (auto* Environment = GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
        Environment->EmitSceneEffect(GetActorLocation(),EAscendSceneEffect::Dust,FMath::Min(Radius,120.f),1.f,.7f);
    UpdatePresentation();
    return true;
}

FText AAscendSceneElementSource::GetSourceLabel() const
{
    const TCHAR* Name = TEXT("元素");
    if (bEnergyCrystal) return FText::FromString(TEXT("能量结晶 · 10蓝"));
    if (bBreakableRock && !bBroken) return FText::FromString(TEXT("岩块 · 挥剑击碎"));
    switch(Element)
    {
    case EAscendElement::Fire: Name=TEXT("火"); break;
    case EAscendElement::Water: Name=TEXT("水"); break;
    case EAscendElement::Wind: Name=TEXT("风"); break;
    case EAscendElement::Thunder: Name=TEXT("雷"); break;
    case EAscendElement::Earth: Name=TEXT("土片"); break;
    default: break;
    }
    return FText::FromString(FString::Printf(TEXT("%s %.1f"),Name,Quantity));
}

void AAscendSceneElementSource::UpdatePresentation()
{
    const bool bSolid = (bBreakableRock || bEnergyCrystal) && !bBroken;
    const FLinearColor Color = SourceColor(Element);
    Collision->SetSphereRadius(bSolid ? FMath::Clamp(Radius,25.f,75.f) : 10.f);
    Collision->SetCollisionEnabled(bSolid && !BoundInstances.IsValid() ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    Collision->SetCollisionResponseToChannel(ECC_Visibility,bSolid ? ECR_Block : ECR_Ignore);
    Collision->SetCollisionResponseToChannel(ECC_Pawn,bSolid ? ECR_Block : ECR_Ignore);
    auto* Profile=ResolvePresentationProfile();
    UStaticMesh* Asset=nullptr;
    UMaterialInterface* Parent=nullptr;
    if(Profile)
    {
        Asset=(bEnergyCrystal ? Profile->EnergyCrystalMesh:Profile->SourceMesh).LoadSynchronous();
        Parent=(bEnergyCrystal ? Profile->EnergyCrystalMaterial:Profile->SourceMaterial).LoadSynchronous();
        if(Element==EAscendElement::Water && !HasSurface())
        {
            Asset=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
            Parent=Profile->WaterMaterial.LoadSynchronous();
        }
    }
    if(Asset && Mesh->GetStaticMesh()!=Asset) {Mesh->SetStaticMesh(Asset);Material=nullptr;}
    if(!Material && Asset)
    {
        if(!Parent && Mesh->GetNumMaterials()>0) Parent=Mesh->GetMaterial(0);
        if(Parent) {Material=UMaterialInstanceDynamic::Create(Parent,this);Mesh->SetMaterial(0,Material);}
    }
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Color"),Color);
        Material->SetScalarParameterValue(TEXT("Glow"),bSolid ? 2.f : 4.f);
    }
    const float Size=bEnergyCrystal ? 95.f:38.f;
    FVector Scale(Asset ? Size/FMath::Max(1.,Asset->GetBounds().BoxExtent.GetMax()*2.):1.f);
    Scale*=Profile && FMath::IsFinite(Profile->SourceVisualScale) ? FMath::Clamp(Profile->SourceVisualScale,.01f,20.f):1.f;
    if(Element==EAscendElement::Water) Scale=FVector(Radius/50.f,Radius/50.f,1.f);
    Mesh->SetRelativeScale3D(Scale);
    Mesh->SetHiddenInGame(!Asset || HasSurface() || (BoundInstances.IsValid()&&!bBroken) || (Element==EAscendElement::Water&&!Parent));
    if(Profile && !bEnergyCrystal && Element!=EAscendElement::Earth && Element!=EAscendElement::Water)
    {
        if(auto* System=Profile->SourceNiagara.LoadSynchronous())
        {
            if(SourceFX->GetAsset()!=System) {SourceFX->SetAsset(System);SourceFX->SetRelativeScale3D(FVector(FMath::Clamp(Radius/160.f,.3f,3.f)));}
            if(System->GetExposedParameters().IndexOf(FNiagaraVariable(FNiagaraTypeDefinition::GetColorDef(),TEXT("User.Color")))!=INDEX_NONE)
                SourceFX->SetVariableLinearColor(TEXT("User.Color"),Color);
            if(System->GetExposedParameters().IndexOf(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(),TEXT("User.Quantity")))!=INDEX_NONE)
                SourceFX->SetVariableFloat(TEXT("User.Quantity"),Quantity);
            if(Element!=EAscendElement::Thunder && !bWindWaiting && !SourceFX->IsActive())
            {
                // Several authored element effects sample the shared wind DI.
                // BindNiagara itself checks for the exact exposed DI type.
                if(auto* Registry=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
                    if(auto* Field=Registry->GetActiveField(); Field && Field->Field) Field->Field->BindNiagara(SourceFX);
                SourceFX->Activate(true);
            }
        }
    }
    Label->SetRelativeLocation(FVector(0,0,Size+28.f));
    Label->SetTextRenderColor(Color.ToFColor(true));
    Label->SetText(GetSourceLabel());
    if(Element==EAscendElement::Thunder) UpdateThunderPresentation(0.f);
}

void AAscendSceneElementSource::UpdateThunderPresentation(float DeltaSeconds)
{
    if(!GetWorld() || GetNetMode()==NM_DedicatedServer || bEnergyCrystal || Quantity<=KINDA_SMALL_NUMBER || IsActorBeingDestroyed()) return;
    const APawn* Player=UGameplayStatics::GetPlayerPawn(this,0);
    if(!Player || FVector::DistSquared(Player->GetActorLocation(),GetActorLocation())>FMath::Square(1400.f))
    {
        if(SourceFX->IsActive()) SourceFX->DeactivateImmediate();
        ThunderPulseElapsed=.5f; // Returning within range gets an immediate visual pulse.
        return;
    }
    ThunderPulseElapsed+=FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.f,DeltaSeconds):0.f;
    if(!SourceFX->GetAsset() || ThunderPulseElapsed<.5f) return;
    ThunderPulseElapsed=0.f;
    // The authored electric arc is a burst. Replay it while the finite source
    // exists instead of leaving an invisible, still-collectable charge behind.
    if(auto* Registry=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
        if(auto* Field=Registry->GetActiveField(); Field && Field->Field) Field->Field->BindNiagara(SourceFX);
    SourceFX->Activate(true);
}

UAscendElementResourceProfile* AAscendSceneElementSource::ResolvePresentationProfile()
{
    if(PresentationProfile) return PresentationProfile;
    if(GetOwner())
        if(auto* Resources=GetOwner()->FindComponentByClass<UAscendElementResourceComponent>(); Resources && Resources->GetElement()==Element)
            if(Resources->GetProfile()) return PresentationProfile=Resources->GetProfile();
    static const TCHAR* Names[]={TEXT("Fire"),TEXT("Wind"),TEXT("Thunder"),TEXT("Water"),TEXT("Fire"),TEXT("Earth")};
    const int32 Index=FMath::Clamp(int32(Element),0,5);
    const FString Package=FString(TEXT("/Game/Roguelike/Elements/DA_Resources_"))+Names[Index];
    if(FPackageName::DoesPackageExist(Package)) PresentationProfile=LoadObject<UAscendElementResourceProfile>(nullptr,*(Package+TEXT(".DA_Resources_")+Names[Index]));
    return PresentationProfile;
}

void AAscendSceneElementSource::BindRockInstance(UInstancedStaticMeshComponent* Instances,int32 InstanceIndex,UPrimitiveComponent* RockCollision)
{
    if(!HasAuthority() || !Instances || !Instances->IsValidInstance(InstanceIndex) || !bBreakableRock) return;
    BoundInstances=Instances;BoundInstanceIndex=InstanceIndex;BoundRockCollision=RockCollision;
    Instances->GetInstanceTransform(InstanceIndex,BoundInstanceTransform,true);
    if(Instances->GetStaticMesh()) BoundRockBounds=Instances->GetStaticMesh()->GetBoundingBox().TransformBy(BoundInstanceTransform);
    UpdatePresentation();
}

void AAscendSceneElementSource::BindWindMotor(UAscendWindMotorComponent* Motor,float ActiveLifetime,bool bOwnMotor)
{
    if(!HasAuthority() || !Motor || Element!=EAscendElement::Wind) return;
    BoundWind=Motor;bOwnsWind=bOwnMotor;
    SetActorRotation(Motor->GetComponentRotation());
    WindActiveLifetime=FMath::Clamp(ActiveLifetime,1.f,120.f);
    bWindWaiting=true;Motor->SetMotorEnabled(false);SourceFX->DeactivateImmediate();
    SetLifeSpan(0.f);SetActorTickEnabled(true);
}

void AAscendSceneElementSource::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(Element==EAscendElement::Thunder)
    {
        UpdateThunderPresentation(DeltaSeconds);
        return;
    }
    if(!BoundWind.IsValid()) {if(bOwnsWind) Destroy();return;}
    if(bWindWaiting)
    {
        const APawn* Player=Cast<APawn>(GetOwner());
        if(!Player) Player=UGameplayStatics::GetPlayerPawn(this,0);
        const auto* Profile=ResolvePresentationProfile();
        const float ActivationRadius=Profile && FMath::IsFinite(Profile->LocalWindActivationRadius) ? FMath::Clamp(Profile->LocalWindActivationRadius,200.f,2000.f):1400.f;
        if(!Player || FVector::DistSquared(Player->GetActorLocation(),GetActorLocation())>FMath::Square(ActivationRadius)) return;
        bWindWaiting=false;
        BoundWind->SetMotorEnabled(true);SetLifeSpan(WindActiveLifetime);UpdatePresentation();
        if(auto* Registry=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
            if(auto* Field=Registry->GetActiveField(); Field && Field->Field) Field->Field->BindNiagara(SourceFX);
    }
    if(!BoundWind->bEnabled || BoundWind->bPlaybackFinished) Destroy();
}

FBox AAscendSceneElementSource::GetWeaponBounds() const
{
    return BoundRockCollision.IsValid() ? BoundRockCollision->Bounds.GetBox():FBox(GetActorLocation()-FVector(FMath::Clamp(Radius,25.f,75.f)),GetActorLocation()+FVector(FMath::Clamp(Radius,25.f,75.f)));
}

bool AAscendSceneElementSource::IntersectsWeaponBox(const FTransform& Pose,FVector HalfExtent) const
{
    const UBoxComponent* Box=Cast<UBoxComponent>(BoundRockCollision.Get());
    if(!Box)
        return FBox(-HalfExtent,HalfExtent).ComputeSquaredDistanceToPoint(Pose.InverseTransformPositionNoScale(GetActorLocation()))<=FMath::Square(FMath::Clamp(Radius,25.f,75.f));
    const FTransform Other=Box->GetComponentTransform();
    const FVector Extent=Box->GetScaledBoxExtent(),Delta=Other.GetLocation()-Pose.GetLocation();
    const FVector A[]={Pose.GetUnitAxis(EAxis::X),Pose.GetUnitAxis(EAxis::Y),Pose.GetUnitAxis(EAxis::Z)};
    const FVector B[]={Other.GetUnitAxis(EAxis::X),Other.GetUnitAxis(EAxis::Y),Other.GetUnitAxis(EAxis::Z)};
    auto Separated=[&](FVector Axis)
    {
        if(Axis.SizeSquared()<1.e-8) return false;
        double Reach=0.;
        for(int32 I=0;I<3;++I) Reach+=FMath::Abs(FVector::DotProduct(Axis,A[I]))*HalfExtent[I]+FMath::Abs(FVector::DotProduct(Axis,B[I]))*Extent[I];
        return FMath::Abs(FVector::DotProduct(Axis,Delta))>Reach+KINDA_SMALL_NUMBER;
    };
    for(int32 I=0;I<3;++I) {if(Separated(A[I])||Separated(B[I])) return false;for(int32 J=0;J<3;++J) if(Separated(FVector::CrossProduct(A[I],B[J]))) return false;}
    return true;
}

void AAscendSceneElementSource::ConfigureSurface(const TArray<FVector>& WorldVertices, const TArray<int32>& Triangles)
{
    SurfaceVertices.Reset();
    SurfaceTriangles.Reset();
    SurfaceBounds=FBox(ForceInit);
    // A failed natural-water registration must never silently turn into a gatherable
    // sphere, which would allow drawing water from dry terrain around its origin.
    if (WorldVertices.Num() < 3 || WorldVertices.Num() > 65536 || Triangles.IsEmpty() || Triangles.Num() > 196608 || Triangles.Num()%3!=0)
    { Destroy(); return; }
    for (const FVector& Vertex : WorldVertices) if (Vertex.ContainsNaN()) { Destroy(); return; }
    SurfaceVertices = WorldVertices;
    for(const FVector& Vertex:WorldVertices) SurfaceBounds+=Vertex;
    for (int32 I=0; I+2<Triangles.Num(); I+=3)
    {
        const int32 A=Triangles[I],B=Triangles[I+1],C=Triangles[I+2];
        if (!SurfaceVertices.IsValidIndex(A) || !SurfaceVertices.IsValidIndex(B) || !SurfaceVertices.IsValidIndex(C))
        { Destroy(); return; }
        if (FVector::CrossProduct(SurfaceVertices[B]-SurfaceVertices[A],SurfaceVertices[C]-SurfaceVertices[A]).SizeSquared() < SMALL_NUMBER) continue;
        SurfaceTriangles.Append({A,B,C});
    }
    if (SurfaceTriangles.IsEmpty()) { Destroy(); return; }
    UpdatePresentation();
}

FVector AAscendSceneElementSource::GetClosestPoint(FVector QueryPosition) const
{
    if (QueryPosition.ContainsNaN()) return GetActorLocation();
    if (!HasSurface())
    {
        if(Element==EAscendElement::Wind && BoundWind.IsValid())
        {
            const auto* Motor=BoundWind.Get();
            const auto* Profile=Motor->Profile.Get();
            const FTransform Transform=Motor->GetComponentTransform();
            FVector Local=Transform.InverseTransformPositionNoScale(QueryPosition);
            const auto Shape=Profile ? Profile->Shape:Motor->Shape;
            if(Shape==EAscendWindMotorShape::Box)
            {
                const FVector Extent=Profile ? Profile->BoxExtent.GetAbs():Motor->BoxExtent.GetAbs();
                for(int32 I=0;I<3;++I) Local[I]=FMath::Clamp(Local[I],-Extent[I],Extent[I]);
            }
            else Local=Local.GetClampedToMaxSize(Profile ? Profile->Radius:Motor->Radius);
            return Transform.TransformPositionNoScale(Local);
        }
        if(Element==EAscendElement::Water)
        {
            FVector Delta=QueryPosition-GetActorLocation();Delta.Z=0;
            return GetActorLocation()+Delta.GetClampedToMaxSize(Radius);
        }
        const FVector Delta=QueryPosition-GetActorLocation();
        return GetActorLocation()+Delta.GetClampedToMaxSize(Radius);
    }
    FVector Result=GetActorLocation();
    double Best=MAX_dbl;
    for(int32 I=0;I+2<SurfaceTriangles.Num();I+=3)
    {
        const FVector Point=FMath::ClosestPointOnTriangleToPoint(QueryPosition,SurfaceVertices[SurfaceTriangles[I]],SurfaceVertices[SurfaceTriangles[I+1]],SurfaceVertices[SurfaceTriangles[I+2]]);
        const double Distance=FVector::DistSquared(QueryPosition,Point);
        if(Distance<Best) {Best=Distance;Result=Point;}
    }
    return Result;
}

bool AAscendSceneElementSource::IsInRange(FVector QueryPosition,float QueryRadius) const
{
    if(QueryPosition.ContainsNaN() || !FMath::IsFinite(QueryRadius) || QueryRadius<=0.f) return false;
    if(HasSurface())
    {
        if(!SurfaceBounds.IsValid || SurfaceBounds.ComputeSquaredDistanceToPoint(QueryPosition)>FMath::Square(QueryRadius)) return false;
        return FVector::DistSquared(QueryPosition,GetClosestPoint(QueryPosition))<=FMath::Square(QueryRadius);
    }
    if(BoundWind.IsValid() || Element==EAscendElement::Water) return FVector::DistSquared(QueryPosition,GetClosestPoint(QueryPosition))<=FMath::Square(QueryRadius);
    return FVector::DistSquared(QueryPosition,GetActorLocation())<=FMath::Square(QueryRadius+Radius);
}

FBox AAscendSceneElementSource::GetContactBounds() const
{
    if(HasSurface()) return SurfaceBounds.ExpandBy(5.f);
    const FVector Extent=Element==EAscendElement::Water ? FVector(Radius,Radius,5):FVector(Radius);
    return FBox(GetActorLocation()-Extent,GetActorLocation()+Extent);
}

bool AAscendSceneElementSource::TouchesStem(FVector Root,float Height,FVector& OutContact) const
{
    if(!IsGatherable() || Root.ContainsNaN() || !FMath::IsFinite(Height) || Height<0.f) return false;
    if(!HasSurface())
    {
        if(Element==EAscendElement::Water)
        {
            OutContact=FVector(Root.X,Root.Y,FMath::Clamp(GetActorLocation().Z,Root.Z,Root.Z+Height));
            return FMath::Abs(OutContact.Z-GetActorLocation().Z)<=5.f && FVector::DistSquared2D(OutContact,GetActorLocation())<=FMath::Square(Radius);
        }
        OutContact=FVector(Root.X,Root.Y,FMath::Clamp(GetActorLocation().Z,Root.Z,Root.Z+Height));
        return FVector::DistSquared(OutContact,GetActorLocation())<=FMath::Square(Radius);
    }
    const FVector Probe(Root.X,Root.Y,FMath::Clamp(GetActorLocation().Z,Root.Z,Root.Z+Height));
    const FVector Surface=GetClosestPoint(Probe);
    OutContact=FVector(Root.X,Root.Y,FMath::Clamp(Surface.Z,Root.Z,Root.Z+Height));
    // Only the actual triangle can wet a stem; the bounds alone never create water on shore.
    return FVector::DistSquared(OutContact,Surface)<=FMath::Square(5.f);
}
