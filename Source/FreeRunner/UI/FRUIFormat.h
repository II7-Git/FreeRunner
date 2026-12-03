// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** UI 위젯들이 같이 쓰는 표시 형식. */
namespace FRUIFormat
{
	/** 기록 시간 "MM:SS.cc". */
	inline FText RaceTime(float Seconds)
	{
		const float Clamped = FMath::Max(Seconds, 0.f);
		const int32 Minutes = FMath::FloorToInt(Clamped / 60.f);
		const float Rest = Clamped - Minutes * 60.f;
		return FText::FromString(FString::Printf(TEXT("%02d:%05.2f"), Minutes, Rest));
	}

	/** 보너스·패널티 초 "-3s" / "+10s" (소수점이 있으면 한 자리). */
	inline FText SignedSeconds(float Seconds)
	{
		const TCHAR* Sign = Seconds < 0.f ? TEXT("-") : TEXT("+");
		const float Abs = FMath::Abs(Seconds);
		const bool bWhole = FMath::IsNearlyEqual(Abs, FMath::RoundToFloat(Abs), 0.05f);
		return FText::FromString(
			bWhole ? FString::Printf(TEXT("%s%.0fs"), Sign, Abs) : FString::Printf(TEXT("%s%.1fs"), Sign, Abs));
	}
}
