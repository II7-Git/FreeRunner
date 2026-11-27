// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/FRTypes.h"
#include "FRCharacterMovementComponent.generated.h"

/** 벽 차고 오르기 중 손이 가장자리 높이에 닿았을 때. 캐릭터가 샘플 Traversal(잡기·올라서기)로 넘긴다. */
DECLARE_MULTICAST_DELEGATE(FFROnWallRunUpReachedLedgeSignature);
/** 벽 차고 오르기를 시작했을 때. 겉모습(몽타주) 재생에 쓴다. */
DECLARE_MULTICAST_DELEGATE(FFROnWallRunUpStartedSignature);
/** 벽 차고 오르기가 어떤 이유로든 끝났을 때. bReachedLedge가 거짓이면 가장자리를 못 잡고 떨어진 것. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnWallRunUpEndedSignature, bool /*bReachedLedge*/);
/** 슬라이딩을 시작하거나 끝냈을 때. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnSlideChangedSignature, bool /*bIsSliding*/);

/**
 * FreeRunner 이동 컴포넌트. 파쿠르 동작을 확장한다.
 * - WallRunUp(커스텀 모드): 달리다 2~3.5m 벽 앞에서 점프하면 벽을 차고 올라가, 손이 가장자리에 닿으면 샘플 Traversal에 넘긴다.
 * - 슬라이딩(Walking + 상태 값): 달리다 웅크리면 미끄러진다. 바닥 추적·경사·가장자리 처리는 엔진 Walking을 그대로 쓰고
 *   속도 계산(CalcVelocity)만 바꾼다.
 */
UCLASS(ClassGroup = (FreeRunner), meta = (BlueprintSpawnableComponent))
class FREERUNNER_API UFRCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UFRCharacterMovementComponent();

	/** 현재 FreeRunner 커스텀 이동 모드. 커스텀 모드가 아니면 None. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	EFRCustomMovementMode GetFRCustomMovementMode() const;

	/** 지정한 FreeRunner 커스텀 이동 모드인지 확인한다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool IsInFRCustomMovementMode(EFRCustomMovementMode Mode) const;

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool IsWallRunningUp() const { return IsInFRCustomMovementMode(EFRCustomMovementMode::WallRunUp); }

	/**
	 * 앞에 오를 수 있는 벽이 있으면 벽 차고 오르기를 시작한다. 점프 입력에서 호출한다.
	 * @return 시작했으면 true (일반 점프를 하지 않는다)
	 */
	bool TryStartWallRunUp();

	/** 진행 중인 벽 차고 오르기를 끊는다 (리스폰 등). 가장자리 이벤트는 보내지 않는다. */
	void CancelWallRunUp();

	FFROnWallRunUpReachedLedgeSignature OnWallRunUpReachedLedge;
	FFROnWallRunUpStartedSignature OnWallRunUpStarted;
	FFROnWallRunUpEndedSignature OnWallRunUpEnded;

	// ---- 슬라이딩 ----

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool IsSliding() const { return bIsSliding; }

	/** 땅 위에서 충분히 빠르면 슬라이딩을 시작한다. 웅크리기 입력에서 호출한다. */
	bool TryStartSlide();

	/** 슬라이딩을 끝낸다. 웅크림 해제는 호출한 쪽이 정한다. */
	void EndSlide();

	FFROnSlideChangedSignature OnSlideChanged;

	/** 이 속도 이상으로 달릴 때만 슬라이딩을 시작한다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float MinSlideStartSpeed = 380.f;

	/** 이 속도 이하로 느려지면 슬라이딩이 끝난다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float SlideEndSpeed = 200.f;

	/** 시작 직후 짧게 밀어 주는 목표 속도와 시간, 가속도. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float InitialBoostSpeed = 800.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float InitialBoostTime = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float InitialBoostAcceleration = 2000.f;

	/** 평지(완만한 경사 포함)에서 향하는 속도와 감속도. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float FlatGroundSpeed = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float FlatGroundDeceleration = 500.f;

	/** 내리막 경사 구간 (도). 이 사이에서 목표 속도가 ShallowSlopeSpeed~SteepSlopeSpeed로 바뀐다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0", ClampMax = "89"))
	float ShallowSlopeAngle = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0", ClampMax = "89"))
	float SteepSlopeAngle = 40.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float ShallowSlopeSpeed = 500.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float SteepSlopeSpeed = 800.f;

	/** 내리막에서 목표 속도까지 빨라지는 가속도. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float SlopeAcceleration = 300.f;

	/** 입력 방향으로 미끄러지는 방향을 돌리는 속도 (도/초). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float SlideSteerRate = 60.f;

	/** 슬라이딩이 끝난 뒤 다시 시작할 수 없는 시간 (초). 연타 방지. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float SlideCooldown = 0.2f;

	/** 오를 수 있는 벽 높이 하한 (발 기준, cm). 이보다 낮은 벽은 샘플 Traversal이 맡는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MinWallHeight = 200.f;

	/** 오를 수 있는 벽 높이 상한 (발 기준, cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MaxWallHeight = 350.f;

	/** 이 속도 이상으로 달리고 있을 때만 시작한다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MinEntrySpeed = 400.f;

	/** 캡슐 표면에서 벽까지 이 거리 안에 있어야 시작한다 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MaxWallDistance = 150.f;

	/** 진행 방향과 벽 정면의 최소 일치도 (1 = 정면). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0", ClampMax = "1"))
	float MinFacingDot = 0.7f;

	/** 오르기 시작·끝 상승 속도 (cm/s). 시간에 따라 선형으로 줄어든다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float RunUpStartSpeed = 650.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float RunUpEndSpeed = 250.f;

	/** 최대 오르기 시간 (초). 이 안에 가장자리에 닿지 못하면 벽에서 떨어진다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0.05"))
	float MaxRunUpDuration = 0.6f;

	/** 발에서 손이 가장자리를 잡을 수 있는 높이까지의 거리 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeReachOffset = 130.f;

	/** 가장자리를 못 잡았을 때 벽에서 밀려나는 속도 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float PushOffSpeed = 200.f;

	/** 가장자리로 인정하는 액터 종류. 마무리를 샘플 Traversal에 맡기므로 Traversal 블록이어야 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	TSoftClassPtr<AActor> LedgeActorClass;

	virtual float GetMaxSpeed() const override;

protected:
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

private:
	void PhysWallRunUp(float DeltaTime, int32 Iterations);
	void EndWallRunUp(bool bReachedLedge);
	float GetFeetZ() const;

	/** 오르는 벽의 바깥쪽 법선 (수평). */
	FVector WallRunUpNormal = FVector::ZeroVector;
	/** 벽 표면 위의 한 점. 벽까지 남은 거리를 잰다. */
	FVector WallRunUpWallPoint = FVector::ZeroVector;
	/** 벽에 닿기 전까지 벽 쪽으로 이어 가는 수평 속도 (진입 속도). */
	float WallRunUpApproachSpeed = 0.f;
	/** 잡을 가장자리 높이 (월드 Z). */
	float WallRunUpLedgeZ = 0.f;
	float WallRunUpElapsed = 0.f;
	/** 이번 벽 차고 오르기가 가장자리에 닿아 끝났는지. 종료 이벤트에 실어 보낸다. */
	bool bWallRunUpReachedLedge = false;

	/** 슬라이딩 중인지와 경과 시간, 다시 시작할 수 있는 월드 시각. */
	bool bIsSliding = false;
	float SlideElapsed = 0.f;
	float SlideAvailableTime = 0.f;
	/** 착지 전까지 같은 벽을 다시 오르지 않도록 기억한다. */
	TWeakObjectPtr<AActor> LastWallActor;
	/** LedgeActorClass를 처음 쓸 때 한 번 로드해 둔다. */
	UPROPERTY(Transient)
	TObjectPtr<UClass> CachedLedgeActorClass;
};
