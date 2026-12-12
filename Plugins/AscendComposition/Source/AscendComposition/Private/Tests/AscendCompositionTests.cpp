#if WITH_DEV_AUTOMATION_TESTS
#include "AscendCompositionGenerator.h"

#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"

namespace CompositionTests
{
    UAscendCompositionProp* Prop(FVector Half, FVector Center = FVector::ZeroVector)
    {
        UStaticMesh* Mesh = NewObject<UStaticMesh>();
        Mesh->SetExtendedBounds(FBoxSphereBounds(FBox(Center - Half, Center + Half)));
        UAscendCompositionProp* Asset = NewObject<UAscendCompositionProp>();
        Asset->Mesh = Mesh;
        return Asset;
    }

    FAscendCompositionItem Box(FVector Half, FVector Position = FVector::ZeroVector, float Yaw = 0, float Scale = 1)
    {
        FAscendCompositionItem Item;
        Item.Id = FGuid::NewGuid();
        Item.HalfExtent = Half;
        Item.Transform = FTransform(FRotator(0, Yaw, 0), Position, FVector(Scale));
        Item.SupportCenter = FVector(0, 0, Half.Z * 2);
        Item.SupportHalfSize = FVector2D(Half.X, Half.Y);
        Item.bAllowSupport = true;
        return Item;
    }

    FAscendCompositionEntry Rule(UAscendCompositionProp* Asset, int32 Count, EAscendCompositionPlace Place)
    {
        FAscendCompositionEntry Entry;
        Entry.Prop = Asset;
        Entry.Count = Count;
        Entry.Place = Place;
        return Entry;
    }

    FAscendCompositionContext Flat()
    {
        FAscendCompositionContext Context;
        Context.LocalBounds = FBox(FVector(-300, -300, 0), FVector(300, 300, 400));
        Context.GroundHeight = [](const FVector2D&, float& Height) { Height = 0; return true; };
        return Context;
    }

    int32 IssueCount(const FAscendCompositionRecord& Record)
    {
        int32 Count = 0;
        for (const auto& Issue : Record.Issues) { Count += Issue.Count; }
        return Count;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCompositionGeometryTest, "Ascend.Composition.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCompositionGeometryTest::RunTest(const FString&)
{
    using namespace CompositionTests;
    using Generator = FAscendCompositionGenerator;
    auto A = Box(FVector(100, 10, 10), FVector::ZeroVector, 45);
    auto B = Box(FVector(100, 10, 10), FVector(-21.213203, 21.213203, 0), 45);
    TestTrue(TEXT("The broad-phase AABBs overlap"), Generator::ItemBounds(A).Intersect(Generator::ItemBounds(B)));
    TestFalse(TEXT("Separated parallel rotated boxes survive SAT"), Generator::Overlap(A, B));
    B.Transform.SetLocation(FVector(-7.071068, 7.071068, 0));
    TestTrue(TEXT("Actual rotated footprint overlap is rejected"), Generator::Overlap(A, B));
    B.Transform.SetLocation(FVector(0, 0, 20));
    TestFalse(TEXT("Top-bottom contact is valid support contact"), Generator::Overlap(A, B, 5));
    B.Transform.SetLocation(FVector(0, 0, 19));
    TestTrue(TEXT("Vertical penetration is rejected"), Generator::Overlap(A, B));
    auto Outside = Box(FVector(70, 70, 10), FVector(50, 0, 0), 45);
    const FBox Range(FVector(-100, -100, 0), FVector(100, 100, 100));
    TestFalse(TEXT("Entire rotated footprint must fit, not only its origin"), Generator::InsideRange(Outside, Range));
    Outside.Transform.SetLocation(FVector(0, 0, 90));
    TestFalse(TEXT("Range also bounds the complete height"), Generator::InsideRange(Outside, Range));

    auto Parent = Box(FVector(60, 30, 20), FVector::ZeroVector, 30, 2);
    auto Child = Box(FVector(20, 20, 5), Parent.Transform.TransformPosition(FVector(40, 0, 40)), 30);
    Child.Level = 2;
    Child.ParentId = Parent.Id;
    TestTrue(TEXT("Parent-local support respects parent rotation and scale"), Generator::SupportedBy(Child, Parent));
    Child.Transform.SetLocation(Parent.Transform.TransformPosition(FVector(55, 0, 40)));
    TestFalse(TEXT("Overhanging footprint is rejected"), Generator::SupportedBy(Child, Parent));
    Child.Transform.SetLocation(Parent.Transform.TransformPosition(FVector(0, 0, 39)));
    TestFalse(TEXT("Support requires contact at its authored height"), Generator::SupportedBy(Child, Parent));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCompositionPivotTest, "Ascend.Composition.PropNormalization",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCompositionPivotTest::RunTest(const FString&)
{
    using namespace CompositionTests;
    auto* Asset = Prop(FVector(60, 20, 15), FVector(120, -40, 75));
    Asset->MeshRotation = FRotator(0, 30, 90);
    Asset->MeshScale = 2;
    FAscendCompositionItem Item;
    FString Error;
    TestTrue(TEXT("Off-center, rotated mesh resolves"), FAscendCompositionGenerator::ResolveProp(*Asset, Item, Error));
    const FBox Normalized = Asset->Mesh.Get()->GetBounds().GetBox().TransformBy(Item.MeshLocalTransform);
    TestTrue(TEXT("Canonical bounds center is XY zero"), FVector2D(Normalized.GetCenter().X, Normalized.GetCenter().Y).IsNearlyZero(.001));
    TestTrue(TEXT("Canonical lowest point is Z zero"), FMath::IsNearlyZero(Normalized.Min.Z, .001));
    TestTrue(TEXT("Resolved footprint matches transformed source bounds"), Normalized.GetExtent().Equals(Item.HalfExtent, .001));
    TestTrue(TEXT("Default support is the canonical top"), FMath::IsNearlyEqual(Item.SupportCenter.Z, Normalized.Max.Z, .001));
    Asset->bCustomSupport = true;
    Asset->SupportCenter = FVector(0, 0, Normalized.Max.Z);
    Asset->SupportHalfSize = FVector2D(Item.HalfExtent.X * .5, Item.HalfExtent.Y * .5);
    TestTrue(TEXT("Inset authored support resolves"), FAscendCompositionGenerator::ResolveProp(*Asset, Item, Error));
    Asset->SupportHalfSize.X = Item.HalfExtent.X + 1;
    TestFalse(TEXT("Support cannot claim space beyond the prop"), FAscendCompositionGenerator::ResolveProp(*Asset, Item, Error));
    Asset->bCustomSupport = false;
    Asset->MeshScale = -1;
    TestFalse(TEXT("Negative source scale rejected"), FAscendCompositionGenerator::ResolveProp(*Asset, Item, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCompositionDeterminismTest, "Ascend.Composition.Generation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCompositionDeterminismTest::RunTest(const FString&)
{
    using namespace CompositionTests;
    using Generator = FAscendCompositionGenerator;
    auto* Asset = Prop(FVector(25, 20, 15), FVector(80, 50, -25));
    auto* Preset = NewObject<UAscendCompositionPreset>();
    auto Entry = Rule(Asset, 7, EAscendCompositionPlace::Floor);
    Entry.bAllowSupport = false;
    Preset->Entries.Add(Entry);
    Preset->Settings.CandidatesPerItem = 96;
    const auto Context = Flat();
    const auto A = Generator::Generate(*Preset, 99871, .85f, true, Context);
    const auto B = Generator::Generate(*Preset, 99871, .85f, true, Context);
    TestEqual(TEXT("All requested floor props fit"), A.Items.Num(), 7);
    TestEqual(TEXT("Same seed gives same count"), A.Items.Num(), B.Items.Num());
    TestEqual(TEXT("Fixed candidate budget is deterministic"), A.CandidatesTested, B.CandidatesTested);
    for (int32 I = 0; I < A.Items.Num(); ++I)
    {
        if (B.Items.IsValidIndex(I))
        {
            TestTrue(TEXT("Same seed gives same transform"), A.Items[I].Transform.Equals(B.Items[I].Transform, 1.e-6));
            TestEqual(TEXT("Generated instance IDs are repeatable"), A.Items[I].Id, B.Items[I].Id);
        }
        TestTrue(TEXT("Generated complete object fits range"), Generator::InsideRange(A.Items[I], Context.LocalBounds));
        TestEqual(TEXT("Floor props stay on ground layer"), A.Items[I].Level, 1);
        for (int32 J = I + 1; J < A.Items.Num(); ++J)
        { TestFalse(TEXT("Generated pairs respect minimum lateral separation"), Generator::Overlap(A.Items[I], A.Items[J], Preset->Settings.Gap)); }
    }
    auto Rotated = A;
    Generator::Randomize(Rotated, 12, Context);
    for (int32 I = 0; I < Rotated.Items.Num(); ++I)
    {
        TestTrue(TEXT("Randomize preserves position"), Rotated.Items[I].Transform.GetLocation().Equals(A.Items[I].Transform.GetLocation()));
        TestTrue(TEXT("Randomize retains range constraint"), Generator::InsideRange(Rotated.Items[I], Context.LocalBounds));
        for (int32 J = I + 1; J < Rotated.Items.Num(); ++J)
        { TestFalse(TEXT("Randomize retains separation"), Generator::Overlap(Rotated.Items[I], Rotated.Items[J], Preset->Settings.Gap)); }
    }
    Preset->Settings.CandidateBudget = 13;
    const auto Exhausted = Generator::Generate(*Preset, 99871, .85f, true, Context);
    TestEqual(TEXT("Search never overshoots global budget"), Exhausted.CandidatesTested, 13);
    TestTrue(TEXT("Exhaustion prevents untested placements"), Exhausted.Items.Num() <= 1);
    TestEqual(TEXT("Every omitted requested instance has a reason"), IssueCount(Exhausted) + Exhausted.Items.Num(), Exhausted.Requested);
    Preset->Entries[0].Place = EAscendCompositionPlace::Surface;
    const auto Unsupported = Generator::Generate(*Preset, 22, .85f, true, Context);
    TestEqual(TEXT("Surface-only objects do not fall back to floor"), Unsupported.Items.Num(), 0);
    TestEqual(TEXT("No support reports all requested objects"), IssueCount(Unsupported), 7);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCompositionSupportTest, "Ascend.Composition.SupportAndGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCompositionSupportTest::RunTest(const FString&)
{
    using namespace CompositionTests;
    using Generator = FAscendCompositionGenerator;
    auto* Base = Prop(FVector(70, 70, 20));
    auto* Small = Prop(FVector(25, 25, 10));
    auto* Preset = NewObject<UAscendCompositionPreset>();
    auto BaseRule = Rule(Base, 1, EAscendCompositionPlace::Floor);
    BaseRule.MaxLayer = 1;
    auto TopRule = Rule(Small, 9, EAscendCompositionPlace::Surface);
    TopRule.MaxLayer = 3;
    TopRule.bFillSurface = true;
    TopRule.bDenseStack = true;
    Preset->Entries = { BaseRule, TopRule };
    Preset->Settings.MaxLayers = 2;
    Preset->Settings.CandidatesPerItem = 128;
    const auto Context = Flat();
    auto Record = Generator::Generate(*Preset, 41, 0.f, true, Context);
    TestTrue(TEXT("Surface props are placed on the supplied base"), Record.Items.Num() > 1);
    for (const auto& Item : Record.Items)
    {
        TestTrue(TEXT("Global layer cap is measured from ground"), Item.Level <= 2);
        TestTrue(TEXT("Each entry layer cap is also hard"), Item.Level <= Preset->Entries[Item.EntryIndex].MaxLayer);
        if (Item.ParentId.IsValid())
        {
            const auto* Parent = Record.Items.FindByPredicate([&](const FAscendCompositionItem& P) { return P.Id == Item.ParentId; });
            TestNotNull(TEXT("Every stacked object has a support"), Parent);
            if (Parent) { TestTrue(TEXT("Entire child is contained by support"), Generator::SupportedBy(Item, *Parent)); }
        }
    }
    TMap<FGuid, FTransform> SupportingTransforms;
    for (const auto& Item : Record.Items)
    {
        if (Record.Items.ContainsByPredicate([&](const auto& Child) { return Child.ParentId == Item.Id; }))
        { SupportingTransforms.Add(Item.Id, Item.Transform); }
    }
    Generator::Randomize(Record, 542, Context);
    for (const auto& Item : Record.Items)
    {
        if (const auto* Previous = SupportingTransforms.Find(Item.Id))
        { TestTrue(TEXT("Randomize never rotates an occupied support"), Item.Transform.Equals(*Previous)); }
    }

    Preset->Entries = { Rule(Small, 1, EAscendCompositionPlace::Floor) };
    Preset->Settings.CandidatesPerItem = 16;
    auto Uneven = Flat();
    Uneven.LocalBounds = FBox(FVector(-25, -25, 0), FVector(25, 25, 100));
    int32 Samples = 0;
    Uneven.GroundHeight = [&Samples](const FVector2D& P, float& Height) { ++Samples; Height = P.X > 0 ? 3.f : 0.f; return true; };
    const auto Rejected = Generator::Generate(*Preset, 1, 0.f, true, Uneven);
    TestEqual(TEXT("Center height alone cannot approve uneven ground"), Rejected.Items.Num(), 0);
    TestEqual(TEXT("All four corners and center are sampled for each candidate"), Samples, 16 * 5);
    auto Obstructed = Flat();
    Obstructed.IsBlocked = [](const FAscendCompositionItem&) { return true; };
    const auto Blocked = Generator::Generate(*Preset, 1, 0.f, true, Obstructed);
    TestEqual(TEXT("Scene blocker callback is respected"), Blocked.Items.Num(), 0);
    TestEqual(TEXT("Blocked instance is reported"), IssueCount(Blocked), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCompositionCapacityTest, "Ascend.Composition.HardLimits",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendCompositionCapacityTest::RunTest(const FString&)
{
    using namespace CompositionTests;
    auto* Asset = Prop(FVector(5, 5, 5));
    auto* Preset = NewObject<UAscendCompositionPreset>();
    auto First = Rule(Asset, 120, EAscendCompositionPlace::Floor);
    auto Second = Rule(Asset, 400, EAscendCompositionPlace::Floor);
    Second.bDenseStack = true;
    First.bAllowSupport = Second.bAllowSupport = false;
    Preset->Entries = { First, Second };
    Preset->Settings.CandidatesPerItem = 16;
    auto Context = Flat();
    Context.LocalBounds = FBox(FVector(-100000, -100000, 0), FVector(100000, 100000, 100));
    const auto Record = FAscendCompositionGenerator::Generate(*Preset, 123, .85f, true, Context);
    TestEqual(TEXT("Full combination has a 350 instance hard limit"), Record.Items.Num(), 350);
    int32 FirstCount = 0;
    for (const auto& Item : Record.Items) { if (Item.EntryIndex == 0) { ++FirstCount; } }
    TestEqual(TEXT("Non-dense entry has 100 instance limit"), FirstCount, 100);
    TestEqual(TEXT("Clamped and capacity omissions remain explicitly accounted for"), IssueCount(Record) + Record.Items.Num(), Record.Requested);
    return true;
}
#endif
