// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FRFXSet.generated.h"

class UMaterialInterface;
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

	/** 만화 컷 세기 (0~1, 0이면 없음, 2026-12-13): 화면이 잠깐 인쇄 만화(망점·잉크 외곽선·색판 어긋남)로 바뀐다.
	 * 테두리 망점 색은 Color. */
	UPROPERTY(
		EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FX|ComicCut", meta = (ClampMin = "0", ClampMax = "1"))
	float ComicCut = 0.f;

	/** 히트스톱 시간 (초, 실제 시간). 0이면 멈추지 않는다. 게임 시간 전체가 느려지므로 짧게 둔다. */
	UPROPERTY(
		EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FX|ComicCut", meta = (ClampMin = "0", ClampMax = "0.2"))
	float HitStop = 0.f;

	/** 시야각 펀치 (도). 양수 = 잠깐 좁아짐(당겨 봄), 음수 = 잠깐 넓어짐. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FX|ComicCut")
	float FOVPunch = 0.f;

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

	// ---- 만화 컷 (2026-12-13, 사용자 승인 설계 A안: 큰 동작 순간에만 화면이 인쇄 만화 한 컷이 된다) ----

	/** 만화 컷 후처리 머티리얼 (Amount·Age 스칼라, Tint 벡터 파라미터). 비어 있으면 화면 효과 없이 히트스톱·펀치만. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut")
	TObjectPtr<UMaterialInterface> ComicCutMaterial;

	/** 만화 컷 길이 (초, 실제 시간). 앞쪽 ComicCutHoldRatio 동안 그대로 있다가 가운데부터 걷힌다. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "0.05"))
	float ComicCutDuration = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "0", ClampMax = "0.9"))
	float ComicCutHoldRatio = 0.3f;

	/** 히트스톱 동안의 전체 시간 배율. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "0.01", ClampMax = "1"))
	float HitStopTimeDilation = 0.05f;

	/** 이 시간(초, 실제 시간) 안에 만화 컷이 다시 오면 연속으로 친다 (2026-12-13: 마주 보는 벽 연속 벽 점프가 0.5초마다
	 * 같은 세기로 화면을 바꿔 피곤했다). 마주 보는 벽 3.5m 사이 연속 벽 점프 간격은 약 1.06초. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "0"))
	float ComicChainWindow = 1.6f;

	/** 연속 중 약한 컷의 세기·히트스톱·펀치 배수. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "0", ClampMax = "1"))
	float ComicChainScale = 0.45f;

	/** 연속 몇 번째마다 다시 크게 터뜨리는지 (3 = 1번째 크게, 2번째 약하게, 3번째 크게, 4·5번째 약하게, 6번째 크게...).
	 * 1이면 줄이지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "1"))
	int32 ComicChainPeakEvery = 3;

	/** 시야각 펀치 길이 (초, 실제 시간): 앞 15%에 들어갔다가 나머지 동안 돌아온다. */
	UPROPERTY(EditDefaultsOnly, Category = "ComicCut", meta = (ClampMin = "0.05"))
	float FOVPunchDuration = 0.3f;
};

namespace FRFX
{
	/** 기본 이펙트 목록 경로. UFRMovementFXComponent의 FXSet 기본값으로 쓴다. */
	inline const TCHAR* DefaultFXSetPath = TEXT("/Game/FreeRunner/Data/DA_FX.DA_FX");
}
