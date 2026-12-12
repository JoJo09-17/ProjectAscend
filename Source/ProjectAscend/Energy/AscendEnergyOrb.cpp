#include "Energy/AscendEnergyOrb.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Energy/AscendEnergyProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "FluidNinjaCppComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAscendEnergyOrb::AAscendEnergyOrb()
{
	CanvasBinding = CreateDefaultSubobject<UAscendNinjaCanvasBindingComponent>(TEXT("NinjaCanvasBinding"));
	CanvasBinding->DiscoverOwnerComponents = false;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	OrbMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OrbMesh"));
	SetRootComponent(OrbMesh);
	// No collision at all: absorption is a radius query on the holder, so an orb must never push a
	// character, block a swing or show up in a melee sweep.
	OrbMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbMesh->SetCollisionProfileName(TEXT("NoCollision"));
	OrbMesh->SetGenerateOverlapEvents(false);
	OrbMesh->SetCanEverAffectNavigation(false);
	OrbMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded()) { OrbMesh->SetStaticMesh(SphereMesh.Object); }

	// The Niagara look rides on the mesh: one root, one transform, so a pull cannot desync the two.
	OrbFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("OrbFX"));
	OrbFX->SetupAttachment(OrbMesh);
	OrbFX->SetAutoActivate(false);
	OrbFX->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrbFX->SetGenerateOverlapEvents(false);
	OrbFX->bAffectDistanceFieldLighting = false;
}

bool AAscendEnergyOrb::UsesNiagaraVisual() const
{
	return OrbFX != nullptr && OrbFX->GetAsset() != nullptr;
}

void AAscendEnergyOrb::InitializeOrb(float InEnergy, const UAscendEnergyProfile* Profile, int32 SpawnCountOverride)
{
	Energy = FMath::Max(InEnergy, 0.f);
	const float OrbRadius = Profile ? FMath::Max(Profile->OrbRadius, 1.f) : 18.f;
	VisualRadius = OrbRadius;
	// The engine's basic sphere is 100 cm across, so the radius maps straight onto a scale factor.
	if (OrbMesh && OrbMesh->GetStaticMesh())
	{
		OrbMesh->SetRelativeScale3D(FVector(OrbRadius / SphereAssetRadius));
	}

	// A dynamic instance keeps the profile's tint authoritative over whatever material the asset or
	// the effect carries, which is why the sphere material and the sprite material are both optional.
	UMaterialInterface* Material = Profile && Profile->OrbMaterial
		? Profile->OrbMaterial.Get()
		: (OrbMesh ? OrbMesh->GetMaterial(0) : nullptr);
	OrbMaterialInstance = Material ? UMaterialInstanceDynamic::Create(Material, this) : nullptr;
	if (OrbMaterialInstance && OrbMesh)
	{
		// The glow material exposes its tint as "Color"; materials without it simply ignore the set.
		OrbMaterialInstance->SetVectorParameterValue(TEXT("Color"),
			Profile ? Profile->OrbColor : FLinearColor(0.15f, 0.65f, 1.f));
		OrbMaterialInstance->SetScalarParameterValue(TEXT("Glow"), Profile ? Profile->OrbGlow : 6.f);
		OrbMesh->SetMaterial(0, OrbMaterialInstance);
	}

	UNiagaraSystem* SystemAsset = Profile ? Profile->OrbNiagaraSystem.Get() : nullptr;
	if (OrbFX && SystemAsset)
	{
		// The effect is authored to read as a ball roughly 40 cm across, so the profile radius scales
		// it instead of being baked into every module.
		OrbFX->SetRelativeScale3D(FVector(OrbRadius * 2.f / SphereAssetRadius));
		OrbFX->SetAsset(SystemAsset);
		// Write before activation so the first spawn burst uses the DA count. Match the exposed
		// type: Niagara user parameters can be authored as either an integer or a float.
		const int32 SpawnCount = SpawnCountOverride >= 0 ? SpawnCountOverride : (Profile ? FMath::Max(Profile->OrbsPerKill, 0) : 1);
		const FName SpawnCountName(TEXT("User.spawncount"));
		if (SystemAsset->GetExposedParameters().IndexOf(FNiagaraVariable(
			FNiagaraTypeDefinition::GetFloatDef(), SpawnCountName)) != INDEX_NONE)
		{
			OrbFX->SetVariableFloat(SpawnCountName, static_cast<float>(SpawnCount));
		}
		else
		{
			OrbFX->SetVariableInt(SpawnCountName, SpawnCount);
		}
		bUsesNinjaCanvas = SystemAsset->GetExposedParameters().IndexOf(FNiagaraVariable(
			FNiagaraTypeDefinition::GetMatrix4Def(), TEXT("User.NinjaWorldToCanvas"))) != INDEX_NONE;
		SetActorTickEnabled(bUsesNinjaCanvas);
		if (bUsesNinjaCanvas)
		{
			// Particle positions remain at the orb; only the capture projection belongs to the player.
			OrbFX->SetVariableVec3(TEXT("User.ProjectilePosition"), FVector::ZeroVector);
			OrbFX->SetVariableFloat(TEXT("User.NinjaCanvasEnabled"), 0.f);
			OrbFX->SetForceSolo(true);
			OrbFX->SetTickGroup(TG_PostUpdateWork);
			CanvasBinding->AddTickPrerequisiteActor(this);
		}
		if (OrbMaterialInstance)
		{
			// The system reads its sprite material from User.OrbMaterial, so the tint applied above
			// reaches both layers without duplicating the colour inside the effect.
			OrbFX->SetVariableMaterial(TEXT("OrbMaterial"), OrbMaterialInstance);
		}
		if (OrbMesh)
		{
			// Hide the sphere's mesh, not the component: the effect is attached to it, and hiding a
			// component hides its whole subtree, which silently kills the particles with it.
			OrbMesh->SetHiddenInGame(true);
		}
		if (bUsesNinjaCanvas) UpdateNinjaCanvas();
		else OrbFX->Activate(true);
	}
	else if (OrbFX)
	{
		bUsesNinjaCanvas = false;
		SetActorTickEnabled(false);
		OrbFX->SetAsset(nullptr);
		if (OrbMesh)
		{
			OrbMesh->SetHiddenInGame(false);
		}
	}

	if (Profile && Profile->OrbLifetime > 0.f) { SetLifeSpan(Profile->OrbLifetime); }
	EffectTailSeconds = Profile ? FMath::Max(Profile->AbsorbEffectDuration, 0.05f) : 0.35f;

	// The pickup is invisible in PIE when the effect never becomes visible, and nothing else in the log
	// would say why. One line per orb is affordable (a kill drops one orb). `fx_visible` is the field
	// that catches the case where activating a child component under a hidden parent draws nothing.
	UE_LOG(LogTemp, Display,
		TEXT("[AscendEnergy] orb %s: system=%s material=%s fx_asset=%s active=%d fx_visible=%d mesh_hidden=%d"),
		*GetName(), *GetNameSafe(SystemAsset), *GetNameSafe(OrbMaterialInstance),
		*GetNameSafe(OrbFX ? OrbFX->GetAsset() : nullptr),
		OrbFX && OrbFX->IsActive() ? 1 : 0, OrbFX && OrbFX->IsVisible() ? 1 : 0,
		OrbMesh && OrbMesh->bHiddenInGame ? 1 : 0);
}

void AAscendEnergyOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateNinjaCanvas();
}

void AAscendEnergyOrb::UpdateNinjaCanvas()
{
	if (!OrbFX || !bUsesNinjaCanvas) return;
	CanvasBinding->WritingEnabled = !bConsumed;
	CanvasBinding->BindNiagara(OrbFX, true);
	if (!bConsumed && !OrbFX->IsActive()) OrbFX->Activate(true);
}

float AAscendEnergyOrb::PullToward(const FVector& TargetLocation, float MaxStep)
{
	const FVector Current = GetActorLocation();
	const FVector ToTarget = TargetLocation - Current;
	const float Remaining = ToTarget.Size();
	if (Remaining <= KINDA_SMALL_NUMBER) { return 0.f; }
	const FVector Step = ToTarget / Remaining * FMath::Min(FMath::Max(MaxStep, 0.f), Remaining);
	// Swept movement keeps a pull from dragging the orb through level geometry.
	FHitResult Hit;
	SetActorLocation(Current + Step, true, &Hit);
	return FVector::Dist(GetActorLocation(), TargetLocation);
}

void AAscendEnergyOrb::FinishAbsorb()
{
	if (bConsumed) { return; }
	bConsumed = true;
	if (bUsesNinjaCanvas)
	{
		CanvasBinding->WritingEnabled = false;
		CanvasBinding->RefreshBindings();
		// The shared simulation supplies the dissipating flame; stop feeding density immediately.
		OrbFX->SetVariableFloat(TEXT("User.NinjaCanvasEnabled"), 0.f);
		OrbFX->DeactivateImmediate();
		SetActorTickEnabled(false);
		SetLifeSpan(FMath::Max(EffectTailSeconds, 0.05f));
		return;
	}
	// The particles belong to the component, not to the actor: stop emitting and let the tail play
	// while the sphere is hidden, then tear the actor down.
	if (OrbMesh) { OrbMesh->SetHiddenInGame(true); }
	if (OrbFX && OrbFX->GetAsset())
	{
		OrbFX->Deactivate();
		SetLifeSpan(FMath::Max(EffectTailSeconds, 0.05f));
		return;
	}
	Destroy();
}
