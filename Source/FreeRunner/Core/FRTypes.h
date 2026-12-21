// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "FRTypes.generated.h"

/** 모듈 전체에서 공유하는 액터·컴포넌트 태그. 문자열 중복을 막기 위해 한곳에 둔다. */
namespace FRTags
{
	/** 이 태그가 붙은 액터에는 벽 동작(벽 타고 오르기·벽 달리기)을 하지 않는다. */
	inline const FName& NoWallRun()
	{
		static const FName Tag(TEXT("NoWallRun"));
		return Tag;
	}

	/** 배경 건물 표시. PCG가 만든 메시 컴포넌트나 그 액터에 붙인다. */
	inline const FName& Background()
	{
		static const FName Tag(TEXT("FRBackground"));
		return Tag;
	}
}

/**
 * FreeRunner 커스텀 이동 모드. CMC의 MOVE_Custom과 함께 CustomMovementMode 값으로 쓴다.
 * 새 파쿠르 동작(슬라이딩, 벽 달리기 등)은 단계별로 여기에 추가한다.
 */
UENUM(BlueprintType)
enum class EFRCustomMovementMode : uint8
{
	None UMETA(DisplayName = "None"),
	Slide UMETA(DisplayName = "Slide"),
	/** 벽을 차고 위로 올라가 가장자리를 잡으러 가는 짧은 구간. */
	WallRunUp UMETA(DisplayName = "Wall Run Up"),
	/** 공중에서 옆 벽을 따라 달린다. */
	WallRun UMETA(DisplayName = "Wall Run"),
};

/** 벽 달리기 중 벽이 캐릭터의 어느 쪽에 있는지. */
UENUM(BlueprintType)
enum class EFRWallSide : uint8
{
	Left UMETA(DisplayName = "Left"),
	Right UMETA(DisplayName = "Right"),
};

/** 벽 달리기가 끝난 이유. 겉모습(몽타주 정리)과 로그에 쓴다. */
UENUM(BlueprintType)
enum class EFRWallRunEndReason : uint8
{
	/** 벽이 끝났거나 벽이 크게 꺾였다. */
	WallEnded UMETA(DisplayName = "Wall Ended"),
	/** 최대 시간을 다 썼다. */
	Timeout UMETA(DisplayName = "Timeout"),
	/** 벽 차고 점프로 떨어졌다. */
	Jumped UMETA(DisplayName = "Jumped"),
	/** 바닥에 닿았다. */
	Landed UMETA(DisplayName = "Landed"),
	/** 앞이 막혔거나 천장에 닿았다. */
	Blocked UMETA(DisplayName = "Blocked"),
	/** 입력을 벽 반대쪽으로 꺾어 스스로 떨어졌다. */
	Released UMETA(DisplayName = "Released"),
	/** 리스폰 등 외부에서 끊었다. */
	Cancelled UMETA(DisplayName = "Cancelled"),
};

/** 한 판(런)의 진행 상태. */
UENUM(BlueprintType)
enum class EFRRunState : uint8
{
	/** 출발 옥상에서 대기 중. 출발 영역을 벗어나면 Running이 된다. */
	Ready UMETA(DisplayName = "Ready"),
	Running UMETA(DisplayName = "Running"),
	/** 도착 옥상에 섰다. 재시작 전까지 낙하·획득을 무시한다. */
	Finished UMETA(DisplayName = "Finished"),
};

/** 게임 시작·엔딩 연출 단계 (UFRPresentationSubsystem). None이면 연출 중이 아니다. */
UENUM(BlueprintType)
enum class EFRPresentationPhase : uint8
{
	None UMETA(DisplayName = "None"),
	/** 타이틀 원경에서 출발 옥상의 시작 숏으로 날아온다. 캐릭터는 숨겨져 있다. */
	IntroFlight UMETA(DisplayName = "Intro Flight"),
	/** 캐릭터가 카메라 뒤에서 걸어 들어오며 팔을 푼다. */
	IntroWalkIn UMETA(DisplayName = "Intro Walk In"),
	/** 게임 카메라로 넘어간다. 끝나면 입력이 켜진다. */
	IntroHandoff UMETA(DisplayName = "Intro Handoff"),
	/** 기둥에 닿았다: 가운데로 걸어가며 카메라가 정면으로 돈다. */
	OutroFront UMETA(DisplayName = "Outro Front"),
	/** 같은 방향으로 돌며 멀어져 지나온 코스를 보여 준다. */
	OutroPullBack UMETA(DisplayName = "Outro Pull Back"),
	/** 원경에서 천천히 돌며 기록 창을 띄운다. */
	OutroHold UMETA(DisplayName = "Outro Hold"),
};

/** 코스 건물 컨셉 (기획서 3-2). 옥상 오브젝트 구성의 기준. */
UENUM(BlueprintType)
enum class EFRBuildingConcept : uint8
{
	Brownstone UMETA(DisplayName = "Brownstone"),
	PrewarApartment UMETA(DisplayName = "Prewar Apartment"),
	Office UMETA(DisplayName = "Office"),
	Factory UMETA(DisplayName = "Factory / Warehouse"),
	Construction UMETA(DisplayName = "Construction Site"),
	Tower UMETA(DisplayName = "Tower / Hotel"),
};

/** 옥상 오브젝트 종류 (기획서 3-3). 종류마다 동작이 확실히 나오는 기본 치수가 정해져 있다. */
UENUM(BlueprintType)
enum class EFRRooftopPropType : uint8
{
	/** 박스 하나를 크기·성질을 직접 정해 만든다. */
	Custom UMETA(DisplayName = "Custom"),
	/** 실외기 200x120x130 - 맨틀 */
	ACUnit UMETA(DisplayName = "AC Unit (Mantle)"),
	/** 자재 더미 200x150x120 - 맨틀 */
	MaterialPile UMETA(DisplayName = "Material Pile (Mantle)"),
	/** 낮은 담장 300x20x100 - 허들 */
	LowWall UMETA(DisplayName = "Low Wall (Hurdle)"),
	/** 옥상 평상 200x50x75 - 허들 */
	RoofBench UMETA(DisplayName = "Roof Bench (Hurdle)"),
	/** 계단실 400x300x350 - 벽 타고 오르기 */
	Stairhouse UMETA(DisplayName = "Stairhouse (Wall Climb)"),
	/** 기계실 600x400x450 - 오르기 + 박차기 */
	MachineRoom UMETA(DisplayName = "Machine Room (Climb + Boost)"),
	/** 비계 한 층 300x150x200 - 샘플 높은 벽 오르기 */
	ScaffoldTier UMETA(DisplayName = "Scaffold Tier (High Climb)"),
	/** 굴뚝 80x80x180 - 피해 가기 (벽 동작 없음) */
	Chimney UMETA(DisplayName = "Chimney (Avoid)"),
	/** 합판 가벽 800x20x350 - 벽 달리기 */
	PlywoodWall UMETA(DisplayName = "Plywood Wall (Wall Run)"),
	/** 덕트 400x80, 아래 틈 140 - 슬라이딩 통과 */
	Duct UMETA(DisplayName = "Duct (Slide Under)"),
	/** 물탱크 300x300x400, 다리 사이 140 - 슬라이딩 통과 */
	WaterTank UMETA(DisplayName = "Water Tank (Slide Under)"),
	/** 광고판 프레임 1000x20x400 패널 - 벽 달리기 */
	BillboardFrame UMETA(DisplayName = "Billboard Frame (Wall Run)"),

	// 꾸밈 오브젝트 (2026-12-01). 옥상을 채우는 용도이며 벽 동작은 막는다. 기존 값 뒤에 붙여 저장된 레벨의 값이 바뀌지 않게 한다.

	/** 화분 60x60x60 - 꾸밈 */
	Planter UMETA(DisplayName = "Planter (Decor)"),
	/** 화분대 200x50x75 - 허들 */
	PlanterBox UMETA(DisplayName = "Planter Box (Hurdle)"),
	/** 천창 150x100x40 - 밟고 지나감 */
	Skylight UMETA(DisplayName = "Skylight (Step Over)"),
	/** 옥상 출입 해치 100x100x60 - 꾸밈 */
	RoofHatch UMETA(DisplayName = "Roof Hatch (Decor)"),
	/** 배기 파이프 30x30x120 - 꾸밈 */
	VentPipe UMETA(DisplayName = "Vent Pipe (Decor)"),
	/** 빨랫줄 기둥 한 쌍 (기둥 10x10x200, 400 간격) - 꾸밈. 줄은 충돌 때문에 만들지 않는다. */
	ClotheslinePosts UMETA(DisplayName = "Clothesline Posts (Decor)"),
	/** 배기팬 100x100x80 - 꾸밈 */
	ExhaustFan UMETA(DisplayName = "Exhaust Fan (Decor)"),
	/**
	 * 판자 경사로 - 높이가 다른 옥상·발판 사이를 달려서 오르내린다.
	 * SizeOverride X = 수평 거리, Y = 폭, Z = 오르는 높이. 기울기는 자동으로 계산한다 (기본 600x200x300).
	 */
	Ramp UMETA(DisplayName = "Ramp Plank (Up/Down)"),
};

/** 옥상 영역의 역할. */
UENUM(BlueprintType)
enum class EFRRooftopRole : uint8
{
	Normal UMETA(DisplayName = "Normal"),
	Start UMETA(DisplayName = "Start"),
	Goal UMETA(DisplayName = "Goal"),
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

	/** 최종 점수 = 시간 점수 + 파쿠르 점수 (2026-12-21). 순위 기준. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 TotalScore = 0;

	/** 최종 기록(TotalTime)을 점수로 바꾼 값. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 TimeScore = 0;

	/** 파쿠르 동작으로 얻은 점수 (콤보 배율 포함). */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 ActionScore = 0;

	/** 점수를 받은 파쿠르 동작 수. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 ActionCount = 0;

	/** 점수가 생기기 전(2026-12-21 이전)에 저장된 기록인지. 이 판은 파쿠르 점수를 몰라 시간 점수만 있다. */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	bool bScored = false;
};

/** 점수를 주는 파쿠르 동작 (2026-12-21). 값을 기록하지 않으므로 순서는 바꿔도 된다. */
UENUM(BlueprintType)
enum class EFRParkourAction : uint8
{
	Hurdle UMETA(DisplayName = "Hurdle"),
	Vault UMETA(DisplayName = "Vault"),
	Mantle UMETA(DisplayName = "Mantle"),
	/** 공중·벽 오르기 끝에 가장자리를 잡고 올라섬 (샘플 Catch 몽타주). */
	LedgeGrab UMETA(DisplayName = "Ledge Grab"),
	/** 벽 오르기 중 박차기. */
	ClimbBoost UMETA(DisplayName = "Climb Boost"),
	WallRun UMETA(DisplayName = "Wall Run"),
	WallJump UMETA(DisplayName = "Wall Jump"),
	/** 머리 위에 무언가 있는 곳을 슬라이딩으로 지나감. */
	Slide UMETA(DisplayName = "Slide"),
	ParapetJump UMETA(DisplayName = "Parapet Jump"),
	Count UMETA(Hidden),
};

/** 파쿠르 점수 한 번 (UFRRunSubsystem::OnScoreAdded). */
USTRUCT(BlueprintType)
struct FFRScoreEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	EFRParkourAction Action = EFRParkourAction::Hurdle;

	/** 이번에 더한 점수 (배율 적용 후). */
	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 Points = 0;

	/** 이번 동작에 적용한 콤보 배율. */
	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	float Multiplier = 1.f;

	/** 이번 판 파쿠르 점수 합계. */
	UPROPERTY(BlueprintReadOnly, Category = "FreeRunner|Run")
	int32 ActionScore = 0;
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
