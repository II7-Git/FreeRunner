// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/FRTypes.h"
#include "FRScoreSet.generated.h"

/**
 * 점수 규칙 (2026-12-21, 기획서 5장). /Game/FreeRunner/Data/DA_Score 하나를 주행 관리와 기록이 함께 쓴다.
 * 내용은 스크립트 Tools/Score/build_score.py의 표에서 만든다 — 에셋을 직접 고치지 않는다.
 * 최종 점수 = 시간 점수 + 파쿠르 점수. 시간 점수 = (기준 시간 - 기록) x 초당 점수, 기준보다 느리면 0.
 */
UCLASS(BlueprintType)
class FREERUNNER_API UFRScoreSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** 동작 하나의 기본 점수 (콤보 배율 적용 전). 표에 없는 동작은 0점. */
	int32 GetActionPoints(EFRParkourAction Action) const;

	/** 최종 기록 시간(초)을 시간 점수로 바꾼다. */
	int32 ComputeTimeScore(float TotalTime) const;

	/** 연속 동작 수(0 = 첫 동작)에 맞는 콤보 배율. */
	float GetComboMultiplier(int32 ChainIndex) const;

	/** 동작별 기본 점수. */
	UPROPERTY(EditDefaultsOnly, Category = "Score")
	TMap<EFRParkourAction, int32> ActionPoints;

	/** 이 시간에 도착하면 시간 점수 0 (초). */
	UPROPERTY(EditDefaultsOnly, Category = "Score", meta = (ClampMin = "1"))
	float ParTime = 480.f;

	/** 기준 시간보다 1초 빠를 때마다 더하는 점수. */
	UPROPERTY(EditDefaultsOnly, Category = "Score", meta = (ClampMin = "0"))
	float TimePointsPerSecond = 30.f;

	/** 앞 동작 뒤 이 시간 안에 다음 동작을 하면 콤보가 이어진다 (게임 초). */
	UPROPERTY(EditDefaultsOnly, Category = "Score|Combo", meta = (ClampMin = "0"))
	float ComboWindow = 2.f;

	/** 이어진 동작 하나마다 오르는 배율. */
	UPROPERTY(EditDefaultsOnly, Category = "Score|Combo", meta = (ClampMin = "0"))
	float ComboStep = 0.1f;

	/** 콤보 배율 상한. */
	UPROPERTY(EditDefaultsOnly, Category = "Score|Combo", meta = (ClampMin = "1"))
	float ComboMaxMultiplier = 2.f;

	// 슬라이딩은 머리 위에 무언가 있을 때만 점수다. 그 높이는 이동 컴포넌트의 SlideCoverCheckHeight가 정한다.
};

namespace FRScore
{
	/** 기본 점수 규칙 경로. GameMode의 ScoreSettings 기본값으로 쓴다. */
	inline const TCHAR* DefaultScoreSetPath = TEXT("/Game/FreeRunner/Data/DA_Score.DA_Score");
}
