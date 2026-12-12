#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendHitMaterialPerDamageTest,"Ascend.Combat.Enemy.HitMaterialPerDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendHitMaterialPerDamageTest::RunTest(const FString&)
{
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("PerDamageMaterialWorld")),GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	for (const TCHAR* Name : {TEXT("ElementalDragon"),TEXT("Saber")})
	{
		const FString Path=FString::Printf(TEXT("/Game/Blueprints/AI/BP_%s.BP_%s_C"),Name,Name);
		UClass* Class=LoadClass<AAscendEnemyCharacter>(nullptr,*Path);
		if (!TestNotNull(TEXT("Configured enemy exists"),Class)) { continue; }
		auto* Enemy=World->SpawnActor<AAscendEnemyCharacter>(Class);
		Enemy->DispatchBeginPlay();
		auto* Profile=DuplicateObject<UAscendMeleeProfile>(Enemy->MeleeCombat->Profile,Enemy);
		Enemy->MeleeCombat->Profile=Profile;
		Profile->HitReactionMinInterval=10.f;
		auto* Material=DuplicateObject<UAscendMaterialController>(Profile->HitReactionMaterial,Profile);
		Profile->HitReactionMaterial=Material;
		Material->Duration=.3f;
		Material->Rim.RimIntensity.bUseCurve=true;
		Material->Rim.RimIntensity.LifeCurve.ExternalCurve=nullptr;
		auto* Curve=Material->Rim.RimIntensity.LifeCurve.GetRichCurve();
		Curve->Reset(); Curve->AddKey(0.f,6.f); Curve->AddKey(.3f,0.f);
		auto* ASC=Enemy->GetAbilitySystemComponent();
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000.f);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000.f);
		auto Damage=[&](UClass* Effect,float Amount)
		{
			auto Spec=ASC->MakeOutgoingSpec(Effect,1.f,ASC->MakeEffectContext());
			Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Amount);
			Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier,0.f);
			ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		};
		auto* Controller=Enemy->MaterialController.Get();
		Damage(UAscendMeleeDamageEffect::StaticClass(),10.f);
		TestEqual(TEXT("One damaging hit starts one layer"),Controller->GetActiveControllerCount(),1);
		auto* MID=Controller->GetDynamicMaterial(0);
		if (!TestNotNull(TEXT("Damage initializes material"),MID)) { continue; }
		auto* Anim=Enemy->GetMesh()->GetAnimInstance();
		auto* Hit=Enemy->GetActiveHitMontage();
		auto* Instance=Anim->GetActiveInstanceForMontage(Hit);
		const int32 FirstID=Instance ? Instance->GetInstanceID() : INDEX_NONE;
		TestTrue(TEXT("First damage starts a reaction montage"),FirstID!=INDEX_NONE);
		for (int32 I=0;I<3;++I)
		{
			Controller->TickComponent(.1f,LEVELTICK_All,nullptr);
			TestTrue(TEXT("Single playback progresses through its curve"),MID->K2_GetScalarParameterValue(TEXT("RimIntensity"))<5.f);
			Damage(I%2 ? UAscendMeleeDamageEffect::StaticClass() : UAscendRangedDamageEffect::StaticClass(),10.f);
			TestEqual(TEXT("Each hit during stagger cooldown restarts the material"),MID->K2_GetScalarParameterValue(TEXT("RimIntensity")),6.f);
			TestEqual(TEXT("Rapid hits never stack flash layers"),Controller->GetActiveControllerCount(),1);
			Instance=Anim->GetActiveInstanceForMontage(Hit);
			TestEqual(TEXT("Material restart does not restart the stagger montage"),Instance ? Instance->GetInstanceID() : INDEX_NONE,FirstID);
			TestTrue(TEXT("Material restart preserves the reaction movement lock"),Enemy->MeleeCombat->IsAttackMovementLocked());
		}
		Controller->TickComponent(.1f,LEVELTICK_All,nullptr);
		const float Before=MID->K2_GetScalarParameterValue(TEXT("RimIntensity"));
		Damage(UAscendMeleeDamageEffect::StaticClass(),0.f);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),990.f);
		TestEqual(TEXT("Zero damage and healing do not replay the flash"),MID->K2_GetScalarParameterValue(TEXT("RimIntensity")),Before);
		Controller->TickComponent(.25f,LEVELTICK_All,nullptr);
		TestEqual(TEXT("The flash finishes once instead of looping"),Controller->GetActiveControllerCount(),0);
		Anim->Montage_Stop(0.f,Hit); Enemy->GetMesh()->TickAnimation(.01f,false); Enemy->GetMesh()->RefreshBoneTransforms();
		Profile->HitFrontMontage=nullptr; Profile->HitBackMontage=nullptr; Profile->HitLeftMontage=nullptr; Profile->HitRightMontage=nullptr;
		World->Tick(LEVELTICK_TimeOnly,11.f);
		Damage(UAscendRangedDamageEffect::StaticClass(),10.f);
		TestEqual(TEXT("Damage still flashes without any reaction animation"),Controller->GetActiveControllerCount(),1);
		TestFalse(TEXT("Material-only damage does not lock movement"),Enemy->MeleeCombat->IsAttackMovementLocked());
		Damage(UAscendMeleeDamageEffect::StaticClass(),10000.f);
		TestTrue(TEXT("Death still follows the standard pipeline"),Enemy->IsDead());
		TestEqual(TEXT("Death clears the damage material"),Controller->GetActiveControllerCount(),0);
		Damage(UAscendMeleeDamageEffect::StaticClass(),10.f);
		TestEqual(TEXT("A corpse cannot restart a damage flash"),Controller->GetActiveControllerCount(),0);
		Enemy->Destroy();
	}
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
