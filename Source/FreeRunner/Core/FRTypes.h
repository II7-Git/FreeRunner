// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "FRTypes.generated.h"

/**
 * FreeRunner 커스텀 이동 모드. CMC의 MOVE_Custom과 함께 CustomMovementMode 값으로 쓴다.
 * 새 파쿠르 동작(슬라이딩, 벽 달리기 등)은 단계별로 여기에 추가한다.
 */
UENUM(BlueprintType)
enum class EFRCustomMovementMode : uint8
{
	None	UMETA(DisplayName = "None"),
	Slide	UMETA(DisplayName = "Slide"),
	/** 벽을 차고 위로 올라가 가장자리를 잡으러 가는 짧은 구간. */
	WallRunUp	UMETA(DisplayName = "Wall Run Up"),
	/** 공중에서 옆 벽을 따라 달린다. */
	WallRun		UMETA(DisplayName = "Wall Run"),
};

/** 벽 달리기 중 벽이 캐릭터의 어느 쪽에 있는지. */
UENUM(BlueprintType)
enum class EFRWallSide : uint8
{
	Left	UMETA(DisplayName = "Left"),
	Right	UMETA(DisplayName = "Right"),
};

/** 벽 달리기가 끝난 이유. 겉모습(몽타주 정리)과 로그에 쓴다. */
UENUM(BlueprintType)
enum class EFRWallRunEndReason : uint8
{
	/** 벽이 끝났거나 벽이 크게 꺾였다. */
	WallEnded	UMETA(DisplayName = "Wall Ended"),
	/** 최대 시간을 다 썼다. */
	Timeout		UMETA(DisplayName = "Timeout"),
	/** 벽 차고 점프로 떨어졌다. */
	Jumped		UMETA(DisplayName = "Jumped"),
	/** 바닥에 닿았다. */
	Landed		UMETA(DisplayName = "Landed"),
	/** 앞이 막혔거나 천장에 닿았다. */
	Blocked		UMETA(DisplayName = "Blocked"),
	/** 입력을 벽 반대쪽으로 꺾어 스스로 떨어졌다. */
	Released	UMETA(DisplayName = "Released"),
	/** 리스폰 등 외부에서 끊었다. */
	Cancelled	UMETA(DisplayName = "Cancelled"),
};

/** 한 판(런)의 진행 상태. */
UENUM(BlueprintType)
enum class EFRRunState : uint8
{
	/** 출발 옥상에서 대기 중. 출발 영역을 벗어나면 Running이 된다. */
	Ready		UMETA(DisplayName = "Ready"),
	Running		UMETA(DisplayName = "Running"),
	/** 도착 옥상에 섰다. 재시작 전까지 낙하·획득을 무시한다. */
	Finished	UMETA(DisplayName = "Finished"),
};

/** 코스 건물 컨셉 (기획서 3-2). 옥상 오브젝트 구성의 기준. */
UENUM(BlueprintType)
enum class EFRBuildingConcept : uint8
{
	Brownstone		UMETA(DisplayName = "Brownstone"),
	PrewarApartment	UMETA(DisplayName = "Prewar Apartment"),
	Office			UMETA(DisplayName = "Office"),
	Factory			UMETA(DisplayName = "Factory / Warehouse"),
	Construction	UMETA(DisplayName = "Construction Site"),
	Tower			UMETA(DisplayName = "Tower / Hotel"),
};

/** 옥상 영역의 역할. */
UENUM(BlueprintType)
enum class EFRRooftopRole : uint8
{
	Normal	UMETA(DisplayName = "Normal"),
	Start	UMETA(DisplayName = "Start"),
	Goal	UMETA(DisplayName = "Goal"),
};

/** 기록 한 건. 저장 파일과 결과 화면에서 같이 쓴다. */
USTRUCT(BlueprintType)
struct FFRRunRecord
{
	GENERATED_BODY()

	/** 최종 기록 = 주행 시간 + 패널티 - 보너스 (초) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	float TotalTime = 0.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	float RunTime = 0.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 FallCount = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	float PenaltyTime = 0.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 BonusCount = 0;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	float BonusTime = 0.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	FDateTime Date;
};

/** 완료한 판의 결과. */
USTRUCT(BlueprintType)
struct FFRRunResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	FFRRunRecord Record;

	/** 코스 기록 중 순위 (1부터). 저장하지 않았거나 10위 밖이면 0. */
	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 Rank = 0;

	/** 디버그 순간이동을 써서 기록에 저장하지 않은 판인지. */
	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	bool bDebugRun = false;
};
