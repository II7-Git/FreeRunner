// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** UI 위젯들이 같이 쓰는 표시 형식. */
namespace FRUIFormat
{
	/** 기록 시간 "MM:SS.cc". 정수 센티초로 변환해 "00:60.00" 반올림 오류를 막고 주행 HUD와 표기를 맞춘다. */
	inline FText RaceTime(float Seconds)
	{
		const int32 TotalCentiseconds = FMath::Max(FMath::FloorToInt(Seconds * 100.f), 0);
		const int32 Minutes = TotalCentiseconds / 6000;
		const int32 Secs = (TotalCentiseconds / 100) % 60;
		const int32 Cents = TotalCentiseconds % 100;
		return FText::FromString(FString::Printf(TEXT("%02d:%02d.%02d"), Minutes, Secs, Cents));
	}

	/** 점수 "12,340". 영어 UI라 컴퓨터 지역 설정과 상관없이 쉼표로 세 자리씩 끊는다. */
	inline FString Score(int32 Points)
	{
		const FString Digits = FString::FromInt(FMath::Abs(Points));
		FString Out;
		Out.Reserve(Digits.Len() + Digits.Len() / 3 + 1);
		if (Points < 0)
		{
			Out.AppendChar(TEXT('-'));
		}
		for (int32 i = 0; i < Digits.Len(); ++i)
		{
			if (i > 0 && (Digits.Len() - i) % 3 == 0)
			{
				Out.AppendChar(TEXT(','));
			}
			Out.AppendChar(Digits[i]);
		}
		return Out;
	}

	/** 콤보 배율 "x1.5". */
	inline FString Multiplier(float Value)
	{
		return FString::Printf(TEXT("x%.1f"), Value);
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
