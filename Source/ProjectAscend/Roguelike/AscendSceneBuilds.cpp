#include "Roguelike/AscendSceneBuilds.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"

namespace SceneSword
{
struct FWetState
{
    double Until = 0.;
    TWeakObjectPtr<UAscendSceneSwordRuntime> Source;
};
// Weak actor keys never keep combatants alive. Water contact and water skills publish the same
// temporary status, so a different player's Thunder runtime can use it after the target moves.
TMap<TWeakObjectPtr<AAscendCharacterBase>,FWetState> WetStates;
void Wet(AAscendCharacterBase* Target,float Duration,UAscendSceneSwordRuntime* Source)
{
    if (!Target || !Target->GetWorld() || Target->IsDead()) { return; }
    const double Until=Target->GetWorld()->GetTimeSeconds()+Duration;
    auto& State=WetStates.FindOrAdd(Target);
    if (Until>=State.Until) { State.Until=Until; State.Source=Source; }
}
bool IsWet(AAscendCharacterBase* Target)
{
    const auto* State=WetStates.Find(Target);
    return Target && Target->GetWorld() && State && State->Source.IsValid() && State->Until>Target->GetWorld()->GetTimeSeconds();
}
bool WaterContact(const AAscendSceneElementSource* Source,FVector Point)
{
    if (!Source) { return false; }
    const FVector Closest=Source->GetClosestPoint(Point);
    // Standing capsules are above the water plane. Vertical tolerance must not also expand
    // a natural pond sideways and turn a dry bank into a conductor.
    return FVector::DistSquared2D(Closest,Point)<=FMath::Square(30.f) && FMath::Abs(Closest.Z-Point.Z)<=160.f;
}
FLinearColor Color(EAscendElement Element)
{
    switch (Element)
    {
        case EAscendElement::Wind: return FLinearColor(.1f,1.f,.7f);
        case EAscendElement::Thunder: return FLinearColor(.65f,.2f,1.f);
        case EAscendElement::Water: return FLinearColor(.05f,.45f,1.f);
        default: return FLinearColor(.7f,.4f,.12f);
    }
}
FVector Contact(const FHitResult& Hit)
{
    return Hit.bStartPenetrating ? FVector(Hit.Location) : FVector(Hit.ImpactPoint);
}
bool Covered(UWorld* World, AActor* Hero, AActor* Target, FVector From, FVector To)
{
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneSwordCover),false,Hero);
    Query.AddIgnoredActor(Target);
    return FAscendCombatOcclusion::IsBlocked(World,From,To,Objects,Query);
}
bool SweepWall(UWorld* World,FHitResult& Hit,FVector From,FVector To,float Radius,FCollisionQueryParams Query)
{
    FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    for (int32 Skipped=0;Skipped<64;++Skipped)
    {
        if (!World->SweepSingleByObjectType(Hit,From,To,FQuat::Identity,Objects,FCollisionShape::MakeSphere(Radius),Query)) { return false; }
        UPrimitiveComponent* Component=Hit.GetComponent();
        if (!Component || Component->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block) { return true; }
        Query.AddIgnoredComponent(Component);
    }
    return true;
}
}

float UAscendSceneBuildDefinition::GetRule(FName Key, float DefaultValue) const
{
    const float* Found = Rules.Find(Key);
    return Found && FMath::IsFinite(*Found) ? *Found : DefaultValue;
}

AAscendSceneBuildVisual::AAscendSceneBuildVisual()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("PresentationRoot"));
    Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ElementSurface"));
    Surface->SetupAttachment(RootComponent);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCanEverAffectNavigation(false);
    Flow = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ElementFlow"));
    Flow->SetupAttachment(RootComponent);
    Flow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Flow->SetCanEverAffectNavigation(false);
    Flow->SetCastShadow(false);
    FX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ElementFX"));
    FX->SetupAttachment(RootComponent);
    FX->SetAutoActivate(false);
    FX->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FX->SetCanEverAffectNavigation(false);
    Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("ElementLabel"));
    Label->SetupAttachment(RootComponent);
    Label->SetHorizontalAlignment(EHTA_Center);
    Label->SetWorldSize(28.f);
    Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Label->SetCastShadow(false);
    SetActorEnableCollision(false);
}
void AAscendSceneBuildVisual::Configure(EAscendElement Element,EAscendSceneVisualRole InVisualRole,
    const FAscendSceneVisualStyle& Style,FVector WorldSize,const FString& Text,bool bShowLabel)
{
    VisualElement=Element; VisualRole=InVisualRole; bLabelsEnabled=bShowLabel;
    ShapeSize=WorldSize.GetAbs()*Style.Scale.GetAbs();
    bProcedural=Style.bUseProceduralShape && Element!=EAscendElement::Earth && InVisualRole!=EAscendSceneVisualRole::Label;
    UStaticMesh* Mesh=Style.Mesh.LoadSynchronous();
    Surface->SetStaticMesh(Mesh);
    Surface->SetVisibility(Mesh!=nullptr && InVisualRole!=EAscendSceneVisualRole::Label);
    Surface->SetCastShadow(Element==EAscendElement::Earth);
    if (Mesh)
    {
        const FVector MeshSize=Mesh->GetBounds().BoxExtent*2.f;
        const FVector MeshScale(ShapeSize.X/FMath::Max(1.f,MeshSize.X),
            ShapeSize.Y/FMath::Max(1.f,MeshSize.Y),ShapeSize.Z/FMath::Max(1.f,MeshSize.Z));
        Surface->SetRelativeScale3D(MeshScale);
        Surface->SetRelativeLocation(-Mesh->GetBounds().Origin*MeshScale);
    }
    if (auto* Material=Style.Material.LoadSynchronous())
    {
        auto* MID = UMaterialInstanceDynamic::Create(Material,this);
        MID->SetVectorParameterValue(TEXT("Color"),Style.Tint);
        MID->SetVectorParameterValue(TEXT("Tint"),Style.Tint);
        Surface->SetMaterial(0,MID);
        Flow->SetMaterial(0,MID);
    }
    FX->SetAsset(Style.Niagara.LoadSynchronous());
    if (auto* System=FX->GetAsset();System && InVisualRole!=EAscendSceneVisualRole::Label)
    {
        FX->SetRelativeScale3D(Style.Scale);
        for (const auto& Pair:Style.NiagaraFloatParameters)
        {
            if (FMath::IsFinite(Pair.Value) && System->GetExposedParameters().IndexOf(
                FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(),Pair.Key))!=INDEX_NONE)
            { FX->SetVariableFloat(Pair.Key,Pair.Value); }
        }
        if (auto* Wind=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
            if (auto* Field=Wind->GetActiveField();Field && Field->Field) { Field->Field->BindNiagara(FX); }
        FX->Activate(true);
    }
    Label->SetAbsolute(false,true,true);
    Label->SetWorldScale3D(FVector::OneVector);
    Label->SetRelativeLocation(InVisualRole==EAscendSceneVisualRole::Mark ? FVector(0,0,120):FVector::ZeroVector);
    Label->SetTextRenderColor(Style.Tint.ToFColor(true));
    RebuildFlow(0.f,1.f);
    SetLabel(Text);
}
void AAscendSceneBuildVisual::Animate(float Phase,float QuantityFraction)
{
    if (bProcedural) { RebuildFlow(Phase,FMath::Clamp(QuantityFraction,0.f,1.f)); }
}
void AAscendSceneBuildVisual::RebuildFlow(float Phase,float QuantityFraction)
{
    const bool bArcPulse=VisualElement==EAscendElement::Thunder &&
        (VisualRole==EAscendSceneVisualRole::Carry || VisualRole==EAscendSceneVisualRole::Mark);
    Flow->SetVisibility(bProcedural && (!bArcPulse || FMath::Frac(Phase*3.f)<.45f));
    if (!bProcedural) { Flow->ClearAllMeshSections(); return; }
    TArray<FVector> Vertices,Normals; TArray<int32> Triangles; TArray<FVector2D> UV;
    TArray<FLinearColor> Colors; TArray<FProcMeshTangent> Tangents;
    const auto Tube=[&](const TArray<FVector>& Points,float HalfWidth,float HalfDepth,bool bTaper)
    {
        constexpr int32 Sides=6;
        const int32 Start=Vertices.Num();
        for (int32 I=0;I<Points.Num();++I)
        {
            const FVector Tangent=(Points[FMath::Min(I+1,Points.Num()-1)]-Points[FMath::Max(0,I-1)]).GetSafeNormal();
            FVector Side=FVector::CrossProduct(FVector::UpVector,Tangent).GetSafeNormal();
            if (Side.IsNearlyZero()) { Side=FVector::RightVector; }
            const FVector Up=FVector::CrossProduct(Tangent,Side).GetSafeNormal();
            const float U=static_cast<float>(I)/FMath::Max(1,Points.Num()-1);
            const float Taper=bTaper ? FMath::Max(.08f,FMath::Sin(PI*U)):1.f;
            for (int32 J=0;J<Sides;++J)
            {
                const float A=2.f*PI*J/Sides;
                const FVector N=(Side*FMath::Cos(A)+Up*FMath::Sin(A)).GetSafeNormal();
                Vertices.Add(Points[I]+(Side*(FMath::Cos(A)*HalfWidth)+Up*(FMath::Sin(A)*HalfDepth))*Taper);
                Normals.Add(N); UV.Emplace(U,J/static_cast<float>(Sides)); Colors.Add(FLinearColor::White);
                Tangents.Emplace(Tangent,false);
                if (I>0)
                {
                    const int32 A0=Start+(I-1)*Sides+J,B0=Start+(I-1)*Sides+(J+1)%Sides;
                    const int32 A1=Start+I*Sides+J,B1=Start+I*Sides+(J+1)%Sides;
                    Triangles.Append({A0,B0,A1,B0,B1,A1});
                }
            }
        }
    };
    const bool bCarry=VisualRole==EAscendSceneVisualRole::Carry;
    const bool bField=VisualRole==EAscendSceneVisualRole::Field;
    const bool bLink=VisualRole==EAscendSceneVisualRole::Link;
    if (VisualElement==EAscendElement::Thunder)
    {
        const int32 Arcs=bCarry ? 3:1;
        for (int32 Arc=0;Arc<Arcs;++Arc)
        {
            TArray<FVector> Points;
            for (int32 I=0;I<=12;++I)
            {
                const float T=I/12.f;
                const float Jag=FMath::Sin(I*13.7f+FMath::FloorToFloat(Phase*14.f)*3.1f+Arc)*
                    FMath::Sin(PI*T);
                if (bCarry)
                {
                    const float A=Phase*.9f+Arc*2.f*PI/3.f+T*.75f;
                    Points.Add(FVector(FMath::Cos(A)*85.f,FMath::Sin(A)*85.f,(-.5f+T)*45.f+Jag*9.f));
                }
                else { Points.Add(FVector((T-.5f)*ShapeSize.X,Jag*FMath::Max(6.f,ShapeSize.Y*1.5f),FMath::Cos(I*9.1f)*Jag*6.f)); }
            }
            Tube(Points,bCarry ? .7f:FMath::Max(.7f,ShapeSize.Y*.12f),.7f,true);
        }
    }
    else if (bCarry || bField)
    {
        const int32 Streams=VisualElement==EAscendElement::Water ? 2:3;
        for (int32 Stream=0;Stream<Streams;++Stream)
        {
            TArray<FVector> Points;
            const float Radius=FMath::Max(30.f,ShapeSize.X*.5f)*(bField ? .45f+.24f*Stream:1.f-.12f*Stream);
            const float Span=VisualElement==EAscendElement::Water ? 1.65f*PI:1.3f*PI;
            for (int32 I=0;I<=30;++I)
            {
                const float T=I/30.f,A=Phase*(bField ? .7f:1.1f)+Stream*2.2f+T*Span;
                const float Lift=bField ? Stream*4.f:FMath::Sin(T*2.f*PI+Phase+Stream)*12.f+Stream*17.f;
                Points.Add(FVector(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,Lift));
            }
            const float Width=VisualElement==EAscendElement::Water ? (3.f+5.f*QuantityFraction):.65f;
            Tube(Points,Width,VisualElement==EAscendElement::Water ? 2.4f:.35f,true);
        }
    }
    else
    {
        const int32 Streams=VisualElement==EAscendElement::Wind ? 3:1;
        for (int32 Stream=0;Stream<Streams;++Stream)
        {
            TArray<FVector> Points;
            for (int32 I=0;I<=26;++I)
            {
                const float T=I/26.f;
                if (VisualElement==EAscendElement::Wind && !bLink)
                {
                    const float A=(T-.5f)*2.8f;
                    Points.Add(FVector((FMath::Cos(A)-1.f)*ShapeSize.X*.45f-Stream*10.f,
                        FMath::Sin(A)*ShapeSize.Y*.5f,FMath::Sin(T*PI+Phase)*4.f+Stream*4.f));
                }
                else { Points.Add(FVector((T-.75f)*ShapeSize.X,FMath::Sin(T*PI*2.f+Phase)*3.f,
                    FMath::Sin(T*PI*3.f+Phase)*FMath::Min(8.f,ShapeSize.Z*.3f))); }
            }
            Tube(Points,VisualElement==EAscendElement::Water ? ShapeSize.Y*.35f:1.2f,
                VisualElement==EAscendElement::Water ? FMath::Max(3.f,ShapeSize.Z*.15f):.45f,true);
        }
    }
    Flow->CreateMeshSection_LinearColor(0,Vertices,Triangles,Normals,UV,Colors,Tangents,false);
}
bool AAscendSceneBuildVisual::UsesAuthoredMesh() const { return Surface && Surface->GetStaticMesh()!=nullptr; }
UStaticMesh* AAscendSceneBuildVisual::GetAuthoredMesh() const { return Surface ? Surface->GetStaticMesh():nullptr; }
int32 AAscendSceneBuildVisual::GetRibbonVertexCount() const
{
    const FProcMeshSection* Section=Flow ? Flow->GetProcMeshSection(0):nullptr;
    return Section ? Section->ProcVertexBuffer.Num():0;
}
void AAscendSceneBuildVisual::SetLabel(const FString& Text)
{
    Label->SetText(FText::FromString(Text));
    Label->SetVisibility(bLabelsEnabled && !Text.IsEmpty());
    if (const auto* PC = UGameplayStatics::GetPlayerController(GetWorld(),0))
    {
        FVector View; FRotator Rotation; PC->GetPlayerViewPoint(View,Rotation);
        Label->SetWorldRotation((View-GetActorLocation()).Rotation());
    }
}
void AAscendSceneBuildVisual::SetMeshVisible(bool bVisible)
{
    Surface->SetVisibility(bVisible && Surface->GetStaticMesh()!=nullptr);
    Flow->SetVisibility(bVisible && bProcedural);
    FX->SetVisibility(bVisible);
}

bool UAscendSceneSwordRuntime::SupportsDefinition(const UAscendBuildDefinition* Definition) const
{
    const auto* D = Cast<UAscendSceneBuildDefinition>(Definition);
    if (!D || !D->SceneResourceProfile || D->Element != RuntimeElement()) { return false; }
    for (const auto& Pair : D->Rules)
    {
        if (Pair.Key.IsNone() || !FMath::IsFinite(Pair.Value) || Pair.Value < 0.f || Pair.Value > 100000.f) { return false; }
    }
    for (const auto& Pair:D->Presentations)
    {
        const auto& Style=Pair.Value;
        if (Style.Scale.ContainsNaN() || Style.Scale.X<=0.f || Style.Scale.Y<=0.f || Style.Scale.Z<=0.f ||
            Style.Scale.GetMax()>100.f || !FMath::IsFinite(Style.Tint.R) || !FMath::IsFinite(Style.Tint.G) ||
            !FMath::IsFinite(Style.Tint.B) || !FMath::IsFinite(Style.Tint.A)) { return false; }
        for (const auto& Parameter:Style.NiagaraFloatParameters)
        { if (Parameter.Key.IsNone() || !FMath::IsFinite(Parameter.Value)) { return false; } }
    }
    return true;
}
void UAscendSceneSwordRuntime::Initialize(UAscendBuildComponent* InBuildComponent)
{
    Super::Initialize(InBuildComponent);
    bShuttingDown = false; SecondaryDamage = 0.f; ElementAttackCount = 0;
    LastElementAttack = LastResourceWindow = MAX_uint64; AppliedCapacityBonus = -1.f;
    PresentationTime=0.f; CarryVisual.Reset(); WeaponCarryVisual.Reset();
}
void UAscendSceneSwordRuntime::Shutdown()
{
    bShuttingDown = true;
    if (auto* Resource = Resources()) { Resource->SetCapacityBonus(0.f); }
    for (auto& Pair : Marks) { if (Pair.Value.Label.IsValid()) { Pair.Value.Label->Destroy(); } }
    Marks.Reset(); LastMarkedWindow.Reset(); Shots.Reset();
    for (auto& Actor : OwnedVisuals) { if (Actor.IsValid()) { Actor->Destroy(); } }
    OwnedVisuals.Reset();
    for (auto& Source : OwnedWater) { if (Source.IsValid()) { Source->Destroy(); } }
    OwnedWater.Reset();
    for (auto It=SceneSword::WetStates.CreateIterator();It;++It)
    { if (!It.Key().IsValid() || It.Value().Source.Get()==this) { It.RemoveCurrent(); } }
    Super::Shutdown();
}
AAscendCharacterBase* UAscendSceneSwordRuntime::Hero() const
{
    return GetBuildComponent() ? Cast<AAscendCharacterBase>(GetBuildComponent()->GetOwner()) : nullptr;
}
UAscendElementResourceComponent* UAscendSceneSwordRuntime::Resources() const
{
    return Hero() ? Hero()->FindComponentByClass<UAscendElementResourceComponent>() : nullptr;
}
const UAscendSceneBuildDefinition* UAscendSceneSwordRuntime::Rules() const
{
    return GetBuildComponent() ? Cast<UAscendSceneBuildDefinition>(GetBuildComponent()->GetActiveDefinition()) : nullptr;
}
float UAscendSceneSwordRuntime::Rule(FName Key, float DefaultValue) const { return Rules() ? Rules()->GetRule(Key,DefaultValue) : DefaultValue; }
float UAscendSceneSwordRuntime::Upgrade(FName Key) const { return GetBuildComponent() ? GetBuildComponent()->GetUpgradeValue(Key) : 0.f; }
bool UAscendSceneSwordRuntime::IsCurrent() const
{
    return !bShuttingDown && GetBuildComponent() && GetBuildComponent()->GetRuntime() == this && Hero() && !Hero()->IsDead() && Rules() &&
        Resources() && Resources()->IsEnabled() && Resources()->GetElement() == RuntimeElement();
}
bool UAscendSceneSwordRuntime::Spend(float Amount)
{
    return IsCurrent() && FMath::IsFinite(Amount) && Amount > 0.f && Resources()->Consume(Amount);
}
float UAscendSceneSwordRuntime::Stock() const { return Resources() ? Resources()->GetStock() : 0.f; }
bool UAscendSceneSwordRuntime::BeginAttack(uint64 AttackId)
{
    if (!IsCurrent() || LastElementAttack == AttackId) { return false; }
    LastElementAttack = AttackId; return true;
}
void UAscendSceneSwordRuntime::SetCapacity(float Bonus)
{
    if (Resources() && !FMath::IsNearlyEqual(AppliedCapacityBonus,Bonus))
    { Resources()->SetCapacityBonus(Bonus); AppliedCapacityBonus = Bonus; }
}
AAscendSceneBuildVisual* UAscendSceneSwordRuntime::Visual(FVector Point,FVector WorldSize,const FString& Text,float Lifetime,EAscendSceneVisualRole Role)
{
    if (!IsCurrent() || GetWorld()->GetNetMode() == NM_DedicatedServer) { return nullptr; }
    FActorSpawnParameters Spawn; Spawn.Owner = Hero(); Spawn.Instigator = Hero();
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor = GetWorld()->SpawnActor<AAscendSceneBuildVisual>(Point,FRotator::ZeroRotator,Spawn);
    if (Actor)
    {
        FAscendSceneVisualStyle Style;
        Style.Tint=SceneSword::Color(RuntimeElement());
        Style.Material=Rules()->PresentationMaterial;
        if (const auto* Config=Rules()->Presentations.Find(Role)) { Style=*Config; }
        else if (Role==EAscendSceneVisualRole::Weapon)
            if (const auto* CarryConfig=Rules()->Presentations.Find(EAscendSceneVisualRole::Carry)) { Style=*CarryConfig; }
        if (RuntimeElement()==EAscendElement::Earth)
        {
            // Earth carries the scene's real rock identity. Never replace its material with
            // the old shared emissive element material when a build omits an override.
            if (Style.Mesh.IsNull() && Resources() && Resources()->GetProfile()) { Style.Mesh=Resources()->GetProfile()->SourceMesh; }
            if (!Rules()->Presentations.Contains(Role)) { Style.Material.Reset(); }
            if (Style.Material.IsNull() && Resources() && Resources()->GetProfile()) { Style.Material=Resources()->GetProfile()->SourceMaterial; }
            Style.bUseProceduralShape=false;
        }
        Actor->Configure(RuntimeElement(),Role,Style,WorldSize,Text,Rules()->bShowWorldLabels);
        if (Lifetime > 0.f) { Actor->SetLifeSpan(Lifetime); }
        OwnedVisuals.Add(Actor);
    }
    return Actor;
}
void UAscendSceneSwordRuntime::Beam(FVector From, FVector To, float Width)
{
    if (auto* Actor = Visual((From+To)*.5,FVector(FVector::Distance(From,To),Width,Width),FString(),.15f,EAscendSceneVisualRole::Link))
    { Actor->SetActorRotation((To-From).Rotation()); }
}
TArray<TPair<AAscendCharacterBase*, FVector>> UAscendSceneSwordRuntime::Targets(FVector Point, float Radius) const
{
    TArray<TPair<AAscendCharacterBase*, FVector>> Result;
    if (!IsCurrent()) { return Result; }
    TArray<FOverlapResult> Hits;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneSwordTargets),false,Hero());
    FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_Pawn);
    GetWorld()->OverlapMultiByObjectType(Hits,Point,FQuat::Identity,Objects,FCollisionShape::MakeSphere(FMath::Clamp(Radius,1.f,2500.f)),Query);
    TMap<AAscendCharacterBase*,FVector> Closest;
    for (const auto& Hit : Hits)
    {
        auto* Target = Cast<AAscendCharacterBase>(Hit.GetActor());
        auto* Primitive = Hit.GetComponent();
        if (!Target || !Primitive || !UAscendMeleeCombatComponent::AreHostile(Hero(),Target)) { continue; }
        const FVector Contact = Primitive->Bounds.GetBox().GetClosestPointTo(Point);
        if (SceneSword::Covered(GetWorld(),Hero(),Target,Point,Contact)) { continue; }
        const FVector* Previous = Closest.Find(Target);
        if (!Previous || FVector::DistSquared(Contact,Point) < FVector::DistSquared(*Previous,Point)) { Closest.Add(Target,Contact); }
    }
    for (const auto& Pair : Closest) { Result.Emplace(Pair.Key,Pair.Value); }
    Result.Sort([&](const auto& A,const auto& B)
    {
        const double DA=FVector::DistSquared(A.Value,Point),DB=FVector::DistSquared(B.Value,Point);
        return FMath::IsNearlyEqual(DA,DB) ? A.Key->GetUniqueID()<B.Key->GetUniqueID() : DA<DB;
    });
    return Result;
}
void UAscendSceneSwordRuntime::PushTarget(AAscendCharacterBase* Target, FVector Point, FVector Direction, float Speed, float Stagger)
{
    if (!IsCurrent() || !IsValid(Target) || Target->IsDead()) { return; }
    Direction=Direction.GetSafeNormal2D();
    if (auto* Slime=Cast<AAscendSlimeCharacter>(Target))
    {
        if (Slime->SlimeSimulation && Speed>0.f) { Slime->SlimeSimulation->ApplyHitImpulse(Point,Direction,150.f,Speed); }
    }
    else if (Speed>0.f)
    {
        FHitResult MoveHit;
        Target->GetCharacterMovement()->SafeMoveUpdatedComponent(Direction*FMath::Min(Speed*.05f,35.f),Target->GetActorQuat(),true,MoveHit);
    }
    if (Stagger>0.f && Target->CrowdControl) { Target->CrowdControl->ApplyStagger(FMath::Clamp(Stagger,.01f,.5f),FVector::ZeroVector); }
}
float UAscendSceneSwordRuntime::Deal(AAscendCharacterBase* Target, FVector Point, float Damage, AActor* Causer, float Push, float Stagger)
{
    if (!IsCurrent() || !IsValid(Target) || Target->IsDead() || Damage<=0.f || !Causer ||
        !UAscendMeleeCombatComponent::AreHostile(Hero(),Target)) { return 0.f; }
    auto* SourceASC=Hero()->GetAbilitySystemComponent(); auto* TargetASC=Target->GetAbilitySystemComponent();
    if (!SourceASC || !TargetASC) { return 0.f; }
    TGuardValue<bool> SecondaryGuard(bInSecondary,true);
    const float Before=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    const FVector Direction=(Point-Causer->GetActorLocation()).GetSafeNormal(SMALL_NUMBER,Hero()->GetActorForwardVector());
    FHitResult Hit(Target,nullptr,Point,-Direction); Hit.TraceStart=Point-Direction; Hit.TraceEnd=Point;
    auto Context=SourceASC->MakeEffectContext(); Context.AddInstigator(Hero(),Causer); Context.AddHitResult(Hit);
    auto Spec=SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(),1.f,Context);
    if (!Spec.IsValid()) { return 0.f; }
    Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Damage);
    Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier,0.f);
    SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data,TargetASC);
    if (!IsCurrent() || !IsValid(TargetASC)) { return 0.f; }
    const float Loss=FMath::Max(0.f,Before-TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()));
    SecondaryDamage+=Loss;
    if (Loss>0.f && !Target->IsDead())
    {
        // The generic hurt reaction supplies its own fixed impulse. This is the elemental
        // force, including the build's push upgrades, and must also reach slime particles.
        if (Push>0.f) { PushTarget(Target,Point,Direction,Push); }
        if (Stagger>0.f && Target->CrowdControl) { Target->CrowdControl->ApplyStagger(FMath::Clamp(Stagger,.01f,.5f),FVector::ZeroVector); }
    }
    return Loss;
}
void UAscendSceneSwordRuntime::Mark(AAscendCharacterBase* Target, FVector Point, int32 Stacks, float Duration)
{
    if (!IsCurrent() || !Target || Target->IsDead() || Stacks<=0) { return; }
    auto& Entry=Marks.FindOrAdd(Target);
    Entry.Stacks=Stacks; Entry.Expires=GetWorld()->GetTimeSeconds()+FMath::Max(.1f,Duration); Entry.Point=Point;
    if (RuntimeElement()==EAscendElement::Water) { SceneSword::Wet(Target,Duration,this); }
    Entry.Anchor.Reset();
    if (const auto* Slime=Cast<AAscendSlimeCharacter>(Target))
    {
        double Best=MAX_dbl;
        for (UBoxComponent* Proxy:Slime->BodyHitProxies)
        {
            if (!IsValid(Proxy) || !Proxy->IsCollisionEnabled()) { continue; }
            const double Distance=Proxy->Bounds.GetBox().ComputeSquaredDistanceToPoint(Point);
            if (Distance<Best) { Best=Distance; Entry.Anchor=Proxy; }
        }
    }
    if (!Entry.Label.IsValid())
    {
        Entry.Label=Visual(Point,FVector(35.f,6.f,8.f),FString(),0.f,EAscendSceneVisualRole::Mark);
    }
}
int32 UAscendSceneSwordRuntime::GetMarkStacks(AAscendCharacterBase* Target) const
{
    const auto* Entry=Marks.Find(Target);
    return Entry && GetWorld() && Entry->Expires>GetWorld()->GetTimeSeconds() ? Entry->Stacks : 0;
}
bool UAscendSceneSwordRuntime::IsTargetWet(AAscendCharacterBase* Target) const
{
    return SceneSword::IsWet(Target) || (Target && InWater(Target->GetActorLocation()));
}
void UAscendSceneSwordRuntime::ClearMark(AAscendCharacterBase* Target)
{
    if (auto* Entry=Marks.Find(Target); Entry && Entry->Label.IsValid()) { Entry->Label->Destroy(); }
    Marks.Remove(Target);
}
bool UAscendSceneSwordRuntime::InWater(FVector Point) const
{
    if (!IsCurrent()) { return false; }
    const auto* Scene=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    if (!Scene) { return false; }
    for (auto* Source:Scene->QuerySources(EAscendElement::Water,Point,165.f,Hero()))
    {
        if (SceneSword::WaterContact(Source,Point)) { return true; }
    }
    return false;
}
AAscendSceneElementSource* UAscendSceneSwordRuntime::WaterPatch(FVector Point,float Quantity,float Radius,float Duration)
{
    if (!IsCurrent() || Quantity<=0.f) { return nullptr; }
    auto* Scene=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    auto* Source=Scene ? Scene->SpawnSource(EAscendElement::Water,Point,Quantity,Radius,Duration,Hero()) : nullptr;
    if (Source) { OwnedWater.Add(Source); }
    return Source;
}
void UAscendSceneSwordRuntime::LaunchShot(FVector Direction,float Damage,float Radius,float Speed,int32 Hits,float Push,
    float Spent,float ReturnAmount,bool bReturnDamage,float HitRefund)
{
    if (!IsCurrent()) { return; }
    Direction=Direction.GetSafeNormal2D();
    const FVector Start=Hero()->GetActorLocation()+Direction*75.f+FVector(0,0,-25.f);
    const FVector Size=RuntimeElement()==EAscendElement::Earth ? FVector(32.f,28.f,38.f):
        FVector(RuntimeElement()==EAscendElement::Wind ? 160.f:190.f,Radius*2.f,RuntimeElement()==EAscendElement::Water ? 22.f:15.f);
    auto* Actor=Visual(Start,Size,FString(),0.f,EAscendSceneVisualRole::Projectile);
    if (!Actor) { return; }
    Actor->SetActorRotation(Direction.Rotation());
    FAscendSceneBuildShot Shot;
    Shot.Visual=Actor; Shot.Direction=Direction; Shot.Damage=Damage; Shot.Radius=Radius; Shot.Speed=Speed;
    Shot.RemainingHits=FMath::Max(1,Hits); Shot.Push=Push; Shot.ResourceSpent=Spent; Shot.ReturnAmount=ReturnAmount;
    Shot.bReturns=ReturnAmount>0.f || RuntimeElement()==EAscendElement::Water;
    Shot.bReturnDamage=bReturnDamage; Shot.HitRefund=HitRefund;
    Shot.OutSeconds=FMath::Clamp(Rule(TEXT("ProjectileRange"),1100.f)/FMath::Max(Speed,1.f),.15f,2.f);
    Shots.Add(MoveTemp(Shot));
}
void UAscendSceneSwordRuntime::OnShotEnded(FAscendSceneBuildShot& Shot,bool bArrived)
{
    if (bArrived && Shot.ReturnAmount>0.f && Resources()) { Resources()->Add(Shot.ReturnAmount); }
}
void UAscendSceneSwordRuntime::Tick(float DeltaTime)
{
    if (!IsCurrent()) { return; }
    const double Now=GetWorld()->GetTimeSeconds();
    PresentationTime+=DeltaTime;
    if (RuntimeElement()!=EAscendElement::Earth && Stock()>KINDA_SMALL_NUMBER)
    {
        if (!CarryVisual.IsValid()) { CarryVisual=Visual(Hero()->GetActorLocation(),FVector(210.f,210.f,40.f),FString(),0.f,EAscendSceneVisualRole::Carry); }
        if (CarryVisual.IsValid())
        {
            CarryVisual->SetActorLocation(Hero()->GetActorLocation()+FVector(0,0,5));
            CarryVisual->Animate(PresentationTime,Stock()/FMath::Max(1.f,Resources()->GetCapacity()));
        }
        if (RuntimeElement()==EAscendElement::Water && Hero()->MeleeCombat && Hero()->MeleeCombat->GetWeaponVisual())
        {
            auto* Weapon=Hero()->MeleeCombat->GetWeaponVisual();
            if (!WeaponCarryVisual.IsValid())
            {
                WeaponCarryVisual=Visual(Weapon->GetComponentLocation(),FVector(100.f,14.f,7.f),FString(),0.f,EAscendSceneVisualRole::Weapon);
                if (WeaponCarryVisual.IsValid())
                {
                    WeaponCarryVisual->AttachToComponent(Weapon,FAttachmentTransformRules::KeepRelativeTransform);
                    const auto* Profile=Hero()->MeleeCombat->Profile.Get();
                    WeaponCarryVisual->SetActorRelativeLocation(Profile ? Profile->BladeBaseOffset+Profile->BladeRotation.RotateVector(FVector(Profile->BladeLength*.55f,0,0)):FVector::ZeroVector);
                    WeaponCarryVisual->SetActorRelativeRotation(Profile ? Profile->BladeRotation:FRotator::ZeroRotator);
                }
            }
            if (WeaponCarryVisual.IsValid()) { WeaponCarryVisual->Animate(PresentationTime,Stock()/FMath::Max(1.f,Resources()->GetCapacity())); }
        }
    }
    else
    {
        if (CarryVisual.IsValid()) { CarryVisual->Destroy(); CarryVisual.Reset(); }
        if (WeaponCarryVisual.IsValid()) { WeaponCarryVisual->Destroy(); WeaponCarryVisual.Reset(); }
    }
    WetScanElapsed+=DeltaTime;
    if ((RuntimeElement()==EAscendElement::Water || RuntimeElement()==EAscendElement::Thunder) && WetScanElapsed>=.2f)
    {
        WetScanElapsed=0.f;
        for (const auto& Pair:Targets(Hero()->GetActorLocation(),900.f))
        { if (InWater(Pair.Value)) { SceneSword::Wet(Pair.Key,Rule(TEXT("ContactWetDuration"),3.f),this); } }
        for (auto It=SceneSword::WetStates.CreateIterator();It;++It)
        { if (!It.Key().IsValid() || !It.Value().Source.IsValid() || It.Key()->IsDead() || It.Value().Until<=Now) { It.RemoveCurrent(); } }
    }
    for (auto It=Marks.CreateIterator();It;++It)
    {
        auto* Target=It.Key().Get(); auto& Entry=It.Value();
        if (!Target || Target->IsDead() || Entry.Expires<=Now)
        {
            if (Entry.Label.IsValid()) { Entry.Label->Destroy(); }
            It.RemoveCurrent(); continue;
        }
        if (Entry.Anchor.IsValid()) { Entry.Point=Entry.Anchor->Bounds.Origin; }
        else { Entry.Point=Target->GetActorLocation(); }
        if (Entry.Label.IsValid())
        {
            Entry.Label->SetActorLocation(Entry.Point);
            Entry.Label->Animate(PresentationTime);
            Entry.Label->SetLabel(FString::Printf(TEXT("%s %d"),RuntimeElement()==EAscendElement::Water ? TEXT("WET"):TEXT("CHARGE"),Entry.Stacks));
        }
    }
    // Damage callbacks may synchronously reset or replace the build. Keep active sweeps on the
    // stack, not in an array that Shutdown can invalidate during ApplyGameplayEffectSpecToTarget.
    TArray<FAscendSceneBuildShot> Active=MoveTemp(Shots);
    for (auto& Shot:Active)
    {
        if (!IsCurrent()) { return; }
        auto* Actor=Shot.Visual.Get(); if (!Actor) { continue; }
        Shot.Age+=DeltaTime;
        bool bEnd=Shot.Age>=Shot.Lifetime, bArrived=false;
        if (!Shot.bReturning && Shot.Age>=Shot.OutSeconds)
        {
            Shot.TurnPoint=Actor->GetActorLocation();
            if (Shot.bReturns)
            { Shot.bReturning=true; if (Shot.bReturnDamage) { Shot.HitTargets.Reset(); } }
            else { bEnd=true; }
        }
        const FVector From=Actor->GetActorLocation();
        FVector Direction=Shot.bReturning ? (Hero()->GetActorLocation()+FVector(0,0,-25.f)-From).GetSafeNormal():Shot.Direction;
        FVector To=From+Direction*Shot.Speed*DeltaTime;
        if (Shot.bReturning && FVector::Distance(Hero()->GetActorLocation()+FVector(0,0,-25.f),From)<Shot.Speed*DeltaTime+50.f)
        { bArrived=true; bEnd=true; }
        FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneSwordShot),false,Hero()); Query.AddIgnoredActor(Actor);
        FHitResult Wall;
        if (!bEnd && SceneSword::SweepWall(GetWorld(),Wall,From,To,FMath::Min(Shot.Radius,20.f),Query))
        {
            To=Wall.Location;
            if (Shot.bReturns && !Shot.bReturning)
            {
                Shot.TurnPoint=To; Shot.bReturning=true;
                if (Shot.bReturnDamage) { Shot.HitTargets.Reset(); }
            }
            else { bEnd=true; }
        }
        if (!bEnd && RuntimeElement()==EAscendElement::Wind)
        {
            if (auto* Environment=GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
            { Environment->FeedFire((From+To)*.5,FMath::Max(Shot.Radius,80.f),DeltaTime); }
        }
        if (!bEnd && (!Shot.bReturning || Shot.bReturnDamage))
        {
            TArray<FHitResult> Contacts;
            FCollisionObjectQueryParams Pawns; Pawns.AddObjectTypesToQuery(ECC_Pawn);
            GetWorld()->SweepMultiByObjectType(Contacts,From,To,FQuat::Identity,Pawns,FCollisionShape::MakeSphere(Shot.Radius),Query);
            for (const FHitResult& Contact:Contacts)
            {
                auto* Target=Cast<AAscendCharacterBase>(Contact.GetActor());
                if (!Target || Shot.HitTargets.Contains(Target) || !UAscendMeleeCombatComponent::AreHostile(Hero(),Target)) { continue; }
                const FVector Point=SceneSword::Contact(Contact);
                if (SceneSword::Covered(GetWorld(),Hero(),Target,From,Point)) { continue; }
                Shot.HitTargets.Add(Target);
                const float Damage=Shot.Damage*(RuntimeElement()==EAscendElement::Water && (GetMarkStacks(Target)>0 || IsTargetWet(Target))
                    ? 1.f+Upgrade(TEXT("TidePressureBonus")):1.f);
                const float Loss=Deal(Target,Point,Damage,Actor,Shot.bReturning ? 0.f:Shot.Push);
                if (!IsCurrent()) { return; }
                if (Loss>0.f)
                {
                    Shot.bAnyHit=true;
                    if (!Shot.bRefundedHit && Shot.HitRefund>0.f && Resources())
                    { Resources()->Add(Shot.HitRefund); Shot.bRefundedHit=true; }
                    OnShotHit(Shot,Target,Point);
                    if (!IsCurrent()) { return; }
                }
                if (--Shot.RemainingHits<=0)
                {
                    if (Shot.bReturns && !Shot.bReturning)
                    { Shot.TurnPoint=Point; Shot.bReturning=true; if (Shot.bReturnDamage) { Shot.HitTargets.Reset(); Shot.RemainingHits=32; } }
                    else if (!Shot.bReturning) { bEnd=true; }
                    break;
                }
            }
        }
        Actor->SetActorLocation(To); Actor->SetActorRotation(Direction.Rotation()); Actor->Animate(Shot.Age);
        if (bEnd)
        {
            if (!bArrived || Shot.TurnPoint.IsNearlyZero()) { Shot.TurnPoint=To; }
            OnShotEnded(Shot,bArrived);
            if (!IsCurrent()) { return; }
            Actor->Destroy();
        }
        else { Shots.Add(MoveTemp(Shot)); }
    }
    OwnedVisuals.RemoveAll([](const auto& Actor){return !Actor.IsValid();});
    OwnedWater.RemoveAll([](const auto& Source){return !Source.IsValid();});
    for (auto It=LastMarkedWindow.CreateIterator();It;++It) { if (!It.Key().IsValid()) { It.RemoveCurrent(); } }
}
FText UAscendSceneSwordRuntime::GetSummaryText() const
{
    return FText::FromString(FString::Printf(TEXT("元素攻击 %d 次 · 元素伤害 %.0f"),ElementAttackCount,SecondaryDamage));
}

// Wind: carried wind permits motion to store momentum; standing still never creates charge.
void UAscendGaleSwordRuntime::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!IsCurrent()) { return; }
    SetCapacity(Upgrade(TEXT("GaleCapacityBonus")));
    const FVector Position=Hero()->GetActorLocation();
    const float Distance=PreviousPosition.IsNearlyZero() ? 0.f:FVector::Dist2D(Position,PreviousPosition);
    PreviousPosition=Position;
    const float MaxMomentum=Rule(TEXT("MaxMomentum"),100.f)+Upgrade(TEXT("GaleMaxMomentumBonus"));
    if (Stock()>0.f && Distance>1.f && Distance<400.f)
    {
        const float Rate=Rule(TEXT("ChargePerMeter"),8.f)*(1.f+Upgrade(TEXT("GaleChargeRateBonus"))+
            (Upgrade(TEXT("GaleMaxMomentumBonus"))>0.f ? .25f:0.f));
        Momentum=FMath::Min(MaxMomentum,Momentum+Distance*.01f*Rate);
    }
    else
    {
        Momentum=FMath::Max(0.f,Momentum-Rule(TEXT("MomentumDecay"),8.f)*DeltaTime*
            (1.f-FMath::Clamp(Upgrade(TEXT("GaleDecayReduction")),0.f,.9f)));
    }
    if (!MomentumLabel.IsValid())
    {
        MomentumLabel=Visual(Position+FVector(0,0,150),FVector(12),FString(),0.f,EAscendSceneVisualRole::Label);
        if (MomentumLabel.IsValid()) { MomentumLabel->SetMeshVisible(false); }
    }
    if (MomentumLabel.IsValid())
    {
        MomentumLabel->SetActorLocation(Position+FVector(0,0,150));
        MomentumLabel->SetLabel(FString::Printf(TEXT("WIND %.0f/%.0f"),Momentum,MaxMomentum));
    }
    if (VortexUntil>GetWorld()->GetTimeSeconds())
    {
        const float Radius=Rule(TEXT("VortexRadius"),480.f)*(1.f+Upgrade(TEXT("GaleSkillRadiusBonus")));
        if (VortexVisual.IsValid())
        {
            VortexVisual->SetActorLocation(Position+FVector(0,0,-50));
            VortexVisual->Animate(PresentationTime);
        }
        for (const auto& Pair:Targets(Position,Radius))
        {
            if (!IsCurrent()) { return; }
            const FVector Direction=(Position-Pair.Value).GetSafeNormal2D();
            if (FVector::Dist2D(Position,Pair.Value)<100.f) { continue; }
            const float Pull=Rule(TEXT("VortexPull"),350.f);
            if (auto* Slime=Cast<AAscendSlimeCharacter>(Pair.Key))
            { Slime->SlimeSimulation->ApplyHitImpulse(Pair.Value,Direction,150.f,Pull*DeltaTime); }
            else { FHitResult MoveHit; Pair.Key->GetCharacterMovement()->SafeMoveUpdatedComponent(Direction*Pull*DeltaTime,Pair.Key->GetActorQuat(),true,MoveHit); }
        }
    }
}
void UAscendGaleSwordRuntime::FireWind(FVector Direction,float Scale,int32 Blades,bool bSkill)
{
    if (!IsCurrent()) { return; }
    const float MaxMomentum=FMath::Max(1.f,Rule(TEXT("MaxMomentum"),100.f)+Upgrade(TEXT("GaleMaxMomentumBonus")));
    const float Damage=Rule(TEXT("BladeDamage"),18.f)*(1.f+Upgrade(TEXT("GaleDamageBonus")))*(1.f+Momentum/MaxMomentum)*Scale;
    const float Radius=Rule(TEXT("BladeRadius"),45.f)*(1.f+Upgrade(TEXT("GaleWidthBonus")))*
        (bSkill ? 1.f+Upgrade(TEXT("GaleSkillRadiusBonus")):1.f);
    const float Push=Rule(TEXT("WindPush"),300.f)*(1.f+Upgrade(TEXT("GalePushBonus")));
    for (int32 Index=0;Index<FMath::Clamp(Blades,1,5);++Index)
    {
        const float Angle=Blades>1 ? (Index-(Blades-1)*.5f)*20.f:0.f;
        LaunchShot(Direction.RotateAngleAxis(Angle,FVector::UpVector),Damage,Radius,Rule(TEXT("BladeSpeed"),1700.f),
            2+FMath::RoundToInt(Upgrade(TEXT("GalePierceBonus"))),Push,0,0,false,Upgrade(TEXT("GaleHitRefund")));
    }
    Momentum=FMath::Max(0.f,Momentum-Rule(TEXT("MomentumSpent"),40.f));
    ++ElementAttackCount;
}
void UAscendGaleSwordRuntime::OnAttackWindow(bool bHeavy,bool bFinisher,int32 SkillSlot,uint64 AttackId,uint64 WindowId)
{
    if (SkillSlot!=0 || !bHeavy || !BeginAttack(AttackId) || !Spend(Rule(TEXT("HeavyCost"),2.f))) { return; }
    FireWind(Hero()->GetActorForwardVector(),1.f,Upgrade(TEXT("GaleCrosswind"))>0.f ? 3:1);
}
void UAscendGaleSwordRuntime::OnDodge()
{
    if (!IsCurrent() || Stock()<=0.f) { return; }
    float Alignment=1.f;
    if (auto* Scene=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>())
    {
        const auto Sources=Scene->QuerySources(EAscendElement::Wind,Hero()->GetActorLocation(),700.f,Hero());
        if (!Sources.IsEmpty())
        {
            const FVector Travel=Hero()->GetVelocity().GetSafeNormal2D();
            if (!Travel.IsNearlyZero()) { Alignment=FMath::Clamp(FVector::DotProduct(Travel,Sources[0]->GetActorForwardVector().GetSafeNormal2D()),0.f,1.f); }
        }
    }
    Momentum=FMath::Min(Rule(TEXT("MaxMomentum"),100.f)+Upgrade(TEXT("GaleMaxMomentumBonus")),
        Momentum+(Rule(TEXT("DodgeMomentum"),10.f)+Upgrade(TEXT("GaleDodgeCharge")))*Alignment);
}
void UAscendGaleSwordRuntime::OnSkillCommitted(int32 SkillSlot)
{
    if (!IsCurrent() || !Spend(Rule(TEXT("SkillCost"),3.f)*(SkillSlot==3 ? 1.5f:1.f))) { return; }
    Momentum=FMath::Min(Rule(TEXT("MaxMomentum"),100.f)+Upgrade(TEXT("GaleMaxMomentumBonus")),Momentum+Upgrade(TEXT("GaleSkillCharge")));
    if (auto* Environment=GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
    { Environment->FeedFire(Hero()->GetActorLocation(),300.f,.3f); }
    if (SkillSlot==1 && Upgrade(TEXT("GaleVortex"))>0.f)
    {
        VortexUntil=GetWorld()->GetTimeSeconds()+Rule(TEXT("VortexDuration"),3.f);
        if (VortexVisual.IsValid()) { VortexVisual->Destroy(); }
        const float Radius=Rule(TEXT("VortexRadius"),480.f)*(1.f+Upgrade(TEXT("GaleSkillRadiusBonus")));
        VortexVisual=Visual(Hero()->GetActorLocation()+FVector(0,0,-50),FVector(Radius*2.f,Radius*2.f,30.f),FString(),Rule(TEXT("VortexDuration"),3.f),EAscendSceneVisualRole::Field);
        ++ElementAttackCount;
    }
    else { FireWind(Hero()->GetActorForwardVector(),SkillSlot==2 ? 1.4f*(1.f+Upgrade(TEXT("GaleIaidoBonus"))):1.2f,SkillSlot==3 ? 3:1,true); }
}
void UAscendGaleSwordRuntime::OnShotHit(FAscendSceneBuildShot& Shot,AAscendCharacterBase* Target,const FVector& Point)
{
    if (IsCurrent())
    {
        if (auto* Environment=GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>()) { Environment->FeedFire(Point,180.f,.25f); }
    }
}
FText UAscendGaleSwordRuntime::GetSummaryText() const
{
    return FText::FromString(FString::Printf(TEXT("风势 %.0f · 风袭 %d 次 · 风伤 %.0f"),Momentum,ElementAttackCount,SecondaryDamage));
}

// Thunder: blade marks are conductors, while actual water/electric sources can bridge a gap.
void UAscendConduitSwordRuntime::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (IsCurrent()) { SetCapacity(Upgrade(TEXT("ConduitCapacityBonus"))); }
}
void UAscendConduitSwordRuntime::OnDirectHit(const FAscendBuildHit& Hit)
{
    auto* Target=Hit.Target.Get();
    if (!IsCurrent() || bInSecondary || !Target || Target->IsDead() || Hit.bHeavy || Hit.SkillSlot!=0) { return; }
    if (const uint64* Last=LastMarkedWindow.Find(Target);Last && *Last==Hit.WindowId) { return; }
    if (LastResourceWindow!=Hit.WindowId)
    { LastResourceWindow=Hit.WindowId; bWindowPaid=Spend(Rule(TEXT("MarkCost"),1.f)); }
    if (!bWindowPaid) { return; }
    LastMarkedWindow.Add(Target,Hit.WindowId);
    const int32 Stacks=FMath::Min(3+FMath::RoundToInt(Upgrade(TEXT("ConduitMarkStackBonus"))),GetMarkStacks(Target)+1);
    Mark(Target,Hit.Point,Stacks,Rule(TEXT("MarkDuration"),6.f)+Upgrade(TEXT("ConduitMarkDurationBonus")));
}
void UAscendConduitSwordRuntime::OnAttackWindow(bool bHeavy,bool bFinisher,int32 SkillSlot,uint64 AttackId,uint64 WindowId)
{
    if (SkillSlot==0 && bHeavy && BeginAttack(AttackId)) { Chain(Hero()->GetActorLocation(),0); }
}
void UAscendConduitSwordRuntime::OnSkillCommitted(int32 SkillSlot)
{
    if (IsCurrent()) { Chain(Hero()->GetActorLocation(),SkillSlot); }
}
void UAscendConduitSwordRuntime::Chain(FVector Origin,int32 SkillSlot)
{
    if (!IsCurrent()) { return; }
    const float Cost=FMath::Max(1.f,Rule(SkillSlot>0 ? TEXT("SkillCost"):TEXT("HeavyCost"),SkillSlot>0 ? 4.f:2.f)-
        Upgrade(SkillSlot>0 ? TEXT("ConduitSkillCostReduction"):TEXT("ConduitCostReduction")));
    const float Radius=Rule(TEXT("ChainRadius"),420.f)*(1.f+Upgrade(TEXT("ConduitRangeBonus")));
    auto* Scene=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    auto Candidates=Targets(Origin,Radius);
    bool bHasConductor=false;
    for (const auto& Pair:Candidates) { if (GetMarkStacks(Pair.Key)>0 || IsTargetWet(Pair.Key)) { bHasConductor=true; break; } }
    if (!bHasConductor && Scene)
    {
        bHasConductor=!Scene->QuerySources(EAscendElement::Water,Origin,Radius,Hero()).IsEmpty() ||
            !Scene->QuerySources(EAscendElement::Thunder,Origin,Radius,Hero()).IsEmpty();
    }
    if (!bHasConductor || !Spend(Cost)) { return; }
    ++ElementAttackCount; ++ChainCount;
    const int32 Jumps=FMath::Clamp(3+FMath::RoundToInt(Upgrade(TEXT("ConduitJumpBonus")))+
        (SkillSlot>0 ? FMath::RoundToInt(Upgrade(TEXT("ConduitSkillJumpBonus"))):0),1,12);
    const float BaseDamage=Rule(TEXT("ChainDamage"),16.f)*(1.f+Upgrade(TEXT("ConduitDamageBonus")));
    float Refund=0.f;
    FVector Current=Origin;
    TSet<TWeakObjectPtr<AAscendCharacterBase>> Visited;
    TSet<TWeakObjectPtr<AAscendSceneElementSource>> Relays;
    int32 Sent=0;
    for (int32 Step=0;Step<Jumps+8 && Sent<Jumps;++Step)
    {
        if (!IsCurrent()) { return; }
        Candidates=Targets(Current,Radius);
        AAscendCharacterBase* Next=nullptr; FVector Point=Current;
        for (const auto& Pair:Candidates)
        {
            if (Visited.Contains(Pair.Key)) { continue; }
            bool bConnected=GetMarkStacks(Pair.Key)>0 || IsTargetWet(Pair.Key);
            if (!bConnected && Scene)
            {
                for (auto* Water:Scene->QuerySources(EAscendElement::Water,Current,165.f,Hero()))
                {
                    if (SceneSword::WaterContact(Water,Current) && SceneSword::WaterContact(Water,Pair.Value))
                    { bConnected=true; break; }
                }
                if (!bConnected)
                {
                    bConnected=!Scene->QuerySources(EAscendElement::Thunder,Pair.Value,100.f,Hero()).IsEmpty();
                }
            }
            if (bConnected) { Next=Pair.Key; Point=Pair.Value; break; }
        }
        if (!Next)
        {
            AAscendSceneElementSource* Relay=nullptr;
            if (Scene)
            {
                for (EAscendElement Element:{EAscendElement::Water,EAscendElement::Thunder})
                {
                    for (auto* Source:Scene->QuerySources(Element,Current,Radius,Hero()))
                    {
                        const FVector RelayPoint=Source->GetClosestPoint(Current);
                        if (Relays.Contains(Source) || FVector::DistSquared(Current,RelayPoint)<FMath::Square(20.f)) { continue; }
                        if (SceneSword::Covered(GetWorld(),Hero(),Source,Current,RelayPoint)) { continue; }
                        Relay=Source; Point=RelayPoint; break;
                    }
                    if (Relay) { break; }
                }
            }
            if (!Relay) { break; }
            Relays.Add(Relay); Beam(Current,Point); Current=Point; continue;
        }
        Visited.Add(Next);
        const int32 Stacks=GetMarkStacks(Next);
        const bool Wet=IsTargetWet(Next);
        auto* Causer=Visual(Current,FVector(30.f,8.f,8.f),FString(),.2f,EAscendSceneVisualRole::Impact);
        Beam(Current,Point,7.f);
        const float Damage=BaseDamage*(1.f+.15f*Stacks)*(Wet ? 1.f+Upgrade(TEXT("ConduitWetBonus")):1.f);
        const float Loss=Deal(Next,Point,Damage,Causer,0.f,Rule(TEXT("ShockDuration"),.08f)+Upgrade(TEXT("ConduitStunBonus")));
        if (!IsCurrent()) { return; }
        if (Loss>0.f)
        {
            if (Stacks>0) { Refund+=Upgrade(TEXT("ConduitHitRefund")); }
            if (Stacks>1 && !Next->IsDead()) { Mark(Next,Point,Stacks-1,Rule(TEXT("MarkDuration"),6.f)+Upgrade(TEXT("ConduitMarkDurationBonus"))); }
            else { ClearMark(Next); }
            if (SkillSlot>0 && Stacks>=3 && Upgrade(TEXT("ConduitOverload"))>0.f)
            {
                for (const auto& Pair:Targets(Point,180.f))
                {
                    if (Pair.Key!=Next) { Deal(Pair.Key,Pair.Value,BaseDamage*.5f,Causer,0.f,.08f); }
                    if (!IsCurrent()) { return; }
                }
            }
        }
        if (Sent==0 && Upgrade(TEXT("ConduitStorm"))>0.f)
        {
            for (const auto& Pair:Targets(Point,Radius*.7f))
            {
                if (Visited.Contains(Pair.Key) || (GetMarkStacks(Pair.Key)<=0 && !IsTargetWet(Pair.Key))) { continue; }
                Visited.Add(Pair.Key); Beam(Point,Pair.Value,4.f);
                Deal(Pair.Key,Pair.Value,BaseDamage*.6f,Causer,0.f,.06f);
                if (!IsCurrent()) { return; }
                break;
            }
        }
        Current=Point; ++Sent;
    }
    if (IsCurrent() && Resources())
    {
        if (Upgrade(TEXT("ConduitClosedLoop"))>0.f && Sent>0) { Refund+=Cost*.3f; }
        Resources()->Add(FMath::Min(Refund,Cost*.8f));
    }
}
FText UAscendConduitSwordRuntime::GetSummaryText() const
{
    return FText::FromString(FString::Printf(TEXT("导电目标 %d · 雷链 %d 次 · 雷伤 %.0f"),Marks.Num(),ChainCount,SecondaryDamage));
}

// Water: the carried quantity becomes a returning stream plus finite, collectible water patches.
void UAscendTideSwordRuntime::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!IsCurrent()) { return; }
    SetCapacity(Upgrade(TEXT("TideCapacityBonus")));
    if (ReturnPushAt>0. && GetWorld()->GetTimeSeconds()>=ReturnPushAt)
    {
        ReturnPushAt=0.;
        for (const auto& Pair:Targets(ReturnCenter,ReturnRadius))
        {
            if (GetMarkStacks(Pair.Key)>0 || IsTargetWet(Pair.Key))
            { PushTarget(Pair.Key,Pair.Value,Pair.Value-ReturnCenter,Rule(TEXT("WaterPush"),450.f)*(1.f+Upgrade(TEXT("TidePushBonus"))),.08f); }
            if (!IsCurrent()) { return; }
        }
    }
}
void UAscendTideSwordRuntime::OnDirectHit(const FAscendBuildHit& Hit)
{
    auto* Target=Hit.Target.Get();
    if (!IsCurrent() || bInSecondary || !Target || Target->IsDead() || Hit.bHeavy || Hit.SkillSlot!=0) { return; }
    if (const uint64* Last=LastMarkedWindow.Find(Target);Last && *Last==Hit.WindowId) { return; }
    if (LastResourceWindow!=Hit.WindowId)
    {
        LastResourceWindow=Hit.WindowId; bWindowPaid=Spend(Rule(TEXT("WetCost"),1.f));
        if (bWindowPaid) { WaterPatch(Hit.Point,Rule(TEXT("WetCost"),1.f),140.f,Rule(TEXT("WaterDuration"),8.f)+Upgrade(TEXT("TideWaterDurationBonus"))); }
    }
    if (!bWindowPaid) { return; }
    LastMarkedWindow.Add(Target,Hit.WindowId);
    Mark(Target,Hit.Point,1,Rule(TEXT("WetDuration"),5.f)+Upgrade(TEXT("TideWetDurationBonus")));
    int32 Extra=FMath::RoundToInt(Upgrade(TEXT("TideSplashBonus")));
    for (const auto& Pair:Targets(Hit.Point,230.f))
    {
        if (Extra<=0) { break; }
        if (Pair.Key==Target || GetMarkStacks(Pair.Key)>0) { continue; }
        if (!Spend(1.f)) { break; }
        Mark(Pair.Key,Pair.Value,1,Rule(TEXT("WetDuration"),5.f)+Upgrade(TEXT("TideWetDurationBonus")));
        WaterPatch(Pair.Value,1.f,100.f,Rule(TEXT("WaterDuration"),8.f)+Upgrade(TEXT("TideWaterDurationBonus")));
        --Extra;
    }
}
void UAscendTideSwordRuntime::FireWater(float Cost,float Scale)
{
    if (!Spend(Cost)) { return; }
    const float Recover=FMath::Clamp(Rule(TEXT("RecoveryFraction"),.45f)+Upgrade(TEXT("TideRecoveryBonus")),0.f,.9f);
    LaunchShot(Hero()->GetActorForwardVector(),Rule(TEXT("WaterDamage"),18.f)*(1.f+Upgrade(TEXT("TideDamageBonus")))*Scale,
        Rule(TEXT("WaterWidth"),55.f)*(1.f+Upgrade(TEXT("TideWidthBonus"))),Rule(TEXT("WaterSpeed"),1400.f),12,
        Rule(TEXT("WaterPush"),450.f)*(1.f+Upgrade(TEXT("TidePushBonus"))),Cost,Cost*Recover,Upgrade(TEXT("TideReturnWave"))>0.f);
    ++ElementAttackCount;
}
void UAscendTideSwordRuntime::OnAttackWindow(bool bHeavy,bool bFinisher,int32 SkillSlot,uint64 AttackId,uint64 WindowId)
{
    if (SkillSlot==0 && bHeavy && BeginAttack(AttackId)) { FireWater(Rule(TEXT("HeavyCost"),2.f)); }
}
void UAscendTideSwordRuntime::OnDodge()
{
    if (IsCurrent() && Upgrade(TEXT("TideDodgeRecovery"))>0.f) { ReclaimWater(Upgrade(TEXT("TideDodgeRecovery"))); }
}
void UAscendTideSwordRuntime::ReclaimWater(float Amount)
{
    if (!IsCurrent() || !Resources()) { return; }
    auto* Scene=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    if (!Scene) { return; }
    float Remaining=FMath::Min(Amount,Resources()->GetCapacity()-Resources()->GetStock());
    for (auto* Source:Scene->QuerySources(EAscendElement::Water,Hero()->GetActorLocation(),300.f,Hero()))
    {
        if (Remaining<=0.f) { break; }
        const float Taken=Source->TakeQuantity(Remaining);
        WaterRecovered+=Resources()->Add(Taken); Remaining-=Taken;
    }
}
void UAscendTideSwordRuntime::OnSkillCommitted(int32 SkillSlot)
{
    if (!IsCurrent()) { return; }
    const float Cost=FMath::Max(1.f,Rule(TEXT("SkillCost"),4.f)-Upgrade(TEXT("TideSkillCostReduction")));
    if (SkillSlot==2) { FireWater(Cost,1.4f); return; }
    if (!Spend(Cost)) { return; }
    ++ElementAttackCount;
    FVector Center=Hero()->GetActorLocation();
    if (auto* Scene=GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>())
    {
        auto Sources=Scene->QuerySources(EAscendElement::Water,Center,550.f,Hero());
        if (!Sources.IsEmpty()) { Center=Sources[0]->GetClosestPoint(Center); }
    }
    const float Radius=Rule(TEXT("ReturnRadius"),450.f)*(1.f+Upgrade(TEXT("TideSkillRadiusBonus")));
    WaterPatch(Center,Cost,Radius*.6f,(Rule(TEXT("WaterDuration"),8.f)+Upgrade(TEXT("TideWaterDurationBonus")))*
        (Upgrade(TEXT("TideStillWater"))>0.f ? 2.f:1.f));
    auto* Causer=Visual(Center,FVector(Radius*2.f,Radius*2.f,12.f),FString(),.4f,EAscendSceneVisualRole::Field);
    for (const auto& Pair:Targets(Center,Radius))
    {
        const bool WasWet=GetMarkStacks(Pair.Key)>0 || IsTargetWet(Pair.Key);
        Mark(Pair.Key,Pair.Value,1,Rule(TEXT("WetDuration"),5.f)+Upgrade(TEXT("TideWetDurationBonus")));
        Deal(Pair.Key,Pair.Value,Rule(TEXT("WaterDamage"),18.f)*(1.f+Upgrade(TEXT("TideDamageBonus"))) *
            (WasWet ? 1.f+Upgrade(TEXT("TidePressureBonus")):1.f),Causer,0.f,Upgrade(TEXT("TideStillWater"))>0.f ? .12f:0.f);
        if (!IsCurrent()) { return; }
        const FVector Direction=WasWet ? Center-Pair.Value:Pair.Value-Center;
        PushTarget(Pair.Key,Pair.Value,Direction,Rule(TEXT("WaterPush"),450.f)*(1.f+Upgrade(TEXT("TidePushBonus"))));
    }
    if (Upgrade(TEXT("TideUndertow"))>0.f)
    { ReturnPushAt=GetWorld()->GetTimeSeconds()+.3; ReturnCenter=Center; ReturnRadius=Radius; }
}
void UAscendTideSwordRuntime::OnShotHit(FAscendSceneBuildShot& Shot,AAscendCharacterBase* Target,const FVector& Point)
{
    if (!IsCurrent()) { return; }
    Mark(Target,Point,1,Rule(TEXT("WetDuration"),5.f)+Upgrade(TEXT("TideWetDurationBonus")));
    if (Shot.bReturning) { PushTarget(Target,Point,Hero()->GetActorLocation()-Point,Shot.Push,Upgrade(TEXT("TideStillWater"))>0.f ? .1f:0.f); }
}
void UAscendTideSwordRuntime::OnShotEnded(FAscendSceneBuildShot& Shot,bool bArrived)
{
    if (!IsCurrent()) { return; }
    const float Before=Stock();
    Super::OnShotEnded(Shot,bArrived);
    if (!IsCurrent()) { return; }
    WaterRecovered+=FMath::Max(0.f,Stock()-Before);
    // The outgoing and returning stream share one finite budget. Any part not returned lives
    // at the actual endpoint as a temporary source, never as a second free carried quantity.
    const float Residue=FMath::Max(0.f,Shot.ResourceSpent-(bArrived ? Shot.ReturnAmount:0.f));
    WaterPatch(Shot.TurnPoint,Residue,140.f,Rule(TEXT("WaterDuration"),8.f)+Upgrade(TEXT("TideWaterDurationBonus")));
}
FText UAscendTideSwordRuntime::GetSummaryText() const
{
    return FText::FromString(FString::Printf(TEXT("湿润目标 %d · 回收水 %.1f · 水伤 %.0f"),Marks.Num(),WaterRecovered,SecondaryDamage));
}

// Earth: the same six finite pieces provide defense and projectiles. Damage never borrows mana.
int32 UAscendStoneSwordRuntime::GetShardCount() const { return FMath::Clamp(FMath::FloorToInt(Stock()+KINDA_SMALL_NUMBER),0,6); }
float UAscendStoneSwordRuntime::GetShieldDurability() const
{
    float Total=0.f; for (float Health:ShardDurability) { Total+=Health; } return Total;
}
void UAscendStoneSwordRuntime::SyncShards()
{
    if (!IsCurrent()) { return; }
    const int32 Count=GetShardCount();
    const float Max=FMath::Max(1.f,Rule(TEXT("ShardDurability"),20.f)+Upgrade(TEXT("StoneDurabilityBonus")));
    for (float& Health:ShardDurability) { Health=FMath::Clamp(Health+Max-PreviousMaxDurability,0.f,Max); }
    PreviousMaxDurability=Max;
    while (ShardDurability.Num()>Count)
    {
        ShardDurability.Pop();
        if (!ShardVisuals.IsEmpty()) { if (ShardVisuals.Last().IsValid()) { ShardVisuals.Last()->Destroy(); } ShardVisuals.Pop(); }
    }
    while (ShardDurability.Num()<Count)
    {
        ShardDurability.Add(Max);
        ShardVisuals.Add(Visual(Hero()->GetActorLocation(),FVector(30.f,24.f,38.f),FString(),0.f,EAscendSceneVisualRole::Carry));
    }
}
void UAscendStoneSwordRuntime::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!IsCurrent()) { return; }
    SyncShards(); OrbitTime+=DeltaTime;
    for (int32 Index=0;Index<ShardVisuals.Num();++Index)
    {
        if (auto* Actor=ShardVisuals[Index].Get())
        {
            const float Angle=OrbitTime*95.f+Index*360.f/FMath::Max(1,ShardVisuals.Num());
            const FVector Radial=FVector::ForwardVector.RotateAngleAxis(Angle,FVector::UpVector);
            Actor->SetActorLocation(Hero()->GetActorLocation()+Radial*105.f+FVector(0,0,10+15*FMath::Sin(OrbitTime*2+Index)));
            Actor->SetActorRotation(FRotator(Index*37.f,Angle,Index*53.f));
        }
    }
}
float UAscendStoneSwordRuntime::AbsorbIncomingDamage(float Damage)
{
    if (!IsCurrent() || !FMath::IsFinite(Damage) || Damage<=0.f) { return Damage; }
    SyncShards();
    float Remaining=Damage;
    while (Remaining>0.f && !ShardDurability.IsEmpty() && IsCurrent())
    {
        float Efficiency=1.f+Upgrade(TEXT("StoneBlockEfficiency"));
        if (Resources()->IsGathering()) { Efficiency+=Upgrade(TEXT("StoneGatherProtection")); }
        if (ShardDurability.Num()==1 && Upgrade(TEXT("StoneLastBastion"))>0.f) { Efficiency*=2.f; }
        Efficiency=FMath::Max(.1f,Efficiency);
        const float Absorbed=FMath::Min(Remaining,ShardDurability[0]*Efficiency);
        Remaining-=Absorbed; ShardDurability[0]-=Absorbed/Efficiency; DamageBlocked+=Absorbed;
        if (ShardDurability[0]<=KINDA_SMALL_NUMBER)
        {
            if (!Resources()->Consume(1.f)) { break; }
            ShardDurability.RemoveAt(0);
            if (!ShardVisuals.IsEmpty())
            {
                if (ShardVisuals[0].IsValid()) { ShardVisuals[0]->Destroy(); }
                ShardVisuals.RemoveAt(0);
            }
            if (ShardDurability.IsEmpty() && Upgrade(TEXT("StoneLastBastion"))>0.f)
            {
                for (const auto& Pair:Targets(Hero()->GetActorLocation(),220.f))
                { PushTarget(Pair.Key,Pair.Value,Pair.Value-Hero()->GetActorLocation(),400.f,.1f); }
            }
        }
        else { break; }
    }
    return FMath::Max(0.f,Remaining);
}
void UAscendStoneSwordRuntime::FireStones(int32 Count,float Scale)
{
    if (!IsCurrent()) { return; }
    SyncShards(); Count=FMath::Min(Count,GetShardCount());
    if (Count<=0 || !Spend(static_cast<float>(Count))) { return; }
    for (int32 Index=0;Index<Count;++Index)
    {
        float HealthFraction=1.f;
        if (!ShardDurability.IsEmpty())
        {
            HealthFraction=ShardDurability.Last()/FMath::Max(1.f,PreviousMaxDurability); ShardDurability.Pop();
            if (!ShardVisuals.IsEmpty()) { if (ShardVisuals.Last().IsValid()) { ShardVisuals.Last()->Destroy(); } ShardVisuals.Pop(); }
        }
        const float Angle=Count>1 ? (Index-(Count-1)*.5f)*14.f:0.f;
        const float Fraction=FMath::Clamp(Upgrade(TEXT("StoneHitReturn"))+(Upgrade(TEXT("StoneReturning"))>0.f ? .5f:0.f),0.f,1.f);
        LaunchShot(Hero()->GetActorForwardVector().RotateAngleAxis(Angle,FVector::UpVector),
            Rule(TEXT("StoneDamage"),22.f)*(1.f+Upgrade(TEXT("StoneDamageBonus")))*Scale*(.5f+.5f*HealthFraction),
            Rule(TEXT("StoneRadius"),27.f),Rule(TEXT("StoneSpeed"),1600.f)*(1.f+Upgrade(TEXT("StoneSpeedBonus"))),
            1+FMath::RoundToInt(Upgrade(TEXT("StonePierceBonus"))),Rule(TEXT("StonePush"),450.f)*(1.f+Upgrade(TEXT("StonePushBonus"))),1.f,Fraction);
    }
    ++ElementAttackCount;
}
void UAscendStoneSwordRuntime::OnAttackWindow(bool bHeavy,bool bFinisher,int32 SkillSlot,uint64 AttackId,uint64 WindowId)
{
    if (SkillSlot==0 && bHeavy && BeginAttack(AttackId)) { FireStones(1,1.f); }
}
void UAscendStoneSwordRuntime::OnSkillCommitted(int32 SkillSlot)
{
    if (!IsCurrent()) { return; }
    const int32 Reserve=FMath::Clamp(FMath::RoundToInt(Upgrade(TEXT("StoneGuardReserve"))),0,2);
    const int32 Available=FMath::Max(0,GetShardCount()-Reserve);
    const int32 Desired=SkillSlot==3 && Upgrade(TEXT("StoneBarrage"))>0.f ? Available:
        (SkillSlot==3 ? 3:2)+FMath::RoundToInt(Upgrade(TEXT("StoneSkillCountBonus")));
    FireStones(FMath::Min(Available,Desired),1.f+Upgrade(TEXT("StoneSkillDamageBonus")));
}
void UAscendStoneSwordRuntime::OnShotHit(FAscendSceneBuildShot& Shot,AAscendCharacterBase* Target,const FVector& Point)
{
    if (!IsCurrent()) { return; }
    const float Radius=Rule(TEXT("ShatterRadius"),90.f)*(1.f+Upgrade(TEXT("StoneShatterRadiusBonus")));
    for (const auto& Pair:Targets(Point,Radius))
    {
        if (Pair.Key!=Target && !Shot.HitTargets.Contains(Pair.Key))
        { Deal(Pair.Key,Pair.Value,Shot.Damage*.25f,Shot.Visual.Get(),Shot.Push*.3f); }
        if (!IsCurrent()) { return; }
    }
}
void UAscendStoneSwordRuntime::OnShotEnded(FAscendSceneBuildShot& Shot,bool bArrived)
{
    if (!IsCurrent() || !bArrived || !Shot.bAnyHit) { return; }
    ReturnedFragments+=Shot.ReturnAmount;
    const float Whole=FMath::FloorToFloat(ReturnedFragments);
    if (Whole>=1.f && Resources())
    {
        const float Accepted=Resources()->Add(Whole);
        ReturnedFragments-=Whole;
        // Capacity overflow dissipates instead of becoming an invisible unlimited reserve.
        if (Accepted<Whole) { ReturnedFragments=0.f; }
    }
}
void UAscendStoneSwordRuntime::Shutdown()
{
    ShardDurability.Reset(); ShardVisuals.Reset(); ReturnedFragments=0.f;
    Super::Shutdown();
}
FText UAscendStoneSwordRuntime::GetSummaryText() const
{
    return FText::FromString(FString::Printf(TEXT("环盾 %d/6片 · 耐久 %.0f · 吸收 %.0f伤害 · 投石伤害 %.0f"),
        GetShardCount(),GetShieldDurability(),DamageBlocked,SecondaryDamage));
}
