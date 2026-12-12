#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Energy/AscendEnergyOrb.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "AscendWindActors.h"
#include "AscendWindMotorComponent.h"

namespace AscendResourceTests
{
struct FScope
{
    UWorld* World;
    AAscendPlayerCharacter* Hero;
    UAscendElementResourceComponent* Resources;
    UAscendElementResourceProfile* Profile;
    UAscendSceneElementSubsystem* Scene;
    UAbilitySystemComponent* ASC;
    FScope()
    {
        FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
        World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("ElementResources")),GetTransientPackage());
        Context.SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Hero=World->SpawnActor<AAscendPlayerCharacter>(FVector(0,0,300),FRotator::ZeroRotator,Params);
        Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
        ASC=Hero->GetAbilitySystemComponent();
        ASC->InitAbilityActorInfo(Hero,Hero);
        if(!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero));
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),0.f);
        Resources=Hero->FindComponentByClass<UAscendElementResourceComponent>();
        if(!Resources)
        {
            Resources=NewObject<UAscendElementResourceComponent>(Hero);
            Hero->AddInstanceComponent(Resources); Resources->RegisterComponent();
        }
        Profile=NewObject<UAscendElementResourceProfile>(Hero);
        Scene=World->GetSubsystem<UAscendSceneElementSubsystem>();
    }
    ~FScope() { World->DestroyWorld(false);GEngine->DestroyWorldContext(World); }
    void Recipe(EAscendElement Element=EAscendElement::Wind)
    {
        FAscendElementManufactureRecipe Recipe;
        Recipe.Element=Element; Recipe.SkillSlot=1; Recipe.ManaCost=10; Recipe.Units=3; Recipe.ForwardDistance=150; Recipe.Radius=80; Recipe.Lifetime=2;
        Profile->Recipes.Add(Recipe);
        Resources->Configure(Profile,Element);
    }
    UBoxComponent* Wall(FVector Position)
    {
        auto* Actor=World->SpawnActor<AActor>();
        auto* Box=NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);Actor->AddInstanceComponent(Box);
        Box->SetBoxExtent(FVector(10,150,150));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Box->RegisterComponent();Box->SetWorldLocation(Position);
        return Box;
    }
    float Mana() const { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); }
    void Gather() {Resources->SetGathering(true);Resources->TickComponent(.2f,LEVELTICK_All,nullptr);Resources->SetGathering(false);}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendResourceManufactureTest,"Ascend.Roguelike.SceneElements.ManufacturePaysManaAndHonorsBudgets",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendResourceManufactureTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    TestFalse(TEXT("New player resource layer is opt-in"),S.Resources->IsEnabled());
    S.Recipe();
    TestTrue(TEXT("A configured recipe exists even at zero Mana"),S.Resources->HasManufactureRecipe(1));
    TestFalse(TEXT("Zero Mana cannot manufacture"),S.Resources->TryManufactureForSkill(1));
    TestEqual(TEXT("Failure creates no source"),S.Scene->GetSourceCount(),0);
    S.ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),10);
    TestFalse(TEXT("An unconfigured skill does not charge Mana"),S.Resources->TryManufactureForSkill(2));
    TestEqual(TEXT("Unconfigured slot preserves 10 Mana"),S.Mana(),10.f);
    TestTrue(TEXT("Exactly ten Mana manufactures"),S.Resources->TryManufactureForSkill(1));
    TestEqual(TEXT("Recipe is charged once and exactly"),S.Mana(),0.f);
    TestEqual(TEXT("Manufacture creates a real world source"),S.Scene->GetOwnedSourceCount(S.Hero),1);
    TestEqual(TEXT("Manufacture does not bypass gathering"),S.Resources->GetStock(),0.f);
    auto Sources=S.Scene->QuerySources(EAscendElement::Wind,S.Hero->GetActorLocation(),700,S.Hero,false);
    if(TestEqual(TEXT("Three finite wind units are available"),Sources.Num(),1)) TestEqual(TEXT("Recipe quantity is preserved"),Sources[0]->GetQuantity(),3.f);
    S.Profile->MaxOwnedSources=1;
    S.ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),20);
    TestFalse(TEXT("Owned source budget rejects another manufacture"),S.Resources->TryManufactureForSkill(1));
    TestEqual(TEXT("Budget rejection does not charge Mana"),S.Mana(),20.f);
    S.Profile->MaxOwnedSources=8;S.Profile->MaxSceneSources=1;
    TestFalse(TEXT("Shared source budget rejects another manufacture"),S.Resources->TryManufactureForSkill(1));
    TestEqual(TEXT("Global budget rejection does not charge Mana"),S.Mana(),20.f);
    S.Scene->MaxSources=1;
    TestNull(TEXT("Subsystem enforces its own source budget for all callers"),S.Scene->SpawnSource(EAscendElement::Water,FVector(400,0,300),3,80,2,nullptr));
    S.Resources->ResetResources();
    TestFalse(TEXT("Reset disables resources"),S.Resources->IsEnabled());
    TestEqual(TEXT("Reset retires owned manufactured sources"),S.Scene->GetOwnedSourceCount(S.Hero),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendResourceGatherTest,"Ascend.Roguelike.SceneElements.GatherRespectsElementRangeCoverAndCapacity",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendResourceGatherTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    S.Profile->GatherRadius=300;S.Profile->GatherUnitsPerSecond=100;
    S.Resources->Configure(S.Profile,EAscendElement::Water);
    auto* Source=S.Scene->SpawnSource(EAscendElement::Water,FVector(220,0,340),20,20,0,nullptr);
    auto* Wrong=S.Scene->SpawnSource(EAscendElement::Fire,FVector(50,0,340),3,20,0,nullptr);
    auto* Far=S.Scene->SpawnSource(EAscendElement::Water,FVector(1200,0,340),3,20,0,nullptr);
    auto* Box=S.Wall(FVector(110,0,340));
    S.Gather();
    TestEqual(TEXT("LT cannot gather through a solid wall"),S.Resources->GetStock(),0.f);
    TestEqual(TEXT("Covered water retains its quantity"),Source->GetQuantity(),20.f);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    S.Gather();
    TestEqual(TEXT("Gather clamps at carrying capacity"),S.Resources->GetStock(),12.f);
    TestEqual(TEXT("Only accepted stock is removed from source"),Source->GetQuantity(),8.f);
    S.Gather();
    TestEqual(TEXT("A full inventory never wastes world matter"),Source->GetQuantity(),8.f);
    TestEqual(TEXT("Other elements are untouched"),Wrong->GetQuantity(),3.f);
    TestEqual(TEXT("Distant source is untouched"),Far->GetQuantity(),3.f);
    TestTrue(TEXT("Spending carried water succeeds"),S.Resources->Consume(5));
    S.Gather();
    TestEqual(TEXT("A later gather restores precisely the deficit"),S.Resources->GetStock(),12.f);
    TestEqual(TEXT("World and inventory conserve finite matter"),Source->GetQuantity(),3.f);
    S.Resources->ResetResources();
    TestEqual(TEXT("Reset clears carried inventory"),S.Resources->GetStock(),0.f);
    TestTrue(TEXT("Reset does not destroy natural scene sources"),IsValid(Source)&&!Source->IsActorBeingDestroyed());
    S.Profile->Capacities.Add(EAscendElement::Earth,100.f);
    S.Resources->Configure(S.Profile,EAscendElement::Earth);
    S.Resources->SetCapacityBonus(100.f);
    TestEqual(TEXT("Earth has a hard six-piece carrying limit even with DA and upgrade overflow"),S.Resources->GetCapacity(),6.f);
    TestEqual(TEXT("Earth cannot hide extra shield ammunition in stock"),S.Resources->Add(100.f),6.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendResourceSphereSightTest,"Ascend.Roguelike.SceneElements.GatherInsideLargeSourceStillRequiresLineOfSight",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendResourceSphereSightTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    S.Profile->GatherRadius=50.f;
    S.Resources->Configure(S.Profile,EAscendElement::Water);
    auto* Source=S.Scene->SpawnSource(EAscendElement::Water,FVector(160,0,340),4.f,250.f,0.f,nullptr);
    auto* Cover=S.Wall(FVector(80,0,340));
    const FVector Anchor=S.Hero->GetActorLocation()+FVector(0,0,40);
    TestTrue(TEXT("This regression places the player inside the large source's influence"),Source->GetClosestPoint(Anchor).Equals(Anchor));
    TestFalse(TEXT("Being inside the radius cannot bypass solid cover to the source"),S.Scene->HasLineOfSight(Anchor,Source,S.Hero));
    S.Gather();
    TestEqual(TEXT("LT cannot gather covered matter while already inside its radius"),S.Resources->GetStock(),0.f);
    TestEqual(TEXT("Covered sphere source preserves all finite matter"),Source->GetQuantity(),4.f);
    Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TestTrue(TEXT("Removing actual cover opens the path to the source center"),S.Scene->HasLineOfSight(Anchor,Source,S.Hero));
    S.Gather();
    TestEqual(TEXT("The same large source is collectable once visible"),S.Resources->GetStock(),3.f);
    TestEqual(TEXT("Only actually gathered units leave the source"),Source->GetQuantity(),1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendResourceSurfaceTest,"Ascend.Roguelike.SceneElements.WaterUsesRealTrianglesAndSourcesExpire",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendResourceSurfaceTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    // Keep this isolated world alive across real automation frames. TimerManager will
    // not advance twice in one GFrameCounter, regardless of how often World::Tick is called.
    auto Scope=MakeShared<FScope>();
    FScope& S=*Scope;
    auto* Water=S.Scene->SpawnSource(EAscendElement::Water,FVector(10000,0,340),60,300,0,nullptr);
    Water->ConfigureSurface({FVector(150,-100,340),FVector(350,-100,340),FVector(150,100,340)},{0,1,2});
    TestTrue(TEXT("Surface configuration accepts actual water triangles"),Water->HasSurface());
    TestTrue(TEXT("A nearby surface is found despite a distant actor origin"),S.Scene->QuerySources(EAscendElement::Water,FVector(0,0,340),160,S.Hero,false).Contains(Water));
    TestFalse(TEXT("A dry point inside the enclosing AABB cannot gather from missing triangles"),S.Scene->QuerySources(EAscendElement::Water,FVector(340,90,340),25,S.Hero,false).Contains(Water));
    auto* InvalidSurface=S.Scene->SpawnSource(EAscendElement::Water,FVector(0,0,340),60,300,0,nullptr);
    InvalidSurface->ConfigureSurface({FVector(0,0,340),FVector(100,0,340),FVector(0,100,340)},{0,1,99});
    TestFalse(TEXT("An invalid water surface fails closed instead of becoming a sphere"),InvalidSurface->IsGatherable());
    TestFalse(TEXT("Invalid water cannot appear in gather or conductor queries"),S.Scene->QuerySources(EAscendElement::Water,FVector(0,0,340),50,S.Hero,false).Contains(InvalidSurface));
    auto* LargeSurface=S.Scene->SpawnSource(EAscendElement::Water,FVector(0,500,340),60,300,0,nullptr);
    TArray<FVector> LargeVertices;
    LargeVertices.Init(FVector(0,500,340),51408);
    LargeVertices[1]=FVector(100,500,340);LargeVertices[2]=FVector(0,600,340);
    LargeSurface->ConfigureSurface(LargeVertices,{0,1,2});
    TestTrue(TEXT("SkyCity-sized water with 51,408 vertices remains a real surface"),LargeSurface->HasSurface()&&LargeSurface->IsGatherable());
    S.World->GetTimerManager().Tick(0.f); // Begin a timer frame before spawning: no Pending first-tick offset.
    auto* Temporary=S.Scene->SpawnSource(EAscendElement::Thunder,FVector(200,200,340),3,40,.1f,S.Hero);
    TestNotNull(TEXT("Temporary finite source spawns"),Temporary);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Scope,
        Temporary=TWeakObjectPtr<AAscendSceneElementSource>(Temporary),Water=TWeakObjectPtr<AAscendSceneElementSource>(Water),
        LastFrame=GFrameCounter,TickCount=0]() mutable
    {
        if(LastFrame==GFrameCounter) return false;
        LastFrame=GFrameCounter;
        Scope->World->Tick(LEVELTICK_All,.04f);
        ++TickCount;
        if(TickCount<3)
        {
            TestTrue(TEXT("A source remains present before its 0.1-second deadline"),Temporary.IsValid()&&!Temporary->IsActorBeingDestroyed());
            return false;
        }
        TestTrue(TEXT("A source expires at its authored lifetime"),!Temporary.IsValid()||Temporary->IsActorBeingDestroyed());
        TestTrue(TEXT("Zero-lifetime natural water persists"),Water.IsValid()&&!Water->IsActorBeingDestroyed());
        return true;
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendResourceBreakTest,"Ascend.Roguelike.SceneElements.RealBladeBreaksRockAndOneShotManaCrystal",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendResourceBreakTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    auto* Rock=S.Scene->SpawnSource(EAscendElement::Earth,FVector(180,0,340),2,30,0,nullptr);
    Rock->Initialize(EAscendElement::Earth,2,30,0,nullptr,true,false,3);
    TestFalse(TEXT("Unbroken rock cannot be gathered"),Rock->IsGatherable());
    S.Scene->ApplyWeaponSweep(S.Hero,FTransform(FVector(0,300,340)),FTransform(FVector(200,300,340)),FVector(10,10,10),20);
    TestFalse(TEXT("A sword miss cannot break rock"),Rock->IsBroken());
    auto* Cover=S.Wall(FVector(80,0,340));
    S.Scene->ApplyWeaponSweep(S.Hero,FTransform(FVector(170,0,340)),FTransform(FVector(220,0,340)),FVector(10,10,10),20);
    TestFalse(TEXT("A blade pose behind cover cannot break a covered rock"),Rock->IsBroken());
    Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    S.Scene->ApplyWeaponSweep(S.Hero,FTransform(FVector(100,0,340)),FTransform(FVector(220,0,340)),FVector(10,10,10),20);
    TestTrue(TEXT("Actual swept blade contact breaks rock"),Rock->IsBroken());
    TestTrue(TEXT("Broken rock becomes finite gatherable earth"),Rock->IsGatherable());
    TestEqual(TEXT("A rock yields its authored shard count"),Rock->TakeQuantity(10),2.f);
    auto* Crystal=S.Scene->SpawnSource(EAscendElement::None,FVector(180,0,340),10,30,0,nullptr);
    TestFalse(TEXT("A crystal is not element stock"),Crystal->IsGatherable());
    TestTrue(TEXT("A physical hit breaks the energy crystal"),Crystal->ApplyWeaponHit(S.Hero,20));
    TestFalse(TEXT("A duplicate hit cannot pay out twice"),Crystal->ApplyWeaponHit(S.Hero,20));
    int32 OrbCount=0;float Energy=0;
    for(TActorIterator<AAscendEnergyOrb> It(S.World);It;++It) {++OrbCount;Energy+=It->GetEnergy();}
    TestEqual(TEXT("Exactly one ordinary energy orb drops"),OrbCount,1);
    TestEqual(TEXT("That orb contains exactly ten Mana"),Energy,10.f);
    TestEqual(TEXT("Breaking alone does not grant Mana"),S.Mana(),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendResourceFuelTest,"Ascend.Roguelike.SceneElements.FireHarvestRequiresRealBurningFiniteFuel",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendResourceFuelTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    auto* Environment=S.World->GetSubsystem<UAscendEnvironmentSubsystem>();
    if(!TestNotNull(TEXT("Environment subsystem is available"),Environment)) return false;
    if(!Environment->Profile) Environment->SetProfile(NewObject<UAscendEnvironmentProfile>(Environment));
    Environment->OnWorldBeginPlay(*S.World);
    const FVector Fuel(160,0,340);
    Environment->RegisterFuelAt(Fuel);
    TestEqual(TEXT("Unlit grass gives no Fire inventory"),Environment->HarvestFire(Fuel,100,10,S.Hero,false),0.f);
    TestEqual(TEXT("Wind does not ignite unlit grass"),Environment->FeedFire(Fuel,100,.35f),0);
    Environment->ApplyElement(Fuel,80,EAscendElement::Fire,.5f);
    Environment->Tick(.1f);
    TestTrue(TEXT("Fire actually ignites registered fuel"),Environment->GetBurnState(Fuel).Burning);
    const FVector Neighbor=Fuel+FVector(100,0,0);
    Environment->RegisterFuelAt(Neighbor);
    TestFalse(TEXT("Neighboring registered grass starts unlit"),Environment->GetBurnState(Neighbor).Burning);
    TestTrue(TEXT("Wind transfers real existing fire into adjacent fuel"),Environment->FeedFire(Fuel,200,.5f)>=2);
    Environment->Tick(.1f);
    TestTrue(TEXT("Wind actually ignites the neighboring patch"),Environment->GetBurnState(Neighbor).Burning);
    // The neighbor is exactly 100 cm away and genuinely burns now. Query one patch,
    // rather than including two cells while asserting the capacity of only one.
    constexpr float HarvestRadius=80.f;
    const float Taken=Environment->HarvestFire(Fuel,HarvestRadius,10,S.Hero,false);
    TestTrue(TEXT("Burning fuel supplies finite stock"),Taken>0.f&&Taken<=3.f);
    TestTrue(TEXT("Harvest consumes actual fuel"),Environment->GetBurnState(Fuel).Fuel<=KINDA_SMALL_NUMBER);
    TestTrue(TEXT("Harvesting one patch preserves the separately burning neighbor"),Environment->GetBurnState(Neighbor).Fuel>0.f);
    TestEqual(TEXT("Consumed fuel cannot be harvested twice"),Environment->HarvestFire(Fuel,HarvestRadius,10,S.Hero,false),0.f);
    Environment->ApplyElement(Fuel,80,EAscendElement::Fire,.5f);Environment->Tick(.1f);
    TestEqual(TEXT("Heating an exhausted patch cannot recreate fuel"),Environment->HarvestFire(Fuel,HarvestRadius,10,S.Hero,false),0.f);
    Environment->UnregisterFuelAt(Fuel);
    Environment->UnregisterFuelAt(Neighbor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendWaterContactReactionTest,"Ascend.Roguelike.SceneElements.WaterContactExtinguishesWithFiniteQuantityAndRealBoundaries",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendWaterContactReactionTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    auto* Environment=S.World->GetSubsystem<UAscendEnvironmentSubsystem>();
    if(!TestNotNull(TEXT("Environment is available for real source reactions"),Environment)) return false;
    Environment->SetProfile(NewObject<UAscendEnvironmentProfile>(Environment));
    Environment->OnWorldBeginPlay(*S.World);
    const auto Ignite=[&](FVector Position)
    {
        Environment->RegisterFuelAt(Position);
        Environment->ApplyElement(Position,10,EAscendElement::Fire,.5f);
    };
    const FVector Contact(160,0,340),Far(600,0,340),Covered(160,700,340);
    Ignite(Contact);Ignite(Far);Ignite(Covered);
    Environment->Tick(.1f);
    auto* Puddle=S.Scene->SpawnSource(EAscendElement::Water,Contact,1.f,30,0,nullptr);
    auto* EmptyLand=S.Scene->SpawnSource(EAscendElement::Water,FVector(10000,10000,340),1.f,30,0,nullptr);
    auto* AcrossWall=S.Scene->SpawnSource(EAscendElement::Water,FVector(0,700,340),1.f,250,0,nullptr);
    auto* Wall=S.Wall(FVector(80,700,340));
    TestTrue(TEXT("Intersecting fuel genuinely burns before water contact"),Environment->GetBurnState(Contact).Burning);
    S.Scene->Tick(.2f);
    TestFalse(TEXT("A persistent world puddle extinguishes intersecting fuel"),Environment->GetBurnState(Contact).Burning);
    TestEqual(TEXT("The successful reaction spends only the required quarter water unit"),Puddle->GetQuantity(),.75f);
    TestTrue(TEXT("Remote fire remains lit"),Environment->GetBurnState(Far).Burning);
    TestEqual(TEXT("Remote fire cannot drain water on empty land"),EmptyLand->GetQuantity(),1.f);
    TestTrue(TEXT("A wall blocks water reaction even inside the source radius"),Environment->GetBurnState(Covered).Burning);
    TestEqual(TEXT("Occluded water is not consumed"),AcrossWall->GetQuantity(),1.f);
    auto* TooSmall=S.Scene->SpawnSource(EAscendElement::Water,Far,.1f,30,0,nullptr);
    S.Scene->Tick(.2f);
    TestEqual(TEXT("An extinguished patch does not repeatedly drain water"),Puddle->GetQuantity(),.75f);
    TestTrue(TEXT("Insufficient water does not falsely claim to extinguish fire"),Environment->GetBurnState(Far).Burning);
    TestEqual(TEXT("An ineffective sub-threshold reaction does not drain its water"),TooSmall->GetQuantity(),.1f);
    Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    S.Scene->Tick(.2f);
    TestFalse(TEXT("Opening the actual water contact extinguishes the fire"),Environment->GetBurnState(Covered).Burning);
    TestEqual(TEXT("The newly successful contact now spends water"),AcrossWall->GetQuantity(),.75f);

    const FVector WetSide(1550,50,340),DrySide(1690,190,340);
    Ignite(WetSide);Ignite(DrySide);Environment->Tick(.1f);
    auto* Lake=S.Scene->SpawnSource(EAscendElement::Water,FVector(1600,100,340),1.f,300,0,nullptr);
    Lake->ConfigureSurface({FVector(1500,0,340),FVector(1700,0,340),FVector(1500,200,340)},{0,1,2});
    S.Scene->Tick(.2f);
    TestFalse(TEXT("A natural water triangle extinguishes its actually intersecting fuel"),Environment->GetBurnState(WetSide).Burning);
    TestTrue(TEXT("Shore inside its AABB but outside real triangles remains burning"),Environment->GetBurnState(DrySide).Burning);
    TestEqual(TEXT("Only the actual triangle contact is billed"),Lake->GetQuantity(),.75f);

    auto* GrassActor=S.World->SpawnActor<AActor>();
    auto* Grass=NewObject<UInstancedStaticMeshComponent>(GrassActor);
    GrassActor->SetRootComponent(Grass);GrassActor->AddInstanceComponent(Grass);
    Grass->ComponentTags.Add(TEXT("AscendCombustible"));
    Grass->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Grass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Grass->RegisterComponent();
    const FVector First(3000,0,340),Second(3000,40,340);
    Grass->AddInstance(FTransform(First),true);Grass->AddInstance(FTransform(Second),true);
    Environment->RefreshFoliage();
    Environment->ApplyElement(First+FVector(0,20,20),50,EAscendElement::Fire,.5f);Environment->Tick(.1f);
    TestTrue(TEXT("Both individual stems truly burn"),Grass->PerInstanceSMCustomData[7]>0.f&&Grass->PerInstanceSMCustomData[15]>0.f);
    auto* StemWater=S.Scene->SpawnSource(EAscendElement::Water,First+FVector(0,0,20),1.f,10,0,nullptr);
    S.Scene->Tick(.2f);
    TestEqual(TEXT("Contacting water extinguishes its individual stem"),Grass->PerInstanceSMCustomData[7],0.f);
    TestTrue(TEXT("A nearby stem in the same cell outside physical water keeps burning"),Grass->PerInstanceSMCustomData[15]>0.f);
    TestEqual(TEXT("Only the single physical stem contact spends finite water"),StemWater->GetQuantity(),.75f);
    for(int32 I=0;I<10;++I) Ignite(FVector(5000+I*100,0,340));
    Environment->Tick(.1f);
    auto* BudgetWater=S.Scene->SpawnSource(EAscendElement::Water,FVector(5450,0,340),10.f,500,0,nullptr);
    TestEqual(TEXT("One source reaction never touches more than eight burning fuel cells"),Environment->ReactWaterSource(BudgetWater,100),8);
    TestEqual(TEXT("The contact cap bills precisely its eight successful reactions"),BudgetWater->GetQuantity(),8.f);
    S.Resources->Configure(S.Profile,EAscendElement::Water);
    S.Hero->SetActorLocation(First+FVector(0,0,20),false,nullptr,ETeleportType::TeleportPhysics);
    const float Available=StemWater->GetQuantity();
    S.Gather();
    TestEqual(TEXT("Collection recovers the actual unspent water after reaction"),S.Resources->GetStock(),Available);
    TestTrue(TEXT("The finite reacted source retires after all remaining water is recovered"),StemWater->IsActorBeingDestroyed());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendNaturalRockBindingTest,"Ascend.Roguelike.SceneElements.NaturalRockBindingHidesOnlyBrokenInstanceAndCollision",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendNaturalRockBindingTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    auto* Owner=S.World->SpawnActor<AActor>();
    auto* Instances=NewObject<UInstancedStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Instances);Owner->AddInstanceComponent(Instances);
    auto* Rock=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/ArtAsset/Scene/SkyIsland/Rock/Boulder/SM_SkyRock_A01_PainterlyRock_A.SM_SkyRock_A01_PainterlyRock_A"));
    if(!TestNotNull(TEXT("An actual SkyCity Boulder asset is available"),Rock)) return false;
    Instances->SetStaticMesh(Rock);Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);Instances->RegisterComponent();
    const int32 First=Instances->AddInstance(FTransform(FVector(160,0,340)),true);
    const int32 Landmark=Instances->AddInstance(FTransform(FVector(600,0,340)),true);
    auto* Collision=NewObject<UBoxComponent>(Owner);Owner->AddInstanceComponent(Collision);
    Collision->SetBoxExtent(FVector(100,70,30));Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Collision->SetCollisionObjectType(ECC_WorldStatic);Collision->SetCollisionResponseToAllChannels(ECR_Block);
    Collision->RegisterComponent();Collision->SetWorldLocation(FVector(160,0,370));
    auto* Source=S.Scene->SpawnSource(EAscendElement::Earth,FVector(160,0,370),2,80,0,Owner);
    Source->Initialize(EAscendElement::Earth,2,80,0,Owner,true,false,1);
    Source->BindRockInstance(Instances,First,Collision);
    TestFalse(TEXT("The intact natural rock is not gatherable"),Source->IsGatherable());
    S.Scene->ApplyWeaponSweep(S.Hero,FTransform(FVector(130,0,370)),FTransform(FVector(180,0,370)),FVector(10,10,10),20);
    TestTrue(TEXT("A real blade sweep breaks the bound natural rock"),Source->IsBroken());
    FTransform Broken,Untouched;Instances->GetInstanceTransform(First,Broken,true);Instances->GetInstanceTransform(Landmark,Untouched,true);
    TestTrue(TEXT("Only the broken HISM instance is hidden"),Broken.GetScale3D().IsNearlyZero());
    TestTrue(TEXT("An unbound landmark remains intact"),Untouched.GetScale3D().Equals(FVector::OneVector));
    TestEqual(TEXT("Stable indices preserve other rock bindings"),Instances->GetInstanceCount(),2);
    TestTrue(TEXT("The broken natural rock no longer leaves an invisible blocker"),Collision->IsBeingDestroyed()||!Collision->IsRegistered());
    TestEqual(TEXT("Breaking yields exactly the finite authored fragments"),Source->GetQuantity(),2.f);
    TestFalse(TEXT("Repeated contact cannot duplicate the natural rock yield"),Source->ApplyWeaponHit(S.Hero,20));
    TestEqual(TEXT("All real fragments are collected exactly once"),Source->TakeQuantity(20),2.f);
    Instances->GetInstanceTransform(First,Broken,true);
    TestTrue(TEXT("Resource depletion never restores the original rock on revisit"),Broken.GetScale3D().IsNearlyZero());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendLocalWindResourceTest,"Ascend.Roguelike.SceneElements.OnlyExplicitFiniteLocalWindIsHarvestable",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendLocalWindResourceTest::RunTest(const FString&)
{
    using namespace AscendResourceTests;
    FScope S;
    auto* Ambient=S.World->SpawnActor<AAscendWindMotorActor>();
    Ambient->Motor->Radius=200000.f;Ambient->Motor->Duration=0.f;
    TestTrue(TEXT("A global background wind motor does not automatically produce resources"),S.Scene->QuerySources(EAscendElement::Wind,FVector(0,0,340),700,S.Hero,false).IsEmpty());
    auto* Local=S.World->SpawnActor<AAscendWindMotorActor>(FVector(160,0,340),FRotator::ZeroRotator);
    Local->Motor->Radius=200.f;
    auto* Source=S.Scene->SpawnSource(EAscendElement::Wind,FVector(160,0,340),3,200,0,S.Hero);
    Source->DispatchBeginPlay(); // This fixture exercises the source's real owned-motor teardown.
    Source->BindWindMotor(Local->Motor,10.f,true);
    TestFalse(TEXT("A local gust has no harvestable stock before activation"),Source->IsGatherable());
    Source->Tick(.2f);
    TestTrue(TEXT("Approaching its local volume activates the finite gust"),Source->IsGatherable());
    TestTrue(TEXT("Activation starts a finite remaining lifetime"),Source->GetLifeSpan()>0.f&&Source->GetLifeSpan()<=10.f);
    TestEqual(TEXT("A local gust yields only its finite quantity"),Source->TakeQuantity(10),3.f);
    TestTrue(TEXT("Depletion retires its source"),Source->IsActorBeingDestroyed());
    TestTrue(TEXT("Depletion also retires the owned local wind motor"),!IsValid(Local)||Local->IsActorBeingDestroyed());
    TestTrue(TEXT("Unrelated ambient wind survives source depletion"),IsValid(Ambient)&&!Ambient->IsActorBeingDestroyed()&&Ambient->Motor->bEnabled);
    return true;
}
#endif
