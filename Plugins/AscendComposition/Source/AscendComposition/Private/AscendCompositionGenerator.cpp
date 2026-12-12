#include "AscendCompositionGenerator.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace AscendComposition
{
    constexpr double Epsilon = .02;
    constexpr int32 MaximumItems = 350;

    struct FFootprint
    {
        FVector2D Center;
        FVector2D X;
        FVector2D Y;
        FVector2D Half;
        double Bottom = 0;
        double Top = 0;
    };

    bool IsFinite(const FVector& V)
    {
        return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y) && FMath::IsFinite(V.Z);
    }

    bool ValidItem(const FAscendCompositionItem& Item)
    {
        const FVector Scale = Item.Transform.GetScale3D();
        return IsFinite(Item.HalfExtent) && Item.HalfExtent.GetMin() > 0 &&
            IsFinite(Item.Transform.GetLocation()) && IsFinite(Scale) && Scale.GetMin() > 0 &&
            FMath::IsNearlyEqual(Scale.X, Scale.Y, 1.e-4) && FMath::IsNearlyEqual(Scale.X, Scale.Z, 1.e-4) &&
            !Item.Transform.GetRotation().ContainsNaN() &&
            Item.Transform.GetRotation().GetAxisZ().Equals(FVector::UpVector, 1.e-4);
    }

    FFootprint Footprint(const FAscendCompositionItem& Item)
    {
        FFootprint F;
        const FVector Position = Item.Transform.GetLocation();
        const FVector X = Item.Transform.GetRotation().GetAxisX();
        const FVector Y = Item.Transform.GetRotation().GetAxisY();
        const double Scale = Item.Transform.GetScale3D().X;
        F.Center = FVector2D(Position.X, Position.Y);
        F.X = FVector2D(X.X, X.Y);
        F.Y = FVector2D(Y.X, Y.Y);
        F.Half = FVector2D(Item.HalfExtent.X * Scale, Item.HalfExtent.Y * Scale);
        F.Bottom = Position.Z;
        F.Top = Position.Z + Item.HalfExtent.Z * Scale * 2.;
        return F;
    }

    void Corners(const FFootprint& F, FVector2D (&Out)[4])
    {
        Out[0] = F.Center - F.X * F.Half.X - F.Y * F.Half.Y;
        Out[1] = F.Center + F.X * F.Half.X - F.Y * F.Half.Y;
        Out[2] = F.Center + F.X * F.Half.X + F.Y * F.Half.Y;
        Out[3] = F.Center - F.X * F.Half.X + F.Y * F.Half.Y;
    }

    bool Ground(const FAscendCompositionItem& Item, const FAscendCompositionContext& Context,
        float Tolerance, float& OutHeight)
    {
        const FFootprint F = Footprint(Item);
        FVector2D Points[4];
        Corners(F, Points);
        float Lowest = MAX_flt;
        float Highest = -MAX_flt;
        for (int32 I = 0; I < 5; ++I)
        {
            float Height = static_cast<float>(Context.LocalBounds.Min.Z);
            if (Context.GroundHeight && !Context.GroundHeight(I == 4 ? F.Center : Points[I], Height)) { return false; }
            if (!FMath::IsFinite(Height)) { return false; }
            Lowest = FMath::Min(Lowest, Height);
            Highest = FMath::Max(Highest, Height);
        }
        if (Highest - Lowest > FMath::Max(0.f, Tolerance) + Epsilon) { return false; }
        OutHeight = Highest;
        return true;
    }

    bool FitsSupportPlane(const FAscendCompositionItem& Item, const FAscendCompositionItem& Parent)
    {
        if (!Parent.bAllowSupport || !ValidItem(Item) || !ValidItem(Parent) ||
            !IsFinite(Parent.SupportCenter) || Parent.SupportHalfSize.X <= 0 || Parent.SupportHalfSize.Y <= 0) { return false; }
        const FVector Plane = Parent.Transform.TransformPosition(Parent.SupportCenter);
        if (!FMath::IsNearlyEqual(Item.Transform.GetLocation().Z, Plane.Z, Epsilon)) { return false; }
        FVector2D Points[4];
        Corners(Footprint(Item), Points);
        for (const FVector2D& P : Points)
        {
            const FVector Local = Parent.Transform.InverseTransformPosition(FVector(P.X, P.Y, Plane.Z));
            if (FMath::Abs(Local.X - Parent.SupportCenter.X) > Parent.SupportHalfSize.X + Epsilon ||
                FMath::Abs(Local.Y - Parent.SupportCenter.Y) > Parent.SupportHalfSize.Y + Epsilon) { return false; }
        }
        return true;
    }

    void Issue(FAscendCompositionRecord& Record, const FString& Label, int32 Count, const FString& Reason)
    {
        if (Count <= 0) { return; }
        for (FAscendCompositionIssue& Existing : Record.Issues)
        {
            if (Existing.Asset == Label && Existing.Reason == Reason) { Existing.Count += Count; return; }
        }
        auto& Added = Record.Issues.AddDefaulted_GetRef();
        Added.Asset = Label;
        Added.Count = Count;
        Added.Reason = Reason;
    }

    struct FEntry
    {
        FAscendCompositionEntry Rule;
        FAscendCompositionItem Template;
        int32 Index = 0;
        int32 Count = 0;
        double Volume = 0;
        bool bScale = false;
        float MinScale = 1;
        float MaxScale = 1;
    };

    enum class EReject : uint8 { Range, Ground, Support, Overlap, Scene, Count };

    FString RejectionReason(const int32 (&Counts)[static_cast<int32>(EReject::Count)])
    {
        const TCHAR* Reasons[] = {
            TEXT("完整轮廓超出生成范围或高度"),
            TEXT("找不到覆盖底面五点的水平地面"),
            TEXT("承托面无法完整容纳或层数已达上限"),
            TEXT("与组合内道具重叠，或可用空间不足"),
            TEXT("被场景中已有物体阻挡")
        };
        int32 Best = 0;
        for (int32 I = 1; I < static_cast<int32>(EReject::Count); ++I)
        {
            if (Counts[I] > Counts[Best]) { Best = I; }
        }
        return Reasons[Best];
    }

    bool ValidateCandidate(const FAscendCompositionItem& Candidate, const FAscendCompositionContext& Context,
        const TArray<FAscendCompositionItem>& Placed, float Gap, int32 IgnoreIndex, EReject& Reason)
    {
        if (!FAscendCompositionGenerator::InsideRange(Candidate, Context.LocalBounds)) { Reason = EReject::Range; return false; }
        for (int32 I = 0; I < Placed.Num(); ++I)
        {
            if (I != IgnoreIndex && FAscendCompositionGenerator::Overlap(Candidate, Placed[I], Gap))
            { Reason = EReject::Overlap; return false; }
        }
        if (Context.IsBlocked && Context.IsBlocked(Candidate)) { Reason = EReject::Scene; return false; }
        return true;
    }

    FVector2D GridPoint(const FVector2D& Min, const FVector2D& Max, const FVector2D& Cell, int32 Index)
    {
        const int32 NX = FMath::Clamp(FMath::FloorToInt((Max.X - Min.X) / FMath::Max(1., Cell.X)) + 1, 1, 2048);
        const int32 NY = FMath::Clamp(FMath::FloorToInt((Max.Y - Min.Y) / FMath::Max(1., Cell.Y)) + 1, 1, 2048);
        const int32 Slot = Index % (NX * NY);
        // Center the grid. Each cell is at least a complete footprint plus the authored gap.
        const FVector2D Start = (Min + Max - FVector2D((NX - 1) * Cell.X, (NY - 1) * Cell.Y)) * .5;
        return Start + FVector2D((Slot % NX) * Cell.X, (Slot / NX) * Cell.Y);
    }

    FVector2D ParentAnchor(const FAscendCompositionItem& Parent, int32 Entry, int32 Seed)
    {
        const uint32 Hash = HashCombineFast(GetTypeHash(Parent.Id), HashCombineFast(GetTypeHash(Entry), GetTypeHash(Seed)));
        FRandomStream Cluster(static_cast<int32>(Hash));
        return FVector2D(Cluster.FRandRange(-.6f, .6f), Cluster.FRandRange(-.6f, .6f));
    }
}

bool FAscendCompositionGenerator::ResolveProp(const UAscendCompositionProp& Prop, FAscendCompositionItem& Out, FString& Error)
{
    using namespace AscendComposition;
    Error.Reset();
    UStaticMesh* Mesh = Prop.Mesh.LoadSynchronous();
    if (!Mesh) { Error = TEXT("道具未配置有效 Static Mesh"); return false; }
    if (Prop.MaterialOverrides.Num() > Mesh->GetStaticMaterials().Num())
    { Error = TEXT("材质覆盖数量超出模型槽位数量"); return false; }
    for (const auto& Material : Prop.MaterialOverrides) if (!Material.IsNull() && !Material.LoadSynchronous())
    { Error = TEXT("找不到道具引用的覆盖材质"); return false; }
    if (!FMath::IsFinite(Prop.MeshScale) || Prop.MeshScale <= 0 || Prop.MeshRotation.ContainsNaN())
    { Error = TEXT("道具基准旋转或缩放无效"); return false; }
    const FBox Source = Mesh->GetBounds().GetBox();
    if (!Source.IsValid || !IsFinite(Source.Min) || !IsFinite(Source.Max) || Source.GetExtent().GetMin() <= 0)
    { Error = TEXT("Static Mesh 包围盒为空或无效"); return false; }
    const FQuat Rotation = Prop.MeshRotation.Quaternion();
    const FTransform Authored(Rotation, FVector::ZeroVector, FVector(Prop.MeshScale));
    const FBox Canonical = Source.TransformBy(Authored);
    const FVector Correction(-Canonical.GetCenter().X, -Canonical.GetCenter().Y, -Canonical.Min.Z);
    Out = FAscendCompositionItem();
    Out.Prop = const_cast<UAscendCompositionProp*>(&Prop);
    Out.Mesh = Mesh;
    Out.MaterialOverrides = Prop.MaterialOverrides;
    Out.Label = Prop.DisplayName.IsEmpty() ? Prop.GetName() : Prop.DisplayName.ToString();
    Out.MeshLocalTransform = FTransform(Rotation, Correction, FVector(Prop.MeshScale));
    Out.HalfExtent = Canonical.GetExtent();
    Out.SupportCenter = Prop.bCustomSupport ? Prop.SupportCenter : FVector(0, 0, Canonical.GetSize().Z);
    Out.SupportHalfSize = Prop.bCustomSupport ? Prop.SupportHalfSize : FVector2D(Out.HalfExtent.X, Out.HalfExtent.Y);
    Out.bEnableCollision = Prop.bEnableCollision;
    if (!IsFinite(Out.SupportCenter) || !FMath::IsFinite(Out.SupportHalfSize.X) || !FMath::IsFinite(Out.SupportHalfSize.Y) ||
        Out.SupportHalfSize.X <= 0 || Out.SupportHalfSize.Y <= 0 ||
        FMath::Abs(Out.SupportCenter.X) + Out.SupportHalfSize.X > Out.HalfExtent.X + Epsilon ||
        FMath::Abs(Out.SupportCenter.Y) + Out.SupportHalfSize.Y > Out.HalfExtent.Y + Epsilon ||
        Out.SupportCenter.Z < -Epsilon || Out.SupportCenter.Z > Out.HalfExtent.Z * 2 + Epsilon)
    { Error = TEXT("承托面必须位于归一化道具包围盒内且尺寸大于零"); return false; }
    if (Prop.bAllowRandomScale && (!FMath::IsFinite(Prop.MinScale) || !FMath::IsFinite(Prop.MaxScale) ||
        Prop.MinScale <= 0 || Prop.MaxScale < Prop.MinScale))
    { Error = TEXT("随机缩放区间无效"); return false; }
    return true;
}

bool FAscendCompositionGenerator::Overlap(const FAscendCompositionItem& A, const FAscendCompositionItem& B, float Gap)
{
    using namespace AscendComposition;
    if (!ValidItem(A) || !ValidItem(B)) { return true; }
    const FFootprint FA = Footprint(A), FB = Footprint(B);
    // Vertical face contact is necessary for stacking; the authored gap is lateral only.
    if (FA.Bottom >= FB.Top - Epsilon || FB.Bottom >= FA.Top - Epsilon) { return false; }
    const FVector2D D = FB.Center - FA.Center;
    const FVector2D Axes[] = { FA.X, FA.Y, FB.X, FB.Y };
    for (const FVector2D& Axis : Axes)
    {
        const double RA = FMath::Abs(FVector2D::DotProduct(FA.X, Axis)) * FA.Half.X +
            FMath::Abs(FVector2D::DotProduct(FA.Y, Axis)) * FA.Half.Y;
        const double RB = FMath::Abs(FVector2D::DotProduct(FB.X, Axis)) * FB.Half.X +
            FMath::Abs(FVector2D::DotProduct(FB.Y, Axis)) * FB.Half.Y;
        if (FMath::Abs(FVector2D::DotProduct(D, Axis)) >= RA + RB + FMath::Max(0.f, Gap) - Epsilon) { return false; }
    }
    return true;
}

FBox FAscendCompositionGenerator::ItemBounds(const FAscendCompositionItem& Item)
{
    using namespace AscendComposition;
    FBox Result(ForceInit);
    if (!ValidItem(Item)) { return Result; }
    const FFootprint F = Footprint(Item);
    FVector2D Points[4];
    Corners(F, Points);
    for (const FVector2D& P : Points) { Result += FVector(P.X, P.Y, F.Bottom); Result += FVector(P.X, P.Y, F.Top); }
    return Result;
}

bool FAscendCompositionGenerator::InsideRange(const FAscendCompositionItem& Item, const FBox& Bounds)
{
    using namespace AscendComposition;
    if (!Bounds.IsValid || !ValidItem(Item)) { return false; }
    const FBox Box = ItemBounds(Item);
    return Box.IsValid && Box.Min.X >= Bounds.Min.X - Epsilon && Box.Min.Y >= Bounds.Min.Y - Epsilon &&
        Box.Min.Z >= Bounds.Min.Z - Epsilon && Box.Max.X <= Bounds.Max.X + Epsilon &&
        Box.Max.Y <= Bounds.Max.Y + Epsilon && Box.Max.Z <= Bounds.Max.Z + Epsilon;
}

bool FAscendCompositionGenerator::SupportedBy(const FAscendCompositionItem& Child, const FAscendCompositionItem& Parent)
{
    return Child.Level == Parent.Level + 1 && AscendComposition::FitsSupportPlane(Child, Parent);
}

FAscendCompositionRecord FAscendCompositionGenerator::Generate(const UAscendCompositionPreset& Preset, int32 Seed,
    float Naturalness, bool bUseRules, const FAscendCompositionContext& Context)
{
    using namespace AscendComposition;
    FAscendCompositionRecord Record;
    Record.Id = FGuid::NewGuid();
    Record.Seed = Seed;
    Record.Naturalness = FMath::IsFinite(Naturalness) ? FMath::Clamp(Naturalness, 0.f, 1.f) : 0.f;
    Record.EntriesSnapshot = Preset.Entries;
    Record.SettingsSnapshot = Preset.Settings;
    Record.RangeSnapshot = Context.LocalBounds;
    Record.SettingsSnapshot.Naturalness = Record.Naturalness;
    Record.bUseRules = bUseRules;
    const float Nature = Record.Naturalness;
    const float Gap = FMath::IsFinite(Preset.Settings.Gap) ? FMath::Max(0.f, Preset.Settings.Gap) : 0.f;
    const int32 GlobalLayers = FMath::Clamp(Preset.Settings.MaxLayers, 1, 20);
    const int32 PerItemBudget = FMath::Clamp(Preset.Settings.CandidatesPerItem, 1, 4096);
    const int32 TotalBudget = FMath::Clamp(Preset.Settings.CandidateBudget, 1, 1000000);
    FRandomStream Random(Seed);
    TArray<FEntry> Entries;
    for (int32 Index = 0; Index < Preset.Entries.Num(); ++Index)
    {
        const auto& Rule = Preset.Entries[Index];
        if (!Rule.bEnabled) { continue; }
        const int32 Requested = FMath::Clamp(Rule.Count, 1, 1000000);
        Record.Requested = FMath::Min(MAX_int32 - Requested, Record.Requested) + Requested;
        UAscendCompositionProp* Prop = Rule.Prop.LoadSynchronous();
        const FString Label = Prop ? (Prop->DisplayName.IsEmpty() ? Prop->GetName() : Prop->DisplayName.ToString()) : Rule.Prop.ToString();
        if (!Prop) { Issue(Record, Label, Requested, TEXT("道具 DA 丢失或未配置")); continue; }
        FEntry Entry;
        FString Error;
        if (!ResolveProp(*Prop, Entry.Template, Error)) { Issue(Record, Label, Requested, Error); continue; }
        Entry.Index = Index;
        Entry.Rule = Rule;
        Entry.Count = FMath::Min(Requested, Rule.bDenseStack ? 300 : 100);
        if (Requested > Entry.Count) { Issue(Record, Label, Requested - Entry.Count, TEXT("超过单类生成数量上限")); }
        Entry.Rule.MaxLayer = FMath::Clamp(Rule.MaxLayer, 1, GlobalLayers);
        if (!bUseRules)
        {
            Entry.Rule.Place = EAscendCompositionPlace::Any;
            Entry.Rule.bAllowSupport = true;
            Entry.Rule.bFillSurface = false;
            Entry.Rule.bDenseStack = false;
        }
        Entry.Template.bAllowSupport = Entry.Rule.bAllowSupport;
        Entry.Template.EntryIndex = Index;
        Entry.Volume = Entry.Template.HalfExtent.X * Entry.Template.HalfExtent.Y * Entry.Template.HalfExtent.Z;
        Entry.bScale = Prop->bAllowRandomScale;
        Entry.MinScale = Prop->MinScale;
        Entry.MaxScale = Prop->MaxScale;
        Entries.Add(MoveTemp(Entry));
    }
    Entries.StableSort([](const FEntry& A, const FEntry& B)
    {
        const int32 APriority = A.Rule.Place == EAscendCompositionPlace::Surface ? 2 : (A.Rule.bAllowSupport ? 0 : 1);
        const int32 BPriority = B.Rule.Place == EAscendCompositionPlace::Surface ? 2 : (B.Rule.bAllowSupport ? 0 : 1);
        if (APriority != BPriority) { return APriority < BPriority; }
        if (A.Volume != B.Volume) { return A.Volume > B.Volume; }
        return A.Index < B.Index;
    });
    if (!Context.LocalBounds.IsValid || !IsFinite(Context.LocalBounds.Min) || !IsFinite(Context.LocalBounds.Max))
    {
        for (const FEntry& Entry : Entries) { Issue(Record, Entry.Template.Label, Entry.Count, TEXT("生成范围无效")); }
        return Record;
    }

    for (const FEntry& Entry : Entries)
    {
        const auto& Rule = Entry.Rule;
        for (int32 Copy = 0; Copy < Entry.Count; ++Copy)
        {
            if (Record.Items.Num() >= MaximumItems)
            { Issue(Record, Entry.Template.Label, Entry.Count - Copy, TEXT("达到每组合 350 件硬上限")); break; }
            if (Record.CandidatesTested >= TotalBudget)
            { Issue(Record, Entry.Template.Label, Entry.Count - Copy, TEXT("候选搜索预算耗尽")); break; }
            TArray<int32> Parents;
            for (int32 I = 0; I < Record.Items.Num(); ++I)
            {
                if (Record.Items[I].bAllowSupport && Record.Items[I].Level < Rule.MaxLayer) { Parents.Add(I); }
            }
            const bool bGroundAllowed = Rule.Place != EAscendCompositionPlace::Surface;
            if (!bGroundAllowed && Parents.IsEmpty())
            { Issue(Record, Entry.Template.Label, Entry.Count - Copy, TEXT("没有满足层数限制的承托面")); break; }
            FAscendCompositionItem Candidate = Entry.Template;
            Candidate.Id = FGuid(0xA5CE0001u, static_cast<uint32>(Seed), static_cast<uint32>(Entry.Index + 1), static_cast<uint32>(Copy + 1));
            const float Scale = Entry.bScale ? FMath::Lerp(1.f, Random.FRandRange(Entry.MinScale, Entry.MaxScale), Nature) : 1.f;
            Candidate.Transform.SetScale3D(FVector(Scale));
            FAscendCompositionItem Best;
            bool bFound = false;
            double BestScore = MAX_dbl;
            int32 Rejections[static_cast<int32>(EReject::Count)] = {};
            for (int32 Trial = 0; Trial < PerItemBudget && Record.CandidatesTested < TotalBudget; ++Trial)
            {
                ++Record.CandidatesTested;
                const bool bMixed = Rule.Place == EAscendCompositionPlace::Any && !Parents.IsEmpty();
                const bool bSurface = Rule.Place != EAscendCompositionPlace::Floor && !Parents.IsEmpty() && (!bGroundAllowed || Trial % 2 == 0);
                const int32 Sample = bMixed ? Trial / 2 : Trial;
                const bool bGrid = Nature == 0 || Sample % 4 == 3 || (Rule.bDenseStack && Sample % 2 == 0);
                const double AngleJitter = bGrid ? 0. : Random.FRandRange(-30.f, 30.f) * Nature;
                const double Cardinal = (bGrid && Nature > 0 ? (Sample / 4) % 2 : Sample % 2) * 90.;
                FVector2D TargetAnchor = FVector2D::ZeroVector;
                int32 ChildCount = 0;
                if (bSurface)
                {
                    const FAscendCompositionItem& Parent = Record.Items[Parents[Sample % Parents.Num()]];
                    const double ParentYaw = Parent.Transform.Rotator().Yaw;
                    Candidate.Transform.SetRotation(FRotator(0, ParentYaw + Cardinal + AngleJitter, 0).Quaternion());
                    const double RelativeYaw = FMath::DegreesToRadians(Cardinal + AngleJitter);
                    const double C = FMath::Abs(FMath::Cos(RelativeYaw)), S = FMath::Abs(FMath::Sin(RelativeYaw));
                    const double RelativeScale = Scale / Parent.Transform.GetScale3D().X;
                    const FVector2D Half((C * Candidate.HalfExtent.X + S * Candidate.HalfExtent.Y) * RelativeScale,
                        (S * Candidate.HalfExtent.X + C * Candidate.HalfExtent.Y) * RelativeScale);
                    const FVector2D Available = Parent.SupportHalfSize - Half;
                    if (Available.X < -Epsilon || Available.Y < -Epsilon) { ++Rejections[static_cast<int32>(EReject::Support)]; continue; }
                    const FVector2D Range(FMath::Max(0., Available.X), FMath::Max(0., Available.Y));
                    const FVector2D Anchor = ParentAnchor(Parent, Entry.Index, Seed) * Range * Nature;
                    FVector2D Offset;
                    if (Sample / Parents.Num() == 0) { Offset = Anchor; }
                    else if (bGrid)
                    {
                        const double ParentScale = Parent.Transform.GetScale3D().X;
                        Offset = GridPoint(-Range, Range, Half * 2. + FVector2D(Gap / ParentScale), Sample / Parents.Num() + Copy * 7);
                    }
                    else
                    {
                        const float Spread = Rule.bFillSurface || Sample % 3 == 0 ? 1.f : .55f;
                        Offset = FVector2D(FMath::Clamp(Anchor.X + Random.FRandRange(-Spread, Spread) * Range.X, -Range.X, Range.X),
                            FMath::Clamp(Anchor.Y + Random.FRandRange(-Spread, Spread) * Range.Y, -Range.Y, Range.Y));
                    }
                    const FVector Point = Parent.Transform.TransformPosition(Parent.SupportCenter + FVector(Offset.X, Offset.Y, 0));
                    const FVector AnchorWorld = Parent.Transform.TransformPosition(Parent.SupportCenter + FVector(Anchor.X, Anchor.Y, 0));
                    TargetAnchor = FVector2D(AnchorWorld.X, AnchorWorld.Y);
                    Candidate.Transform.SetLocation(Point);
                    Candidate.Level = Parent.Level + 1;
                    Candidate.ParentId = Parent.Id;
                    if (!SupportedBy(Candidate, Parent)) { ++Rejections[static_cast<int32>(EReject::Support)]; continue; }
                    for (const FAscendCompositionItem& Item : Record.Items) { if (Item.ParentId == Parent.Id) { ++ChildCount; } }
                }
                else
                {
                    Candidate.Transform.SetRotation(FRotator(0, Cardinal + AngleJitter, 0).Quaternion());
                    Candidate.Transform.SetLocation(FVector::ZeroVector);
                    const FBox FootBox = ItemBounds(Candidate);
                    const FVector2D Half(FootBox.GetExtent().X, FootBox.GetExtent().Y);
                    FVector2D Min(Context.LocalBounds.Min.X + Half.X, Context.LocalBounds.Min.Y + Half.Y);
                    FVector2D Max(Context.LocalBounds.Max.X - Half.X, Context.LocalBounds.Max.Y - Half.Y);
                    if (Max.X < Min.X - Epsilon || Max.Y < Min.Y - Epsilon) { ++Rejections[static_cast<int32>(EReject::Range)]; continue; }
                    if (Max.X < Min.X) { Min.X = Max.X = (Min.X + Max.X) * .5; }
                    if (Max.Y < Min.Y) { Min.Y = Max.Y = (Min.Y + Max.Y) * .5; }
                    FVector2D Point = (Min + Max) * .5;
                    TargetAnchor = Point;
                    if (Sample > 0 && Sample % 4 == 0 && !Record.Items.IsEmpty())
                    {
                        const FBox Neighbor = ItemBounds(Record.Items[(Sample / 4 + Copy) % Record.Items.Num()]);
                        Point = FVector2D(Neighbor.GetCenter().X, Neighbor.GetCenter().Y);
                        const int32 Side = (Sample / 4) % 4;
                        if (Side < 2) { Point.X += (Side == 0 ? -1 : 1) * (Neighbor.GetExtent().X + Half.X + Gap); }
                        else { Point.Y += (Side == 2 ? -1 : 1) * (Neighbor.GetExtent().Y + Half.Y + Gap); }
                    }
                    else if (Sample > 0 && bGrid)
                    { Point = GridPoint(Min, Max, Half * 2. + FVector2D(Gap), Sample + Copy * 7); }
                    else if (Sample > 0)
                    {
                        const double Spread = Sample % 3 == 0 ? 1. : .5;
                        Point += FVector2D(Random.FRandRange(-1.f, 1.f) * (Max.X - Min.X) * .5 * Spread,
                            Random.FRandRange(-1.f, 1.f) * (Max.Y - Min.Y) * .5 * Spread);
                    }
                    Candidate.Transform.SetLocation(FVector(Point.X, Point.Y, Context.LocalBounds.Min.Z));
                    Candidate.Level = 1;
                    Candidate.ParentId.Invalidate();
                    float Height = 0;
                    if (!Ground(Candidate, Context, Preset.Settings.GroundHeightTolerance, Height))
                    { ++Rejections[static_cast<int32>(EReject::Ground)]; continue; }
                    Candidate.Transform.SetLocation(FVector(Point.X, Point.Y, Height));
                }
                EReject Rejected = EReject::Range;
                if (!ValidateCandidate(Candidate, Context, Record.Items, Gap, INDEX_NONE, Rejected))
                { ++Rejections[static_cast<int32>(Rejected)]; continue; }
                const FVector Location = Candidate.Transform.GetLocation();
                const double Size = FMath::Max(25., Candidate.HalfExtent.X + Candidate.HalfExtent.Y);
                const double ClusterDistance = (FVector2D(Location.X, Location.Y) - TargetAnchor).Size() / Size;
                const double CompactDistance = FVector2D(Location.X, Location.Y).Size() / Size;
                const double LayerCost = Rule.bFillSurface && !Rule.bDenseStack ? 2. : .55;
                const double Score = CompactDistance * .35 + ClusterDistance * (.8 + Nature) +
                    (Candidate.Level - 1) * LayerCost + ChildCount * (Rule.bDenseStack ? .01 : .04) + Random.FRand() * Nature * .15;
                if (!bFound || Score < BestScore) { Best = Candidate; BestScore = Score; bFound = true; }
            }
            if (bFound) { Record.Items.Add(MoveTemp(Best)); }
            else
            {
                Issue(Record, Entry.Template.Label, 1, Record.CandidatesTested >= TotalBudget ?
                    TEXT("候选搜索预算耗尽") : RejectionReason(Rejections));
            }
        }
    }
    return Record;
}

int32 FAscendCompositionGenerator::Randomize(FAscendCompositionRecord& Record, int32 Seed, const FAscendCompositionContext& Context)
{
    using namespace AscendComposition;
    TSet<FGuid> Parents;
    for (const FAscendCompositionItem& Item : Record.Items) { if (Item.ParentId.IsValid()) { Parents.Add(Item.ParentId); } }
    FRandomStream Random(Seed);
    int32 Changed = 0;
    for (int32 Index = 0; Index < Record.Items.Num(); ++Index)
    {
        const FAscendCompositionItem& Original = Record.Items[Index];
        if (Parents.Contains(Original.Id) || !ValidItem(Original)) { continue; }
        const int32 MaxLayer = Record.EntriesSnapshot.IsValidIndex(Original.EntryIndex) ?
            FMath::Min(Record.SettingsSnapshot.MaxLayers, Record.EntriesSnapshot[Original.EntryIndex].MaxLayer) : Record.SettingsSnapshot.MaxLayers;
        if (Original.Level < 1 || Original.Level > MaxLayer) { continue; }
        if (Record.bUseRules && Record.EntriesSnapshot.IsValidIndex(Original.EntryIndex))
        {
            const EAscendCompositionPlace Place = Record.EntriesSnapshot[Original.EntryIndex].Place;
            if ((Place == EAscendCompositionPlace::Floor && Original.ParentId.IsValid()) ||
                (Place == EAscendCompositionPlace::Surface && !Original.ParentId.IsValid())) { continue; }
        }
        const FAscendCompositionItem* Parent = Original.ParentId.IsValid() ?
            Record.Items.FindByPredicate([&](const FAscendCompositionItem& Item) { return Item.Id == Original.ParentId; }) : nullptr;
        if (Original.ParentId.IsValid() && !Parent) { continue; }
        for (int32 Trial = 0; Trial < 24; ++Trial)
        {
            FAscendCompositionItem Candidate = Original;
            const double Delta = Random.FRandRange(-25.f, 25.f);
            if (FMath::Abs(Delta) < 1.) { continue; }
            Candidate.Transform.SetRotation(FRotator(0, Original.Transform.Rotator().Yaw + Delta, 0).Quaternion());
            if (Parent)
            {
                if (!SupportedBy(Candidate, *Parent)) { continue; }
            }
            else
            {
                float Height = 0;
                if (Candidate.Level != 1 || !Ground(Candidate, Context, Record.SettingsSnapshot.GroundHeightTolerance, Height) ||
                    FMath::Abs(Height - Candidate.Transform.GetLocation().Z) > Epsilon) { continue; }
            }
            EReject Reason = EReject::Range;
            if (!ValidateCandidate(Candidate, Context, Record.Items, Record.SettingsSnapshot.Gap, Index, Reason)) { continue; }
            Record.Items[Index] = MoveTemp(Candidate);
            ++Changed;
            break;
        }
    }
    return Changed;
}
