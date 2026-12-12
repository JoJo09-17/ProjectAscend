#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSlimeFluidProfileTest,
	"Ascend.Combat.Slime.FluidProfileAndParticleBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSlimeFluidProfileTest::RunTest(const FString&)
{
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SlimeFluidProfileWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
	const auto Spawn = [World](int32 Count, float X)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Slime = World->SpawnActor<AAscendSlimeCharacter>(FVector(X, 0, 500), FRotator::ZeroRotator, Params);
		auto* Profile = NewObject<UAscendSlimeProfile>(Slime);
		Profile->bUseGPU = false; Profile->ParticleCount = Count;
		Profile->ViscosityStrength = 23.f; Profile->Concentration = 46.f;
		Profile->Gravity = -7.f; Profile->UpwardRestore = 17.f;
		Profile->ColliderFriction = .45f; Profile->Threshold = .8f;
		Slime->CharacterProfile = Profile;
		Slime->DispatchBeginPlay();
		return Slime;
	};
	for (int32 Count : {256, 512, 1024, 2048})
	{
		auto* Slime = Spawn(Count, float(Count) * 10.f);
		auto* Body = Slime->SlimeSimulation.Get();
		TestEqual(TEXT("DA count reaches actual initialized particles"), Body->GetSimulationParticleCount(), Count);
		TestEqual(TEXT("DA viscosity"), Body->ViscosityStrength, 23.f);
		TestEqual(TEXT("DA cohesion"), Body->Concentration, 46.f);
		TestEqual(TEXT("DA gravity"), Body->Gravity, -7.f);
		TestEqual(TEXT("DA restore force"), Body->UpwardRestore, 17.f);
		TestEqual(TEXT("DA collider friction"), Body->ColliderFriction, .45f);
		TestEqual(TEXT("DA surface threshold"), Body->Threshold, .8f);
		TestTrue(TEXT("Every initial particle budget starts at relative fusion scale one"), FMath::IsNearlyEqual(Body->GetSimulationVolumeScale(), 1.f));
		Body->ResetSimulationToInitial();
		TestEqual(TEXT("Reset preserves configured count"), Body->GetSimulationParticleCount(), Count);
		Slime->Destroy();
	}
	auto* Receiver = Spawn(512, 0);
	auto* Donor = Spawn(512, 50);
	TestTrue(TEXT("Low-budget bodies can fuse"), Receiver->SlimeSimulation->AbsorbSimulation(Donor->SlimeSimulation));
	TestEqual(TEXT("Fusion retains both particle budgets"), Receiver->SlimeSimulation->GetSimulationParticleCount(), 1024);
	TestTrue(TEXT("Fusion grows relative to the chosen budget"), FMath::IsNearlyEqual(Receiver->SlimeSimulation->GetSimulationVolumeScale(), FMath::Pow(2.f, 1.f / 3.f), .001f));
	Receiver->SlimeSimulation->ResetSimulationToInitial();
	TestEqual(TEXT("Reset never discards fused particles"), Receiver->SlimeSimulation->GetSimulationParticleCount(), 1024);
	Receiver->ApplyCharacterProfile();
	TestEqual(TEXT("Reapplying the profile cannot discard fused particles"), Receiver->SlimeSimulation->GetSimulationParticleCount(), 1024);
	return true;
}
#endif
