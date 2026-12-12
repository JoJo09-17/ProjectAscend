#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/MeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeImpactFeedbackTest,
	"Ascend.Combat.Enemy.Slime.ImpactMaterialLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeImpactFeedbackTest::RunTest(const FString&)
{
	auto* Authored = LoadObject<UAscendSlimeProfile>(nullptr, TEXT("/Game/Characters/Enemies/Configuration/DA_Slime.DA_Slime"));
	if (!TestNotNull(TEXT("Authored Slime profile"), Authored)
		|| !TestNotNull(TEXT("Profile supplies the shared enemy hit layer"), Authored->HitReactionMaterial.Get())) { return false; }
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeImpactWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
	const auto Spawn = [World, Authored](float X)
	{
		FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Slime = World->SpawnActor<AAscendSlimeCharacter>(FVector(X, 0, 500), FRotator::ZeroRotator, Params);
		auto* Profile = DuplicateObject<UAscendSlimeProfile>(Authored, Slime);
		Profile->bUseGPU = false; Profile->bEnableFusion = false;
		Slime->EnemyProfile = Profile; Slime->DispatchBeginPlay();
		return Slime;
	};
	auto* Victim = Spawn(0);
	auto* Other = Spawn(500);
	TestNull(TEXT("Procedural hit feedback needs no melee animation profile"), Victim->MeleeCombat->Profile.Get());
	UMeshComponent* Surface = Victim->SlimeSimulation->GetRenderedSurface();
	auto* MID = Victim->MaterialController->GetDynamicMaterial(0);
	if (!TestNotNull(TEXT("Actual visible surface has a private MID"), MID)) { return false; }
	TestTrue(TEXT("Controller targets the actual reconstructed body"), Surface->GetMaterial(0) == MID);
	TestTrue(TEXT("Separate slimes never share runtime material state"), MID != Other->MaterialController->GetDynamicMaterial(0));
	const float Baseline = MID->K2_GetScalarParameterValue(TEXT("RimIntensity"));
	TestEqual(TEXT("Idle body has no hit emission"), Baseline, 0.f);
	const auto Damage = [Victim, Other](float Amount)
	{
		auto* Source = Other->GetAbilitySystemComponent();
		FGameplayEffectContextHandle Context = Source->MakeEffectContext(); Context.AddInstigator(Other, Other);
		FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, Context);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Amount);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data, Victim->GetAbilitySystemComponent());
	};
	Damage(1.f);
	const float Peak = Authored->HitReactionMaterial->EvaluateScalarParameter(TEXT("RimIntensity"), 0.f);
	TestTrue(TEXT("Committed damage starts the Slime's hit layer"), Victim->IsHitReactionMaterialPlaying());
	TestEqual(TEXT("Hit reaches the visible body's material"), MID->K2_GetScalarParameterValue(TEXT("RimIntensity")), Peak);
	TestEqual(TEXT("One hit creates one material layer"), Victim->MaterialController->GetActiveControllerCount(), 1);
	TestEqual(TEXT("Another Slime stays at baseline"), Other->MaterialController->GetDynamicMaterial(0)->K2_GetScalarParameterValue(TEXT("RimIntensity")), Baseline);
	Victim->MaterialController->TickComponent(.1f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Emission follows the authored curve"), MID->K2_GetScalarParameterValue(TEXT("RimIntensity")), Authored->HitReactionMaterial->EvaluateScalarParameter(TEXT("RimIntensity"), .1f));
	Damage(1.f);
	TestEqual(TEXT("Rapid hits refresh one layer"), Victim->MaterialController->GetActiveControllerCount(), 1);
	TestEqual(TEXT("Rapid hit restarts the emission curve"), MID->K2_GetScalarParameterValue(TEXT("RimIntensity")), Peak);
	Victim->SlimeSimulation->ApplyRenderMaterials();
	Victim->SlimeSimulation->ResetSimulationToInitial();
	TestTrue(TEXT("Reconstruction/reset cannot overwrite the runtime MID"), Surface->GetMaterial(0) == Victim->MaterialController->GetDynamicMaterial(0));
	Victim->MaterialController->TickComponent(Authored->HitReactionMaterial->Duration + .01f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Expired flash returns to idle emission"), MID->K2_GetScalarParameterValue(TEXT("RimIntensity")), Baseline);
	TestEqual(TEXT("Expired effect releases its layer"), Victim->MaterialController->GetActiveControllerCount(), 0);
	Damage(1.f);
	Damage(10000.f);
	TestTrue(TEXT("Fatal damage enters the normal death lifecycle"), Victim->IsDead());
	TestEqual(TEXT("Death clears hit material layers"), Victim->MaterialController->GetActiveControllerCount(), 0);
	TestFalse(TEXT("Dead Slime keeps no active flash"), Victim->IsHitReactionMaterialPlaying());
	TestEqual(TEXT("Death restores idle emission"), MID->K2_GetScalarParameterValue(TEXT("RimIntensity")), Baseline);
	Victim->HandleDamageReaction(Other);
	TestEqual(TEXT("Late hits cannot relight a corpse"), Victim->MaterialController->GetActiveControllerCount(), 0);
	return true;
}
#endif
