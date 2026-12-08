// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FRFXSet.generated.h"

class UNiagaraSystem;

/** 이펙트 하나: 나이아가라 시스템 + 색·크기 (시스템의 User.Color·User.Scale로 넘긴다). 비어 있으면 띄우지 않는다. */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRFXCue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FX")
	TObjectPtr<UNiagaraSystem> System;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FX")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FX", meta = (ClampMin = "0"))
	float Scale = 1.f;

	bool IsSet() const { return System != nullptr; }
};

/**
 * 파쿠르 동작 이펙트 목록 (2026-12-08, 만화·네온풍, 사용자 승인 설계). /Game/FreeRunner/Data/DA_FX.
 * 내용은 스크립트 Tools/FX/build_fx.py가 만든다 (에디터에서 직접 고치지 않는다).
 * 1단계: 점프·착지·벽 달리기·벽 차고 점프·슬라이딩.
 * 2단계 (2026-12-08, 사용자: "더 펑키하게, 더 다양한 상황에"): 벽 오르기·박차기·난간 박차기·질주 돌입·낙하 충돌·
 * 리스폰·점수 오브젝트.
 */
UCLASS(BlueprintType)
class FREERUNNER_API UFRFXSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** 일반 점프: 발밑 작은 링 + 위로 짧은 줄기. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue Jump;

	/** 착지: 바닥 링. 낙하 속도에 따라 크기가 커진다. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue Land;

	/** 큰 착지(LandHeavySpeed 이상): 링 위에 별 조각·먼지를 더한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue LandHeavy;

	/** 벽 달리기: 두 발에 붙어 벽을 따라 이어지는 리본 (달리는 동안 계속). */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue WallRunTrail;

	/** 벽 차고 점프: 벽면에 방사형 별. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue WallJump;

	/** 슬라이딩: 발밑에서 뒤로 튀는 불꽃 (미끄러지는 동안 계속). */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue Slide;

	/** 벽 타고 오르기 시작: 벽을 찬 자리에 작은 링 + 위로 튀는 줄기. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue ClimbStart;

	/** 벽 오르기 박차기: 손 짚은 자리에 만화 폭발 + 별. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue ClimbBoost;

	/** 난간 박차기 점프: 발밑 만화 폭발 + 앞으로 뻗는 줄기. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue ParapetJump;

	/** 질주 돌입: 뒤에 남는 세로 충격파 링 + 뒤로 흩어지는 줄기. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRFXCue SpeedBurst;

	/** 낙하 랙돌이 거리에 부딪힘: 먼지 (만화 장식 없이). */
	UPROPERTY(EditDefaultsOnly, Category = "Gameplay")
	FFRFXCue FallImpact;

	/** 리스폰: 발밑에서 솟는 링 + 반짝이. */
	UPROPERTY(EditDefaultsOnly, Category = "Gameplay")
	FFRFXCue Respawn;

	/** 점수 오브젝트를 먹음: 몸 둘레 별 폭발. */
	UPROPERTY(EditDefaultsOnly, Category = "Gameplay")
	FFRFXCue Bonus;

	/** 이 낙하 속도(cm/s) 아래 착지는 이펙트가 없다. 기본 점프 착지는 약 500. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Landing", meta = (ClampMin = "0"))
	float LandMinSpeed = 600.f;

	/** 이 낙하 속도 이상이면 LandHeavy를 더한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Landing", meta = (ClampMin = "0"))
	float LandHeavySpeed = 900.f;

	/** 이 낙하 속도에서 착지 링이 가장 크다 (LandMaxScale배). */
	UPROPERTY(EditDefaultsOnly, Category = "Movement|Landing", meta = (ClampMin = "0"))
	float LandMaxSpeed = 1800.f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement|Landing", meta = (ClampMin = "1"))
	float LandMaxScale = 1.8f;
};

namespace FRFX
{
	/** 기본 이펙트 목록 경로. UFRMovementFXComponent의 FXSet 기본값으로 쓴다. */
	inline const TCHAR* DefaultFXSetPath = TEXT("/Game/FreeRunner/Data/DA_FX.DA_FX");
}
