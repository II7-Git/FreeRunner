// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/FRTypes.h"
#include "FRCharacterMovementComponent.generated.h"

/** 벽 차고 오르기 중 손이 가장자리 높이에 닿았을 때. 캐릭터가 샘플 Traversal(잡기·올라서기)로 넘긴다. */
DECLARE_MULTICAST_DELEGATE(FFROnWallRunUpReachedLedgeSignature);
/** 샘플 잡기가 가장자리 아래에서 끝나 보조 올라서기로 다시 올렸을 때. 박차기 몽타주 재생에 쓴다. */
DECLARE_MULTICAST_DELEGATE(FFROnLedgeRemountedSignature);
/** 벽 차고 오르기를 시작했을 때. 겉모습(몽타주) 재생에 쓴다. */
DECLARE_MULTICAST_DELEGATE(FFROnWallRunUpStartedSignature);
/** 벽 타고 오르기 중 한 번 더 박찼을 때. 겉모습(몽타주)을 다시 재생하는 데 쓴다. */
DECLARE_MULTICAST_DELEGATE(FFROnWallRunUpBoostedSignature);
/** 벽 차고 오르기가 어떤 이유로든 끝났을 때. bReachedLedge가 거짓이면 가장자리를 못 잡고 떨어진 것. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnWallRunUpEndedSignature, bool /*bReachedLedge*/);
/** 벽 달리기를 시작했을 때. 벽이 있는 쪽을 넘긴다. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnWallRunStartedSignature, EFRWallSide /*Side*/);
/** 벽 달리기가 어떤 이유로든 끝났을 때. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnWallRunEndedSignature, EFRWallRunEndReason /*Reason*/);
/** 슬라이딩을 시작하거나 끝냈을 때. */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnSlideChangedSignature, bool /*bIsSliding*/);
/** 벽 차고 점프·난간 박차기 점프처럼 이동 컴포넌트가 직접 띄우는 점프 (효과음 등 연출용). */
DECLARE_MULTICAST_DELEGATE(FFROnWallJumpedSignature);
DECLARE_MULTICAST_DELEGATE(FFROnParapetJumpedSignature);
/** 슬라이딩으로 머리 위 물체 밑을 지나고 있다 (그 물체를 넘긴다). */
DECLARE_MULTICAST_DELEGATE_OneParam(FFROnSlideUnderCoverSignature, const UPrimitiveComponent* /*Cover*/);

/**
 * FreeRunner 이동 컴포넌트. 파쿠르 동작을 확장한다.
 * - 벽 동작 진입(TryStartWallAction): 공중에서 벽에 닿거나 땅에서 벽 앞 점프 키 → 카메라가 벽을 보는 각도로 아래 둘 중 하나.
 * - WallRunUp(커스텀 모드): 벽을 일정 높이까지 타고 오르고, 그 사이 손이 가장자리에 닿으면 샘플 Traversal에 넘기고 아니면 떨어진다.
 * - WallRun(커스텀 모드): 카메라가 향한 쪽으로 벽을 따라 달린다. 점프하면 벽 차고 점프, 벽이 끝나거나 시간이 다 되면 떨어진다.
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
	 * 움직이는 바닥(엘리베이터 등) 위에 서 있는지. 애님 BP(ABP_FRRunner)가 이때 Foot Placement를 끈다:
	 * 엔진 Foot Placement는 디딘 발을 월드에 고정하고 바닥 이동을 따라가지 않아, 오르는 동안 다리가 접힌다.
	 */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement", meta = (BlueprintThreadSafe))
	bool IsOnMovingBase() const { return bOnMovingBase; }

	/** 밟은 바닥이 이 속도 (cm/s)보다 빠르게 움직이면 움직이는 바닥으로 본다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Movement", meta = (ClampMin = "0"))
	float MovingBaseSpeedThreshold = 10.f;

	/** IsOnMovingBase 값. 애님 BP의 스레드 안전 갱신에서 변수로 읽으려고 UPROPERTY로 둔다 (매 틱 이동 컴포넌트가 갱신). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "FreeRunner|Movement")
	bool bOnMovingBase = false;

	/**
	 * 벽에 닿아 있으면 벽 동작을 시작한다. 카메라가 벽을 정면에 가깝게 보면(WallClimbMaxCameraAngle 이내) 벽 타고 오르기,
	 * 옆에서 보면(WallRunMaxCameraAngle 이내) 카메라가 향한 쪽으로 벽 달리기. 땅에서는 점프 입력에서만, 공중에서는 매 프레임 불린다.
	 * @param bFromJumpInput 점프 키에서 불렸는지. 땅에서는 이때만 시작한다.
	 * @return 시작했으면 true (일반 점프를 하지 않는다)
	 */
	bool TryStartWallAction(bool bFromJumpInput);

	/** 카메라와 벽 정면 사이 각도가 이 안이면 벽 타고 오르기 (도). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallAction", meta = (ClampMin = "0", ClampMax = "180"))
	float WallClimbMaxCameraAngle = 35.f;

	/** 카메라와 벽 정면 사이 각도가 이 안이면 벽 달리기, 넘으면(벽을 등짐) 아무것도 하지 않는다 (도). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallAction", meta = (ClampMin = "0", ClampMax = "180"))
	float WallRunMaxCameraAngle = 110.f;

	/** 땅에서 점프 키로 시작할 때 캡슐 표면에서 벽까지 거리 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallAction", meta = (ClampMin = "0"))
	float GroundWallActionDistance = 60.f;

	/** 공중에서 벽에 닿았다고 보는 거리 (cm). 캡슐이 부딪힌 벽은 거리와 상관없이 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallAction", meta = (ClampMin = "0"))
	float AirWallContactDistance = 30.f;

	/** 이보다 빨리 떨어지는 중이면 벽 동작을 시작하지 않는다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallAction", meta = (ClampMin = "0"))
	float MaxWallActionFallSpeed = 1000.f;

	/** MaxClimbHeight까지 끝까지 오를 때 걸리는 시간 (초, 벽에 다가가는 시간 제외). 몽타주 재생 속도를 맞추는 데 쓴다. */
	float GetFullWallRunUpDuration() const;

	/** 진행 중인 벽 차고 오르기를 끊는다 (리스폰 등). 가장자리 이벤트는 보내지 않는다. */
	void CancelWallRunUp();

	FFROnWallRunUpReachedLedgeSignature OnWallRunUpReachedLedge;
	FFROnWallRunUpStartedSignature OnWallRunUpStarted;
	FFROnWallRunUpBoostedSignature OnWallRunUpBoosted;

	/**
	 * 벽 타고 오르기 중 점프 입력이면 한 번 더 위로 박찬다. 오르기 한 번에 1회.
	 * 상승 속도를 ClimbBoostSpeed로 다시 올리고 오를 수 있는 높이를 ClimbBoostHeight만큼 늘린다.
	 * @return 박찼으면 true
	 */
	bool TryWallClimbBoost();

	/**
	 * 벽 타고 오르기로 손이 가장자리에 닿았는데 샘플 Traversal이 올라서기를 시작하지 못했을 때(지붕 끝 얇은 난간 등) 쓰는 보조 동작.
	 * 마지막 가장자리 위로 발이 LedgeMountClearance만큼 올라가도록 위로 띄우고, 벽 안쪽(지붕 쪽)으로 민다.
	 * @return 보조 동작을 시작했으면 true (공중이 아니면 false)
	 */
	bool TryLedgeMountFallback();

	/**
	 * 샘플 잡기(Catch)가 끝났는데 발이 가장자리 아래에 남아 다시 올라선 순간 알린다(보조 올라서기와 같은 박차기 몽타주용).
	 * 프레임이 느리면(약 30fps 이하) 샘플 잡기 몽타주가 처음 몇 프레임에 캐릭터를 더 아래로 끌어내려 가장자리 아래에서 끝났다.
	 */
	FFROnLedgeRemountedSignature OnLedgeRemounted;

	/** 샘플 잡기가 끝난 뒤 발이 가장자리보다 이만큼 이상 낮으면 올라서지 못한 것으로 보고 다시 올린다 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeRemountMinShortfall = 5.f;

	/** 이보다 더 낮으면(가장자리에서 멀리 떨어짐) 다시 올리지 않는다 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeRemountMaxShortfall = 150.f;

	/** 가장자리를 잡고 이 시간 안에 샘플 잡기가 끝나야 다시 올리기를 판정한다 (초). 잡기 몽타주 길이보다 넉넉하게. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeRemountWatchTime = 3.f;

	// ---- 난간 박차기 점프 ----

	/** 샘플 Traversal(Vault 등)이 시작되기 직전 땅에서 달리던 수평 속도 (cm/s). 몽타주 루트 모션 속도 대신 발사 속도로 쓴다. */
	float GetPreTraversalGroundSpeed() const { return PreTraversalGroundSpeed; }

	/**
	 * 난간을 넘는 동작(샘플 Vault)을 끊고 난간 위에서 Direction(수평) 쪽으로 뛴다.
	 * 이동 모드를 Falling으로 바꾸고, 앞쪽은 Traversal 직전 속도(범위 제한), 위쪽은 ParapetJumpUpSpeed로 정한다.
	 * @return 뛰었으면 true
	 */
	bool LaunchParapetJump(const FVector& Direction);

	/** 난간 박차기 점프의 위쪽 속도 (cm/s). 기본 점프와 같게 둔다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0"))
	float ParapetJumpUpSpeed = 500.f;

	/** 앞쪽 속도 범위 (cm/s). Traversal 직전 속도를 이 범위로 제한한다 (달리기 600 ~ 질주 840). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0"))
	float ParapetJumpMinForwardSpeed = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0"))
	float ParapetJumpMaxForwardSpeed = 840.f;

	/** 보조 올라서기에서 발이 가장자리 위로 넘어가는 여유 높이 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeMountClearance = 30.f;

	/** 보조 올라서기에서 벽 안쪽(지붕 쪽)으로 미는 속도 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float LedgeMountForwardSpeed = 300.f;

	/** 박차기 상승 속도 (cm/s). 이후 RunUpEndSpeed까지 줄어든다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float ClimbBoostSpeed = 650.f;

	/** 박차기로 늘어나는 오르기 높이 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float ClimbBoostHeight = 150.f;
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
	 * 벽 달리기 중이면(또는 끝난 직후 WallJumpGraceTime 안이면) 벽 반대쪽으로 차고 점프한다. 점프 입력에서 호출한다.
	 * @return 점프했으면 true
	 */
	bool TryWallJump();

	/** 지금 점프를 누르면 벽 차고 점프가 나가는지 (벽 달리기 중이거나 끝난 직후). */
	bool CanWallJump() const;

	/**
	 * 점프 입력이 샘플 Traversal(허들·맨틀·오르기 판정)을 건너뛰고 바로 Jump로 가야 하는지 (2026-12-07).
	 * 벽 달리기 중·끝난 직후에는 벽 차고 점프만 나가야 하는데, 샘플 판정이 먼저 돌면 진행 방향 앞의 장애물을 잡아 올라섰다.
	 * 벽 차고 점프 직후 WallJumpTraversalBlockTime 동안도 누르고 있는 점프 키가 샘플 판정을 부르지 않게 막는다.
	 * BP_FRRunner의 IA_Jump 이벤트가 샘플 판정 전에 확인한다.
	 */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool ShouldJumpBypassSampleTraversal() const;

	/** 진행 중인 벽 달리기를 끊는다 (리스폰 등). */
	void CancelWallRun();

	/** 지금(또는 마지막) 벽 달리기 벽의 바깥 법선 (수평). 벽 차고 점프 직후에도 찬 벽의 법선이다. */
	FVector GetWallRunNormal() const { return WallRunNormal; }

	/** 직전에 오르기·벽 달리기를 한 벽 액터 (착지하면 비워짐). 벽 차고 점프 직후에도 찬 벽이다. */
	AActor* GetLastWallActor() const { return LastWallActor.Get(); }

	/** 벽 타고 오르기가 가장자리를 잡아 샘플 잡기(Catch_*)로 넘긴 뒤 그 잡기가 아직 끝나지 않았는지. */
	bool IsCatchingClimbedLedge() const { return LedgeCatchTime >= 0.f; }

	FFROnWallRunStartedSignature OnWallRunStarted;
	FFROnWallRunEndedSignature OnWallRunEnded;
	/** 벽 달리기 중 벽을 차고 뛰었다. */
	FFROnWallJumpedSignature OnWallJumped;
	/** Vault 도중 난간을 박차고 앞으로 뛰었다 (LaunchParapetJump 성공). */
	FFROnParapetJumpedSignature OnParapetJumped;

	/** 벽 달리기 최소 속도 (cm/s). 진입 속도가 이보다 느려도 이 속도로 달린다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MinWallRunSpeed = 500.f;

	/** 벽 달리기 중 수평 속도 상한 (cm/s). 진입 속도를 이 범위로 맞춰 유지한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MaxWallRunSpeed = 840.f;

	/** 벽 달리기 중 캡슐 표면에서 벽까지 이 거리를 넘으면 벽이 끝난 것으로 본다 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float MaxWallRunDistance = 60.f;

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

	/**
	 * 벽 차고 점프: 벽 반대쪽 속도와 위쪽 속도 (cm/s). 위쪽은 기본 점프(JumpZVelocity 500)와 같게 둔다.
	 * 진행 방향 속도는 벽 달리기 속도를 이어 가되, 수평 속도 합이 WallJumpMaxHorizontalSpeed를 넘지 않게 줄인다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallJumpAwaySpeed = 400.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallJumpUpSpeed = 500.f;

	/** 벽 차고 점프 직후 수평 속도 상한 (cm/s). 질주 속도와 같게 두어 연속 벽 점프로 기본 점프보다 멀리 가지 않게 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallJumpMaxHorizontalSpeed = 840.f;

	/** 벽 달리기가 (점프·착지 외의 이유로) 끝난 뒤에도 이 시간 (초) 안에 누른 점프는 벽 차고 점프로 처리한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0", ClampMax = "0.5"))
	float WallJumpGraceTime = 0.15f;

	/** 벽 차고 점프 직후 이 시간 (초) 동안은 점프 키가 샘플 Traversal을 부르지 않는다 (누르고 있는 키 포함). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0", ClampMax = "1"))
	float WallJumpTraversalBlockTime = 0.3f;

	/** 점프 이외의 이유로 끝날 때 벽에서 밀려나는 속도 (cm/s). 바로 다시 붙지 않게 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallRunDetachSpeed = 100.f;

	/** 이 태그가 붙은 액터에는 벽 동작(오르기·벽 달리기)을 하지 않는다. 생성자에서 FRTags::NoWallRun()으로 초기화한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun")
	FName NoWallRunTag;

	// ---- 공중 조향 (2026-12-01) ----
	// 일반 점프·낙하(MOVE_Falling)에서 엔진 AirControl 대신 쓴다. 수평 속도의 방향만 입력 쪽으로 틀고 빠르기는 유지해
	// 최대 비거리(질주 7m 등)가 바뀌지 않게 하고, 느릴 때만 조금 가속한다. 입력을 뒤로 꺾으면 감속만 한다.

	/** 공중 조향을 쓸지. 끄면 엔진 AirControl 동작으로 돌아간다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl")
	bool bUseAirSteering = true;

	/** 수평 진행 방향을 입력 쪽으로 트는 속도 (도/초, 입력 크기에 비례). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", EditCondition = "bUseAirSteering"))
	float AirSteerRate = 180.f;

	/** 공중에서 진행 방향을 틀 수 있는 최대 각도 (도, 공중에 뜬 순간의 방향 기준). 좌우 입력으로 옆으로 너무 멀리 가지 않게 한다 (2026-12-01). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", ClampMax = "180", EditCondition = "bUseAirSteering"))
	float AirMaxTurnAngle = 30.f;

	/** 수평 속도가 AirAccelSpeedLimit보다 느릴 때 입력 쪽으로 붙는 가속 (cm/s^2). 제자리 점프도 조금 움직일 수 있게 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", EditCondition = "bUseAirSteering"))
	float AirAccel = 1000.f;

	/** 공중 가속으로 올릴 수 있는 수평 속도 상한 (cm/s). 이보다 빠르게 뛴 점프(달리기·질주)는 가속하지 않아 최대 비거리가 그대로다. 뒤로 꺾어 멈춘 뒤에는 이 속도까지 반대로 갈 수 있다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", EditCondition = "bUseAirSteering"))
	float AirAccelSpeedLimit = 400.f;

	/** 입력이 진행 방향 뒤쪽(내적이 이 값 이하)이면 틀지 않고 감속만 한다. -0.5 = 120도 넘게 꺾음. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "-1", ClampMax = "0", EditCondition = "bUseAirSteering"))
	float AirBrakeInputDot = -0.5f;

	/** 뒤로 꺾었을 때 수평 감속 (cm/s^2). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", EditCondition = "bUseAirSteering"))
	float AirBrakeDecel = 1500.f;

	/** 공중에서 몸이 도는 속도 (도/초). 샘플 BP가 매 틱 공중 회전을 200으로 넣으므로 여기서 덮어쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", EditCondition = "bUseAirSteering"))
	float AirRotationRate = 720.f;

	/** 벽 차고 점프·난간 박차기·보조 올라서기 직후 조향을 멈추는 시간 (초). 발사 방향이 입력 때문에 바로 꺾이지 않게 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|AirControl",
		meta = (ClampMin = "0", EditCondition = "bUseAirSteering"))
	float AirSteerDelayAfterLaunch = 0.25f;

	// ---- 슬라이딩 ----

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool IsSliding() const { return bIsSliding; }

	/** 땅 위에서 충분히 빠르면 슬라이딩을 시작한다. 웅크리기 입력에서 호출한다. */
	bool TryStartSlide();

	/** 슬라이딩을 끝낸다. 웅크림 해제는 호출한 쪽이 정한다. */
	void EndSlide();

	FFROnSlideChangedSignature OnSlideChanged;

	/** 슬라이딩 중 머리 위에 무언가(덕트·물탱크 다리 사이 등)가 있는 곳을 지났다. 한 번의 슬라이딩에 한 번 (점수용). */
	FFROnSlideUnderCoverSignature OnSlideUnderCover;

	/** 슬라이딩 중 발에서 이 높이 (cm) 안에 머리 위 물체가 있으면 "밑으로 지나감"으로 본다. 서 있는 캡슐(약 180) 아래여야 한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Slide", meta = (ClampMin = "0"))
	float SlideCoverCheckHeight = 170.f;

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

	/** 오르기 시작 위치에서 발이 올라갈 수 있는 최대 높이 (cm). 그 안에 손이 가장자리에 닿지 않으면 떨어진다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float MaxClimbHeight = 250.f;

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
	virtual void BeginPlay() override;
	/** 이동 후 밟은 바닥의 이동 속도를 갱신한다 (IsOnMovingBase). */
	virtual void TickComponent(
		float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	/** 공중 이동 뒤 벽에 닿아 있으면 벽 동작을 시작한다. */
	virtual void PhysFalling(float DeltaTime, int32 Iterations) override;
	/** 공중에서 부딪힌 벽을 기억해 둔다. */
	virtual void HandleImpact(
		const FHitResult& Hit, float TimeSlice = 0.f, const FVector& MoveDelta = FVector::ZeroVector) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	/** 공중에서는 AirRotationRate로 돈다. */
	virtual FRotator GetDeltaRotation(float DeltaTime) const override;

private:
	/** 공중 조향을 이번 프레임에 쓸지 (MOVE_Falling, 루트 모션 아님, 발사 직후 대기 끝남). */
	bool ShouldUseAirSteering() const;
	/** 공중 조향으로 수평 속도를 갱신한다. CalcVelocity에서 부른다. */
	void ApplyAirSteering(float DeltaTime);
	/** 발사형 점프 직후 AirSteerDelayAfterLaunch 동안 조향을 멈춘다. */
	void SuppressAirSteering();
	/** 지금 수평 속도 방향을 공중 방향 전환의 기준으로 기억한다 (느리면 비움). */
	void RememberAirLaunchDirection();
	/** 기준 방향에서 AirMaxTurnAngle 넘게 돈 방향을 한계 각도로 되돌린다. */
	FVector ClampToAirTurnLimit(const FVector& Dir) const;
	void PhysWallRunUp(float DeltaTime, int32 Iterations);
	void EndWallRunUp(bool bReachedLedge);
	/**
	 * 손 높이에서 벽이 끝났는지 보고, 끝났으면 그 위 가장자리를 찾는다.
	 * @return 아직 벽이 이어지면 Continue, 잡을 수 있는 가장자리면 Reached, 잡을 수 없으면(가장자리 없음·다른 종류) Failed
	 */
	enum class ELedgeCheck : uint8
	{
		Continue,
		Reached,
		Failed
	};
	ELedgeCheck CheckWallRunUpLedge();
	bool IsWallSurface(const FHitResult& Hit) const;

	void EnsureWallQueryParams();
	/** 직전에 쓴 벽인지. 같은 액터이거나, 같은 면(법선·위치가 같은 평면)이면 같은 벽으로 본다 (건물 본체·캡·난간처럼 위아래로 쌓인 액터). */
	bool WasWallUsed(const FHitResult& Hit) const;
	/** 벽 동작을 시작한 벽을 기억한다. */
	void RememberWall(const FHitResult& WallHit);
	/** 맞은 액터나 컴포넌트에 NoWallRun 태그가 있는지. */
	bool IsNoWallActionHit(const FHitResult& Hit) const;
	/** 벽 동작에 쓸 수 있는 벽인지 (수직면, 제외 태그 없음, 착지 전 안 쓴 벽). */
	bool CanUseWall(const FHitResult& Hit) const;
	/** 캡슐 표면에서 벽면까지 거리 (cm). */
	float GetGapToWall(const FHitResult& Hit) const;
	/** 입력 방향과 진행 방향 좌우로 MaxGap 안의 가장 가까운 벽을 찾는다. */
	bool FindNearestWall(const FVector& Forward, const FVector& InputDir, float MaxGap, FHitResult& OutHit) const;
	/** 머리와 발 높이 모두 벽인지. 아니면 벽 달리기 각도여도 벽 동작을 하지 않는다. */
	bool HasWallRunCoverage(const FHitResult& WallHit) const;
	FVector GetCameraForward2D() const;
	/** 발밑 Distance 안에 바닥이 있는지. */
	bool IsFloorWithin(float Distance) const;
	void StartWallRunUp(const FHitResult& WallHit);
	void StartWallRun(const FHitResult& WallHit, const FVector& CameraForward);
	void PhysWallRun(float DeltaTime, int32 Iterations);
	void EndWallRun(EFRWallRunEndReason Reason);
	float GetFeetZ() const;

	/** 샘플 Traversal이 이동 모드를 Flying으로 바꾸기 직전의 수평 속도. */
	float PreTraversalGroundSpeed = 0.f;

	/** 오르는 벽의 바깥쪽 법선 (수평). */
	FVector WallRunUpNormal = FVector::ZeroVector;
	/** 벽 표면 위의 한 점. 벽까지 남은 거리를 잰다. */
	FVector WallRunUpWallPoint = FVector::ZeroVector;
	/** 벽에 닿기 전까지 벽 쪽으로 이어 가는 수평 속도 (진입 속도). */
	float WallRunUpApproachSpeed = 0.f;
	/** 오르기를 시작한 발 높이 (월드 Z). MaxClimbHeight를 잰다. */
	float WallRunUpStartFeetZ = 0.f;
	float WallRunUpElapsed = 0.f;
	/** 현재 상승 곡선(시작 높이·시작 속도·구간 높이). 박차면 현재 위치에서 새 곡선을 시작한다. */
	float WallRunUpProfileStartZ = 0.f;
	float WallRunUpProfileStartSpeed = 0.f;
	float WallRunUpProfileHeight = 0.f;
	/** 이번 오르기에서 박차기를 썼는지. */
	bool bWallClimbBoostUsed = false;
	/** 마지막으로 닿은 가장자리 윗면 위치와 그 벽의 바깥 법선. 보조 올라서기에 쓴다. */
	FVector LastLedgeTop = FVector::ZeroVector;
	FVector LastLedgeWallNormal = FVector::ZeroVector;
	/** 이번 벽 차고 오르기가 가장자리에 닿아 끝났는지. 종료 이벤트에 실어 보낸다. */
	bool bWallRunUpReachedLedge = false;
	/** 가장자리를 잡은 시각 (게임 시간). 샘플 잡기가 끝날 때 다시 올리기를 판정하는 기한. 음수면 지켜보지 않음. */
	float LedgeCatchTime = -1.f;
	/** 샘플 잡기가 가장자리 아래에서 끝났다: 다음 PhysFalling에서 다시 올린다. */
	bool bLedgeRemountPending = false;

	/** 샘플 잡기가 끝난 뒤 발이 가장자리 아래에 남았으면 보조 올라서기로 다시 올린다. @return 올렸으면 true */
	bool TryLedgeRemount();
	/** 발이 마지막으로 잡은 가장자리보다 조금 아래이고 그 벽에 붙어 있는지. */
	bool IsBelowCaughtLedge() const;

	/** 슬라이딩 중인지와 경과 시간, 다시 시작할 수 있는 월드 시각. */
	bool bIsSliding = false;
	/** 이번 슬라이딩에서 머리 위 물체를 이미 찾았다 (찾으면 더 트레이스하지 않는다). */
	bool bSlideCoverFound = false;
	/** 머리 위 물체 확인 (슬라이딩 중 한 프레임에 선 트레이스 한 번). */
	void CheckSlideCover();
	float SlideElapsed = 0.f;
	float SlideAvailableTime = 0.f;
	/** 벽 달리기 상태: 벽 쪽, 벽 바깥 법선(수평), 벽을 따라가는 방향과 속도, 경과 시간, 끝난 이유. */
	EFRWallSide WallRunSide = EFRWallSide::Right;
	FVector WallRunNormal = FVector::ZeroVector;
	FVector WallRunDirection = FVector::ZeroVector;
	float WallRunSpeed = 0.f;
	float WallRunElapsed = 0.f;
	EFRWallRunEndReason PendingWallRunEndReason = EFRWallRunEndReason::Cancelled;
	/** 벽 달리기가 점프·착지·취소 외의 이유로 끝난 월드 시각. 늦은 벽 차고 점프에 쓴다. 공중이 아니게 되면 -1. */
	float WallRunEndTime = -1.f;
	/** 마지막 벽 차고 점프의 월드 시각. */
	float LastWallJumpTime = -1.f;
	/** 직전에 오르기·벽 달리기를 한 벽. 같은 벽에 곧바로 다시 붙지 않게 하고, 다른 벽을 거치면 다시 붙을 수 있다. 착지하면 비운다. */
	TWeakObjectPtr<AActor> LastWallActor;
	/** 직전 벽의 바깥 법선(수평)과 면 위의 한 점. 같은 면에 쌓인 다른 액터도 같은 벽으로 보는 데 쓴다. */
	FVector LastWallNormal = FVector::ZeroVector;
	FVector LastWallPoint = FVector::ZeroVector;
	bool bHasLastWall = false;
	/** 벽 판정 트레이스 쿼리 설정. 소유 캐릭터를 무시하며, 처음 쓸 때 한 번 만든다. */
	FCollisionQueryParams WallQueryParams;
	bool bWallQueryParamsReady = false;
	/** PhysFalling 시작 시점의 입력 가속 (AirControl로 줄기 전). 공중 조향이 입력 방향·크기로 쓴다. */
	FVector AirInputAcceleration = FVector::ZeroVector;
	/** 이 월드 시각까지 공중 조향을 멈춘다 (발사형 점프 직후). */
	float AirSteerResumeTime = 0.f;
	/**
	 * 벽 차고 점프 비행 중에는 조향하지 않는다 (착지·다음 벽 동작에서 풀림). 앞 입력을 유지하면 조향이 벽 반대 방향 속도를
	 * 앞쪽으로 꺾어 마주 보는 벽(3.5m)에 닿지 못하므로, 기존 비행 궤적을 그대로 둔다.
	 */
	bool bAirSteerBlockedUntilLanded = false;
	/** 공중에 뜬 순간(또는 처음 움직이기 시작한 순간)의 수평 진행 방향. AirMaxTurnAngle의 기준. 멈추면 비운다. */
	FVector AirLaunchDirection = FVector::ZeroVector;
	bool bHasAirLaunchDirection = false;
	/** 이번 공중 이동에서 캡슐이 부딪힌 벽. PhysFalling 끝에서 쓰고 지운다. */
	FHitResult PendingWallImpact;
	bool bHasPendingWallImpact = false;
	/** LedgeActorClass를 BeginPlay에서 미리 로드해 둔다. */
	UPROPERTY(Transient)
	TObjectPtr<UClass> CachedLedgeActorClass;
	/** EditDefaultsOnly 각도 설정의 삼각함수 캐시 (BeginPlay에서 계산, Hot Path의 Acos/Sin/Cos 제거). */
	float CosWallClimbMaxCameraAngle = 0.f;
	float CosWallRunMaxCameraAngle = 0.f;
	float CosAirMaxTurnAngle = 0.f;

	/** 밟은 바닥의 이동 속도 (cm/s). 바닥이 바뀐 프레임에는 0. */
	float MovingBaseSpeed = 0.f;
	/** 직전 프레임에 밟은 바닥과 그 위치. 바닥이 움직인 거리를 재는 데 쓴다. */
	TWeakObjectPtr<const UPrimitiveComponent> LastMovementBase;
	FVector LastMovementBaseLocation = FVector::ZeroVector;
	float SinAirMaxTurnAngle = 0.f;
};
