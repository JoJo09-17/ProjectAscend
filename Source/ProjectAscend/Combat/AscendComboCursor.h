#pragma once
#include "Combat/AscendMeleeProfile.h"

// One transition model shared by combat execution and read-only combo previews.
namespace AscendCombo
{
struct FCursor { int32 Index=0; int32 Third=0; int32 Branch=INDEX_NONE; };
inline bool IsBranch(const UAscendMeleeProfile* P,const FCursor& C,bool Heavy)
{
    return Heavy && P && P->CombatStyle==EAscendCombatProfileStyle::Saber &&
        P->bAllowMixedCombos && P->LightFourthHeavyFollowUps.IsValidIndex(C.Branch);
}
inline int32 Count(const UAscendMeleeProfile* P,const FCursor& C,bool Heavy)
{
    if (!P) { return 0; }
    if (IsBranch(P,C,Heavy)) { return P->LightFourthHeavyFollowUps.Num(); }
    return Heavy ? (P->HeavyAttacks.IsEmpty() ? 1 : P->HeavyAttacks.Num()) : P->LightAttacks.Num();
}
inline int32 Next(const UAscendMeleeProfile* P,const FCursor& C,bool Heavy)
{
    if (IsBranch(P,C,Heavy)) { return C.Branch; }
    const int32 N=Count(P,C,Heavy);
    if (N<=0) { return 0; }
    if (Heavy && C.Third>0 && P->bAllowMixedCombos) { return FMath::Min(3,N-1); }
    return C.Index%N;
}
inline const FAscendMeleeAttack& Attack(const UAscendMeleeProfile* P,const FCursor& C,bool Heavy,int32 Stage)
{
    static const FAscendMeleeAttack Empty;
    if (!P) { return Empty; }
    if (!Heavy && Stage==2 && C.Third>0 && P->CombatStyle==EAscendCombatProfileStyle::Saber &&
        P->LightThirdFollowUps.IsValidIndex(C.Third-1)) { return P->LightThirdFollowUps[C.Third-1]; }
    if (IsBranch(P,C,Heavy)) { return P->LightFourthHeavyFollowUps[Stage]; }
    if (Heavy && P->HeavyAttacks.IsEmpty()) { return P->HeavyAttack; }
    const auto& Stages=Heavy ? P->HeavyAttacks : P->LightAttacks;
    return Stages.IsEmpty() ? Empty : Stages[FMath::Clamp(Stage,0,Stages.Num()-1)];
}
inline void Advance(const UAscendMeleeProfile* P,FCursor& C,bool Heavy,int32 Stage)
{
    const int32 N=Count(P,C,Heavy);
    if (IsBranch(P,C,Heavy))
    { C.Branch=Stage+1<N ? Stage+1 : INDEX_NONE; C.Index=0; C.Third=0; return; }
    C.Branch=!Heavy && Stage==3 && P && P->CombatStyle==EAscendCombatProfileStyle::Saber &&
        P->bAllowMixedCombos && !P->LightFourthHeavyFollowUps.IsEmpty() ? 0 : INDEX_NONE;
    if (!Heavy && Stage==2 && P && P->CombatStyle==EAscendCombatProfileStyle::Saber &&
        P->LightThirdFollowUps.Num()==2 && C.Third<2)
    { ++C.Third; C.Index=2; return; }
    C.Third=0; C.Index=N>0 ? (Stage+1)%N : 0;
}
inline bool AtEnd(const FCursor& C) { return C.Index==0 && C.Third==0 && C.Branch==INDEX_NONE; }
}
