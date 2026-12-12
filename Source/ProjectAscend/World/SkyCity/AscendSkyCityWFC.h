#pragma once

#include "World/SkyCity/AscendSkyCityLayout.h"

/** Graph WFC: weighted minimum entropy, arc propagation, floor quotas and backtracking.
 * Domains are island styles, and constraints run across the actual portal graph.
 * This selects authored terrain grammars; it does not invent geometry from a screenshot.
 */
struct FAscendSkyCityWFC
{
    static bool Compatible(const FAscendSkyIslandStyle& A, const FAscendSkyIslandStyle& B)
    {
        return A.Theme!=B.Theme && (A.AllowedNeighbours.IsEmpty() || A.AllowedNeighbours.Contains(B.Theme))
            && (B.AllowedNeighbours.IsEmpty() || B.AllowedNeighbours.Contains(A.Theme));
    }

    static bool Solve(TArray<FAscendSkyRoom>& Rooms, const TArray<FAscendSkyIslandStyle>& Styles,
        int32 Seed, int32 Budget, int32& Backtracks)
    {
        Backtracks=0;
        if (Styles.Num()!=6 || Rooms.IsEmpty()) { return false; }
        TSet<EAscendSkyIslandTheme> Themes;
        for (const auto& S : Styles)
        {
            if (uint8(S.Theme)>5 || !FMath::IsFinite(S.Weight) || S.Weight<=0 || S.RadialProfile.Num()<8 || S.RadialProfile.Num()>64
                || !FMath::IsFinite(S.Stretch.X) || !FMath::IsFinite(S.Stretch.Y) || S.Stretch.X<=0 || S.Stretch.Y<=0) { return false; }
            for (float Radius : S.RadialProfile) { if (!FMath::IsFinite(Radius) || Radius<=0) { return false; } }
            Themes.Add(S.Theme);
        }
        if (Themes.Num()!=6) { return false; }
        auto Singleton=[](uint32 D) { return D && !(D&(D-1)); };
        TArray<uint32> Domains; Domains.Init(0,Rooms.Num());
        TMap<int32,int32> FloorCounts;
        for (const auto& R : Rooms)
        {
            FloorCounts.FindOrAdd(R.FloorIndex)++;
            for (int32 S=0;S<Styles.Num();++S)
            {
                const auto Theme=Styles[S].Theme;
                bool Allowed=true;
                if (R.Kind==EAscendSkyRoomKind::Start) { Allowed=Theme==EAscendSkyIslandTheme::Meadow || Theme==EAscendSkyIslandTheme::TwinCoves; }
                else if (R.Kind==EAscendSkyRoomKind::Rest) { Allowed=uint8(Theme)<=uint8(EAscendSkyIslandTheme::TwinCoves); }
                else if (R.Kind==EAscendSkyRoomKind::Elite) { Allowed=uint8(Theme)>=uint8(EAscendSkyIslandTheme::RuinGarden); }
                else if (R.Kind==EAscendSkyRoomKind::Boss) { Allowed=Theme==EAscendSkyIslandTheme::Crown; }
                if (Allowed) { Domains[R.Id]|=1u<<S; }
            }
        }
        auto Propagate=[&](TArray<uint32>& Wave)
        {
            bool Changed=true;
            while (Changed)
            {
                Changed=false;
                for (const auto& Floor : FloorCounts)
                {
                    int32 Used[6]={}; const int32 Limit=Floor.Value<=6 ? 1 : 2;
                    for (const auto& R : Rooms)
                    {
                        if (!Wave[R.Id]) { return false; }
                        if (R.FloorIndex==Floor.Key && Singleton(Wave[R.Id]))
                        { for (int32 S=0;S<6;++S) { if (Wave[R.Id]&(1u<<S)) { if (++Used[S]>Limit) { return false; } } } }
                    }
                    for (const auto& R : Rooms)
                    {
                        if (R.FloorIndex!=Floor.Key || Singleton(Wave[R.Id])) { continue; }
                        const uint32 Before=Wave[R.Id];
                        for (int32 S=0;S<6;++S) { if (Used[S]>=Limit) { Wave[R.Id]&=~(1u<<S); } }
                        if (!Wave[R.Id]) { return false; }
                        Changed|=Before!=Wave[R.Id];
                    }
                }
                for (const auto& R : Rooms)
                {
                    for (int32 N : R.Neighbours)
                    {
                        const uint32 Before=Wave[R.Id];
                        for (int32 S=0;S<6;++S)
                        {
                            if (!(Wave[R.Id]&(1u<<S))) { continue; }
                            bool Supported=false;
                            for (int32 T=0;T<6;++T)
                            { if ((Wave[N]&(1u<<T)) && Compatible(Styles[S],Styles[T])) { Supported=true; break; } }
                            if (!Supported) { Wave[R.Id]&=~(1u<<S); }
                        }
                        if (!Wave[R.Id]) { return false; }
                        Changed|=Before!=Wave[R.Id];
                    }
                }
            }
            return true;
        };
        FRandomStream Random(Seed); int32 Decisions=0;
        TFunction<bool(TArray<uint32>&)> Search;
        Search=[&](TArray<uint32>& Wave)
        {
            if (!Propagate(Wave)) { return false; }
            int32 Cell=INDEX_NONE; double Best=DBL_MAX;
            for (int32 I=0;I<Wave.Num();++I)
            {
                if (Singleton(Wave[I])) { continue; }
                double Sum=0,WeightedLog=0;
                for (int32 S=0;S<6;++S) { if (Wave[I]&(1u<<S)) { const double W=Styles[S].Weight; Sum+=W; WeightedLog+=W*FMath::Loge(W); } }
                const double Entropy=FMath::Loge(Sum)-WeightedLog/Sum+Random.FRand()*1.e-6;
                if (Entropy<Best) { Best=Entropy; Cell=I; }
            }
            if (Cell==INDEX_NONE) { return true; }
            uint32 Candidates=Wave[Cell];
            while (Candidates)
            {
                if (++Decisions>Budget) { return false; }
                double Total=0;
                for (int32 S=0;S<6;++S) { if (Candidates&(1u<<S)) { Total+=Styles[S].Weight; } }
                double Pick=Random.FRand()*Total; int32 Chosen=INDEX_NONE;
                for (int32 S=0;S<6;++S) { if (Candidates&(1u<<S)) { Chosen=S; Pick-=Styles[S].Weight; if (Pick<=0) { break; } } }
                TArray<uint32> Trial=Wave; Trial[Cell]=1u<<Chosen;
                if (Search(Trial)) { Wave=MoveTemp(Trial); return true; }
                ++Backtracks; Candidates&=~(1u<<Chosen);
            }
            return false;
        };
        if (!Search(Domains)) { return false; }
        for (auto& R : Rooms)
        {
            for (int32 S=0;S<6;++S) { if (Domains[R.Id]&(1u<<S)) { R.StyleIndex=S; R.Theme=Styles[S].Theme; break; } }
            R.FootprintVariant=int32(R.Theme); R.WFCBacktracks=Backtracks;
        }
        return true;
    }
};
