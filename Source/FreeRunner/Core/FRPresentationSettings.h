// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FRPresentationSettings.generated.h"

class UAnimMontage;

/** 걸어 들어오는 캐릭터가 시작 숏 화면 어느 쪽에서 들어오는지. */
UENUM()
enum class EFRScreenSide : uint8
{
	Any,
	Left,
	Right,
};

/**
 * 게임 시작·엔딩 연출의 시간·거리·카메라 값 (2026-12-07, 사용자 승인 설계).
 * 내용은 스크립트 Tools/Presentation/build_presentation.py의 표가 만든다 — DA를 에디터에서 직접 고치지 말고 표를 고친다.
 * 거리는 cm, 시간은 초, 각도는 도. "앞"은 출발 리스폰 방향(시작) / 캐릭터가 기둥으로 걸어간 방향(엔딩).
 */
UCLASS(BlueprintType)
class FREERUNNER_API UFRPresentationSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ---- 공통 ----

	/** 연출 중 걷는 캐릭터가 목표 지점에 닿았다고 보는 반경. */
	UPROPERTY(EditDefaultsOnly, Category = "Common", meta = (ClampMin = "1"))
	float WalkAcceptRadius = 25.f;

	/** 걷기 연출이 막혔을 때 포기하기까지의 여유 시간 (걸리는 시간 계산값 + 이 값). */
	UPROPERTY(EditDefaultsOnly, Category = "Common", meta = (ClampMin = "0"))
	float WalkTimeoutMargin = 1.5f;

	/** 연출 중 걷기 속도 (cm/s). 샘플 걷기 속도(WalkSpeeds 앞 200)와 맞춘다 — 시간 계산에만 쓰고 실제 속도는 샘플 걷기 상태가 정한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Common", meta = (ClampMin = "10"))
	float WalkSpeed = 200.f;

	// ---- 시작: 타이틀 원경 → 출발 옥상 ----

	/** 타이틀 카메라에서 시작 숏까지 날아오는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "0.1"))
	float IntroFlightTime = 3.f;

	/**
	 * 날아오는 경로는 타이틀 카메라에서 시작 숏으로 비스듬히 내려가는 직선이다. 직선이 건물에 막힐 때만
	 * 가운데를 이 높이까지 띄워 곡선으로 넘는다 (cm). 처음엔 늘 위로 솟았다 내려와 어색했다 (2026-12-07 사용자 피드백).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "0"))
	float IntroFlightMaxLift = 4000.f;

	/** 시작 숏 카메라 위치: 출발 지점(발) 기준 (앞 +X, 오른쪽 +Y, 위 +Z). 캐릭터가 카메라 옆을 지나 앞으로 걸어 나간다. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro")
	FVector IntroCameraOffset = FVector(-700.f, 220.f, 190.f);

	/** 시작 숏 카메라가 바라보는 점: 출발 지점(발) 기준. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro")
	FVector IntroLookOffset = FVector(400.f, 0.f, 90.f);

	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "10", ClampMax = "170"))
	float IntroCameraFOV = 75.f;

	/**
	 * 카메라가 시작 숏에 멈추기 이만큼 전에 걸어오는 캐릭터가 시작 숏 화면에 들어오게 걷기 시작 시각을 맞춘다 (초).
	 * 카메라가 멈춘 뒤 캐릭터를 기다리는 빈 시간이 없게 한다 (2026-12-07 사용자 피드백).
	 * 들어오기까지 비행 시간보다 오래 걸리면 걷기 시작점을 출발 지점 쪽으로 당긴다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "0"))
	float IntroWalkLeadTime = 0.3f;

	/** 캐릭터가 걸어 들어오기 시작하는 곳: 출발 지점 뒤 이 거리. 막혀 있으면 줄인다. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "0"))
	float IntroWalkInDistance = 1000.f;

	/**
	 * 캐릭터가 시작 숏 화면의 이쪽에서 걸어 들어오는 자리를 우선한다 (출발 방향 다음, 화면 가장자리 트임보다 앞).
	 * 그런 자리가 없으면 반대쪽에서도 들어온다. 2026-12-08 사용자 피드백: 왼쪽에서 들어오는 게 앵글상 좋다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Intro")
	EFRScreenSide IntroWalkInSide = EFRScreenSide::Left;

	/** 걷기 시작 후 팔 풀기 몽타주를 시작하기까지. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "0"))
	float IntroStretchDelay = 0.6f;

	/** 걸으면서 재생할 팔 풀기 몽타주 (상체 슬롯 UpperBody). 비어 있으면 그냥 걷는다. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro")
	TSoftObjectPtr<UAnimMontage> IntroStretchMontage;

	/** 걸어 들어온 뒤 게임 카메라로 넘어가는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "Intro", meta = (ClampMin = "0"))
	float IntroHandoffBlendTime = 1.f;

	// ---- 엔딩: 기둥 가운데로 걷기 → 정면 → 원경 ----

	/** 기둥이 꺼지는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0"))
	float BeaconFadeTime = 0.6f;

	/** 게임 카메라 자리에서 캐릭터 정면으로 돌아가는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0.1"))
	float OutroFrontTime = 2.5f;

	/** 정면 숏: 캐릭터와의 거리, 캐릭터 가운데 기준 카메라 높이, 시야각. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "50"))
	float OutroFrontDistance = 320.f;

	UPROPERTY(EditDefaultsOnly, Category = "Outro")
	float OutroFrontHeight = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "10", ClampMax = "170"))
	float OutroFrontFOV = 60.f;

	/** 카메라가 바라보는 캐릭터 부위: 캐릭터 가운데(캡슐 중심) 기준 높이. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro")
	float OutroLookHeight = 50.f;

	/**
	 * 기둥 가운데에 닿은 뒤 출발 지점 쪽으로 돌아서는 속도 (도/초). 왔던 길을 되돌아보는 연출 (2026-12-08 사용자 피드백):
	 * 정면 숏은 코스 쪽에서 캐릭터 얼굴을 보고, 원경은 캐릭터 등 뒤에서 코스를 함께 내려다본다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "10"))
	float OutroFaceCourseTurnRate = 240.f;

	/** 정면 숏에서 멈춰 보여 주는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0"))
	float OutroFrontHold = 0.8f;

	/** 같은 방향으로 돌며 멀어져 지나온 코스를 보여 주는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0.1"))
	float OutroPullBackTime = 8.f;

	/**
	 * 멀어지는 동안 적어도 이만큼은 돈다 (도). 코스를 지나 기둥으로 걸어오면 정면과 원경 자리가 거의 같아
	 * 돌지 않고 멀어지기만 해서, 남은 회전이 이보다 작으면 한 바퀴를 더 돈다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0", ClampMax = "360"))
	float OutroMinPullBackTurn = 90.f;

	/** 원경 숏: 캐릭터와의 거리·높이·시야각. 끝에는 캐릭터 뒤쪽(코스 반대편) 위에서 코스 쪽을 본다. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "100"))
	float OutroFinalDistance = 5500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Outro")
	float OutroFinalHeight = 2200.f;

	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "10", ClampMax = "170"))
	float OutroFinalFOV = 70.f;

	/** 원경 숏이 바라보는 점: 캐릭터에서 출발 지점 쪽으로 이 거리, 캐릭터보다 이 높이만큼 아래. */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0"))
	float OutroFarLookDistance = 20000.f;

	UPROPERTY(EditDefaultsOnly, Category = "Outro")
	float OutroFarLookDrop = 4000.f;

	/** 원경에 닿은 뒤 기록 창이 떠 있는 동안 계속 도는 속도 (도/초, 회전 방향은 같다). */
	UPROPERTY(EditDefaultsOnly, Category = "Outro", meta = (ClampMin = "0"))
	float OutroDriftYawSpeed = 1.5f;
};

namespace FRPresentation
{
	/** 기본 연출 설정 경로. AFRGameMode::PresentationSettings 기본값으로 쓴다. */
	inline const TCHAR* DefaultSettingsPath = TEXT("/Game/FreeRunner/Data/DA_Presentation.DA_Presentation");
}
