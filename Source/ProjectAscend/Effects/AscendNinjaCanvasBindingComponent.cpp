#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "FluidNinjaCppComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

UAscendNinjaCanvasBindingComponent::UAscendNinjaCanvasBindingComponent()
{
 PrimaryComponentTick.bCanEverTick = true;
 PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}
bool UAscendNinjaCanvasBindingComponent::BindNiagara(UNiagaraComponent* Niagara, bool LocalSpace)
{
 if (!IsValid(Niagara) || !Niagara->GetAsset() || Niagara->GetAsset()->GetExposedParameters().IndexOf(
  FNiagaraVariable(FNiagaraTypeDefinition::GetMatrix4Def(), TEXT("User.NinjaWorldToCanvas"))) == INDEX_NONE) return false;
 if (!Bound.Contains(Niagara))
 {
  Niagara->SetForceSolo(true);
  Niagara->SetTickGroup(TG_PostUpdateWork);
  Niagara->AddTickPrerequisiteComponent(this);
 }
 Bound.Add(Niagara, LocalSpace);
 UpdateNiagara(Niagara, LocalSpace);
 return true;
}
void UAscendNinjaCanvasBindingComponent::BeginPlay()
{
 Super::BeginPlay();
 RefreshBindings();
}
void UAscendNinjaCanvasBindingComponent::RefreshBindings()
{
 if (DiscoverOwnerComponents && GetOwner())
 {
  TInlineComponentArray<UNiagaraComponent*> Components(GetOwner());
  for (UNiagaraComponent* Niagara : Components)
   if (!Bound.Contains(Niagara) && (NiagaraComponentNames.IsEmpty() || NiagaraComponentNames.Contains(Niagara->GetFName())))
    BindNiagara(Niagara, SourceParticlesLocalSpace);
 }
 for (auto It = Bound.CreateIterator(); It; ++It)
 {
  if (UNiagaraComponent* Niagara = It.Key().Get()) UpdateNiagara(Niagara, It.Value());
  else It.RemoveCurrent();
 }
}
void UAscendNinjaCanvasBindingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
 Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
 RefreshBindings();
}
void UAscendNinjaCanvasBindingComponent::UpdateNiagara(UNiagaraComponent* Niagara, bool LocalSpace)
{
 APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
 UFluidNinjaCppComponent* Canvas = Player ? Player->FindComponentByClass<UFluidNinjaCppComponent>() : nullptr;
 UStaticMeshComponent* Mesh = Canvas ? Canvas->TraceMeshComponent : nullptr;
 UTextureRenderTarget2D* Target = Canvas ? Cast<UTextureRenderTarget2D>(Canvas->InputRenderTarget) : nullptr;
 bool Enabled = WritingEnabled && Canvas && Canvas->InitDone && !Canvas->DisableComponent && !Canvas->TickBlocker
  && Canvas->UseRenderTargetAsInput && Canvas->SignedVelocityRenderTargetInput && Target && Mesh && Mesh->GetStaticMesh();
 if (Enabled)
 {
  const FBox Bounds = Mesh->GetStaticMesh()->GetBoundingBox();
  const FVector Size = Bounds.GetSize();
  const FTransform Transform = Mesh->GetComponentTransform();
  const FVector Scale = Transform.GetScale3D().GetAbs();
  Enabled = Size.X > UE_SMALL_NUMBER && Size.Y > UE_SMALL_NUMBER && Scale.X > UE_SMALL_NUMBER && Scale.Y > UE_SMALL_NUMBER;
  if (Enabled)
  {
   FMatrix LocalToUnit = FMatrix::Identity;
   LocalToUnit.M[0][0] = 1.0 / Size.X; LocalToUnit.M[1][1] = 1.0 / Size.Y;
   LocalToUnit.M[3][0] = -Bounds.Min.X / Size.X; LocalToUnit.M[3][1] = -Bounds.Min.Y / Size.Y;
   Niagara->SetVariableMatrix(TEXT("User.NinjaWorldToCanvas"), Transform.ToInverseMatrixWithScale() * LocalToUnit);
   Niagara->SetVariableMatrix(TEXT("User.NinjaSourceLocalToWorld"), LocalSpace ? Niagara->GetComponentTransform().ToMatrixWithScale() : FMatrix::Identity);
   Niagara->SetVariableVec3(TEXT("User.NinjaCanvasOrigin"), Transform.TransformPosition(Bounds.GetCenter()));
   Niagara->SetVariableVec3(TEXT("User.NinjaCanvasNormal"), Transform.GetUnitAxis(EAxis::Z));
   Niagara->SetVariableVec2(TEXT("User.WorldGridExtents"), FVector2D(Size.X * Scale.X, Size.Y * Scale.Y));
   Niagara->SetVariableInt(TEXT("User.NumCellsX"), Target->SizeX); Niagara->SetVariableInt(TEXT("User.NumCellsY"), Target->SizeY);
   Niagara->SetVariableTextureRenderTarget(TEXT("User.TextureRenderTarget"), Target);
  }
 }
 Niagara->SetVariableFloat(TEXT("User.NinjaCanvasEnabled"), Enabled ? 1.f : 0.f);
}
void UAscendNinjaCanvasBindingComponent::EndPlay(const EEndPlayReason::Type Reason)
{
 for (const auto& Entry : Bound)
  if (UNiagaraComponent* Niagara = Entry.Key.Get())
  {
   Niagara->SetVariableFloat(TEXT("User.NinjaCanvasEnabled"), 0.f);
   Niagara->RemoveTickPrerequisiteComponent(this);
  }
 Bound.Empty();
 Super::EndPlay(Reason);
}
