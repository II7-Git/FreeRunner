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
/** 벽 달리기를 시작했을 때. 벽이 있는 쪽을 넘긴다. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnWallRunStartedSignature, EFRWallSide /*Side*/);
/** 벽 달리기가 어떤 이유로든 끝났을 때. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnWallRunEndedSignature, EFRWallRunEndReason /*Reason*/);
/** 슬라이딩을 시작하거나 끝냈을 때. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnSlideChangedSignature, bool /*bIsSliding*/);

/**
 * FreeRunner 이동 컴포넌트. 파쿠르 동작을 확장한다.
 * - WallRunUp(커스텀 모드): 점프로 못 넘는 벽 앞에서 점프하면(땅·공중) 벽을 일정 높이까지 타고 오르고,
 *   그 사이 손이 가장자리에 닿으면 샘플 Traversal에 넘기고 아니면 벽에서 떨어진다.
 * - WallRun(커스텀 모드): 공중에서 옆에 벽이 있고 앞으로 입력 중이면 자동으로 벽을 따라 달린다.
 *   점프하면 벽 차고 점프, 벽이 끝나거나 시간이 다 되면 떨어진다.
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

	/** MaxClimbHeight까지 끝까지 오를 때 걸리는 시간 (초, 벽에 다가가는 시간 제외). 몽타주 재생 속도를 맞추는 데 쓴다. */
	float GetFullWallRunUpDuration() const;

	/** 진행 중인 벽 차고 오르기를 끊는다 (리스폰 등). 가장자리 이벤트는 보내지 않는다. */
	void CancelWallRunUp();

	FFROnWallRunUpReachedLedgeSignature OnWallRunUpReachedLedge;
	FFROnWallRunUpStartedSignature OnWallRunUpStarted;
	FFROnWallRunUpEndedSignature OnWallRunUpEnded;

	// ---- 벽 달리기 ----

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool IsWallRunning() const { return IsInFRCustomMovementMode(EFRCustomMovementMode::WallRun); }

	/** 벽 달리기 중 벽이 있는 쪽. 벽 달리기 중이 아니면 마지막 값. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	EFRWallSide GetWallRunSide() const { return WallRunSide; }

	/** 벽 달리기 중 벽을 따라가는 수평 속도 (cm/s). 시작할 때 정해져 끝날 때까지 유지된다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	float GetWallRunSpeed() const { return WallRunSpeed; }

	/**
	 * 벽 달리기 중이면 벽 반대쪽으로 차고 점프한다. 점프 입력에서 호출한다.
	 * @return 점프했으면 true
	 */
	bool TryWallJump();

	/** 진행 중인 벽 달리기를 끊는다 (리스폰 등). */
	void CancelWallRun();

	FFROnWallRunStartedSignature OnWallRunStarted;
	FFROnWallRunEndedSignature OnWallRunEnded;

	/** 이 수평 속도 이상일 때만 붙는다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MinWallRunSpeed = 500.f;

	/** 벽 달리기 중 수평 속도 상한 (cm/s). 진입 속도를 이 범위로 맞춰 유지한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MaxWallRunSpeed = 900.f;

	/**
	 * 진행 방향과 벽면이 이루는 각도 범위 (도). 0 = 벽과 나란히.
	 * 상한은 벽 타고 오르기(정면, MinFacingDot)와 겹치지 않게 둔다. MinFacingDot 0.7 ≈ 44도.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0", ClampMax = "89"))
	float MinWallRunAngle = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0", ClampMax = "89"))
	float MaxWallRunAngle = 40.f;

	/** 캡슐 표면에서 벽까지 이 거리 안이어야 붙는다 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MaxWallRunDistance = 60.f;

	/** 이보다 빨리 떨어지는 중이면 붙지 않는다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MaxWallRunStartFallSpeed = 600.f;

	/** 발밑으로 이 거리 안에 바닥이 있으면 붙지 않는다 (cm). 점프 직후 바로 붙는 것을 막는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MinWallRunHeightAboveFloor = 50.f;

	/** 최대 벽 달리기 시간 (초). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0.05"))
	float MaxWallRunDuration = 1.f;

	/** 붙는 순간의 최소 상승 속도 (cm/s)와, 벽 달리기 중 아래로 당기는 가속도 (cm/s^2). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallRunStartUpSpeed = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallRunGravity = 500.f;

	/** 입력이 벽 반대쪽으로 이만큼(내적) 꺾이면 벽에서 떨어진다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0", ClampMax = "1"))
	float WallRunReleaseInputDot = 0.5f;

	/** 벽 차고 점프: 벽 반대쪽 속도와 위쪽 속도 (cm/s). 진행 방향 속도는 그대로 둔다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallJumpAwaySpeed = 400.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallJumpUpSpeed = 600.f;

	/** 점프 이외의 이유로 끝날 때 벽에서 밀려나는 속도 (cm/s). 바로 다시 붙지 않게 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallRunDetachSpeed = 100.f;

	/** 이 태그가 붙은 액터에는 벽 달리기로 붙지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun")
	FName NoWallRunTag = TEXT("NoWallRun");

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

	/**
	 * 점프로 넘을 수 없는 벽인지 가르는 높이 (발 기준, cm). 이 높이에서도 앞이 벽이어야 오르기를 시작한다.
	 * 이보다 낮은 벽은 샘플 Traversal이나 일반 점프가 맡는다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MinWallHeight = 200.f;

	/** 오르기 시작 위치에서 발이 올라갈 수 있는 최대 높이 (cm). 그 안에 손이 가장자리에 닿지 않으면 떨어진다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MaxClimbHeight = 250.f;

	/** 공중에서도 점프 키로 벽 오르기를 시작할 수 있는지. 착지 전 한 번만 허용한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	bool bAllowAirborneStart = true;

	/** 공중 시작을 허용하는 최대 낙하 속도 (cm/s). 이보다 빨리 떨어지는 중이면 벽에 붙지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0", EditCondition = "bAllowAirborneStart"))
	float MaxAirborneStartFallSpeed = 800.f;

	/** 이 속도 이상으로 달리고 있을 때만 시작한다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MinEntrySpeed = 400.f;

	/** 캡슐 표면에서 벽까지 이 거리 안에 있어야 시작한다 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MaxWallDistance = 150.f;

	/** 진행 방향과 벽 정면의 최소 일치도 (1 = 정면). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0", ClampMax = "1"))
	float MinFacingDot = 0.7f;

	/** 오르기 시작·끝 상승 속도 (cm/s). 오른 높이(MaxClimbHeight 대비)에 따라 선형으로 줄어든다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float RunUpStartSpeed = 650.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float RunUpEndSpeed = 250.f;

	/** 최대 오르기 시간 (초). 벽에 다가가는 시간까지 포함한 안전 장치로, 넘으면 벽에서 떨어진다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0.05"))
	float MaxRunUpDuration = 0.9f;

	/**
	 * 발에서 손 높이까지의 거리 (cm). 오르는 동안 이 높이에서 벽이 끝나면 그 위를 가장자리로 보고 샘플 잡기에 넘긴다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeReachOffset = 150.f;

	/** 가장자리를 못 잡았을 때 벽에서 밀려나는 속도 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float PushOffSpeed = 200.f;

	/** 가장자리로 인정하는 액터 종류. 마무리를 샘플 Traversal에 맡기므로 Traversal 블록이어야 한다. 아니면 떨어진다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	TSoftClassPtr<AActor> LedgeActorClass;

	virtual float GetMaxSpeed() const override;

protected:
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	/** 공중 이동 뒤 옆 벽이 있으면 벽 달리기를 시작한다. */
	virtual void PhysFalling(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

private:
	void PhysWallRunUp(float DeltaTime, int32 Iterations);
	void EndWallRunUp(bool bReachedLedge);
	/**
	 * 손 높이에서 벽이 끝났는지 보고, 끝났으면 그 위 가장자리를 찾는다.
	 * @return 아직 벽이 이어지면 Continue, 잡을 수 있는 가장자리면 Reached, 잡을 수 없으면(가장자리 없음·다른 종류) Failed
	 */
	enum class ELedgeCheck : uint8 { Continue, Reached, Failed };
	ELedgeCheck CheckWallRunUpLedge();
	bool IsWallSurface(const FHitResult& Hit) const;

	bool TryStartWallRun();
	/** 한쪽 벽을 찾는다. 성공하면 OutHit에 벽 정보를 채운다. */
	bool FindWallRunWall(const FVector& Forward, EFRWallSide Side, FHitResult& OutHit) const;
	void PhysWallRun(float DeltaTime, int32 Iterations);
	void EndWallRun(EFRWallRunEndReason Reason);
	bool WasWallRunUsed(const AActor* Wall) const;	float GetFeetZ() const;

	/** 오르는 벽의 바깥쪽 법선 (수평). */
	FVector WallRunUpNormal = FVector::ZeroVector;
	/** 벽 표면 위의 한 점. 벽까지 남은 거리를 잰다. */
	FVector WallRunUpWallPoint = FVector::ZeroVector;
	/** 벽에 닿기 전까지 벽 쪽으로 이어 가는 수평 속도 (진입 속도). */
	float WallRunUpApproachSpeed = 0.f;
	/** 오르기를 시작한 발 높이 (월드 Z). MaxClimbHeight를 잰다. */
	float WallRunUpStartFeetZ = 0.f;
	float WallRunUpElapsed = 0.f;
	/** 이번 벽 차고 오르기가 가장자리에 닿아 끝났는지. 종료 이벤트에 실어 보낸다. */
	bool bWallRunUpReachedLedge = false;

	/** 슬라이딩 중인지와 경과 시간, 다시 시작할 수 있는 월드 시각. */
	bool bIsSliding = false;
	float SlideElapsed = 0.f;
	float SlideAvailableTime = 0.f;
	/** 착지 전까지 같은 벽을 다시 오르지 않도록 기억한다. */
	TWeakObjectPtr<AActor> LastWallActor;
	/** 이번 공중 상태에서 이미 벽 오르기를 썼는지. 착지하면 풀린다. */
	bool bUsedWallRunUpInAir = false;
	/** 벽 달리기 상태: 벽 쪽, 벽 바깥 법선(수평), 벽을 따라가는 방향과 속도, 경과 시간, 끝난 이유. */
	EFRWallSide WallRunSide = EFRWallSide::Right;
	FVector WallRunNormal = FVector::ZeroVector;
	FVector WallRunDirection = FVector::ZeroVector;
	float WallRunSpeed = 0.f;
	float WallRunElapsed = 0.f;
	EFRWallRunEndReason PendingWallRunEndReason = EFRWallRunEndReason::Cancelled;
	/** 이번 공중 상태에서 이미 달린 벽들. 착지하면 비운다. 개수가 적어 선형 검색한다. */
	TArray<TWeakObjectPtr<AActor>, TInlineAllocator<4>> UsedWallRunActors;
	/** 벽 달리기 판정 트레이스 쿼리 설정. 소유 캐릭터를 무시하며, 처음 쓸 때 한 번 만든다. */
	FCollisionQueryParams WallRunQueryParams;
	bool bWallRunQueryParamsReady = false;

	/** 벽 오르기 판정 트레이스에 매번 쓰는 쿼리 설정. 소유 캐릭터를 무시한다. */
	FCollisionQueryParams WallRunUpQueryParams;
	/** LedgeActorClass를 처음 쓸 때 한 번 로드해 둔다. */
	UPROPERTY(Transient)
	TObjectPtr<UClass> CachedLedgeActorClass;
};
