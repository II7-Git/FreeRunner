// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/FRScoreSet.h"

int32 UFRScoreSet::GetActionPoints(EFRParkourAction Action) const
{
	const int32* Points = ActionPoints.Find(Action);
	return Points ? FMath::Max(0, *Points) : 0;
}

int32 UFRScoreSet::ComputeTimeScore(float TotalTime) const
{
	const float SecondsUnderPar = FMath::Max(0.f, ParTime - TotalTime);
	return FMath::RoundToInt(SecondsUnderPar * TimePointsPerSecond);
}

float UFRScoreSet::GetComboMultiplier(int32 ChainIndex) const
{
	return FMath::Min(ComboMaxMultiplier, 1.f + ComboStep * static_cast<float>(FMath::Max(0, ChainIndex)));
}
