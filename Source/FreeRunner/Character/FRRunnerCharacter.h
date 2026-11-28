// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/FRTypes.h"
#include "FRRunnerCharacter.generated.h"

class UFRCharacterMovementComponent;
class UPostProcessComponent;

/**
 * FreeRunner 플레이어 캐릭터의 C++ 기반 클래스.
 * GASP의 SandboxCharacter_CMC 복제본(BP_FRRunner)이 이 클래스를 부모로 쓴다.
 * 이동 컴포넌트를 UFRCharacterMovementComponent로 교체하고, 게임 루프(착지·낙하·리스폰)를 UFRRunSubsystem에 연결한다.
 * 입력·속도 계산 등 샘플 로직은 BP에 그대로 두고, 새 기능만 C++로 추가한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRRunnerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFRRunnerCharacter(const FObjectInitializer& ObjectInitializer);

	/** FreeRunner 이동 컴포넌트. 생성자에서 교체하므로 항상 유효하다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Character")
	UFRCharacterMovementComponent* GetFRMovementComponent() const;

	/**
	 * 진행 중인 파쿠르 동작(몽타주)과 이동 상태를 끊고 지정한 위치·방향으로 옮긴다.
	 * @param FeetTransform 캐릭터 발이 놓일 위치와 바라볼 방향 (Yaw만 쓴다)
	 */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Character")
	void ResetForRespawn(const FTransform& FeetTransform);

	/**
	 * 낙하 탈락 연출: 진행 중인 동작을 끊고 몸을 랙돌로 바꾼 뒤, 카메라가 몸을 따라가도록 캡슐을 골반 위치로 옮기고 화면을 바랜다.
	 * UFRRunSubsystem이 낙하를 처리할 때 부른다. 이미 랙돌이면 아무것도 하지 않는다.
	 */
	void EnterFallRagdoll();

	/** 랙돌을 끝내고 메시·캡슐 충돌·입력·화면 효과를 원래대로 돌린다. ResetForRespawn이 먼저 부른다. */
	void ExitFallRagdoll();

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Character")
	bool IsInFallRagdoll() const { return bInFallRagdoll; }

	virtual void Tick(float DeltaSeconds) override;

	/** 월드 KillZ 아래로 떨어지면 액터를 지우는 대신 낙하로 처리해 리스폰한다. */
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;

	/**
	 * 샘플 BP는 Traversal이 안 될 때만 Jump를 부른다 (공중에서 누른 경우 포함).
	 * 그때 앞에 점프로 못 넘는 벽이 있으면 일반 점프 대신 벽 타고 오르기를 시작한다.
	 * 벽 달리기 중이면 벽 차고 점프, 벽 타고 오르기 중이면 한 번 더 위로 박찬다.
	 */
	virtual void Jump() override;

	/** 샘플 BP의 웅크리기 키(토글)에서 불린다. 달리는 중이면 웅크리면서 슬라이딩을 시작한다. */
	virtual void Crouch(bool bClientSimulation = false) override;

	/** 웅크리기를 풀면 슬라이딩도 끝낸다. */
	virtual void UnCrouch(bool bClientSimulation = false) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	/**
	 * 샘플 Traversal(AC_TraversalLogic의 TryTraversalAction)을 한 번 시도한다. BP_FRRunner가 구현한다.
	 * 벽 차고 오르기로 손이 가장자리에 닿았을 때 잡기·올라서기 동작으로 넘기는 데 쓴다.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "FreeRunner|Character")
	void RequestSampleTraversal();

	/**
	 * 벽 차고 오르기 동안 재생할 겉모습 몽타주. 이동은 이동 컴포넌트가 맡으므로 루트 모션은 쓰지 않는다.
	 * 비어 있으면 샘플 점프·공중 자세로 보인다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	TObjectPtr<UAnimMontage> WallRunUpMontage;

	/** 벽 차고 오르기 몽타주 재생 속도. bMatchMontageToClimbTime이 켜져 있으면 쓰지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0.1", EditCondition = "!bMatchMontageToClimbTime"))
	float WallRunUpMontagePlayRate = 1.f;

	/** 켜면 몽타주가 최대 높이까지 오르는 시간에 맞춰 끝나도록 재생 속도를 정한다. 오르기 높이·속도를 바꿔도 동작이 맞는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	bool bMatchMontageToClimbTime = true;

	/** 재생 속도를 자동으로 맞출 때의 범위. 너무 빠르거나 느린 동작을 막는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0.1", EditCondition = "bMatchMontageToClimbTime"))
	FFloatInterval MatchedMontagePlayRateRange = FFloatInterval(0.7f, 1.8f);

	/** 가장자리를 못 잡고 떨어질 때 몽타주를 끄는 블렌드 시간 (초). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0"))
	float WallRunUpMontageBlendOut = 0.2f;

	/**
	 * 벽 타고 오르기 중 박차기(한 번 더 점프)할 때 재생할 몽타주. 비어 있으면 오르기 몽타주를 처음부터 다시 재생한다.
	 * 이동은 이동 컴포넌트가 맡으므로 제자리 동작이어야 한다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	TObjectPtr<UAnimMontage> WallClimbBoostMontage;

	/** 박차기 몽타주 재생 속도. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp", meta = (ClampMin = "0.1"))
	float WallClimbBoostMontagePlayRate = 1.f;

	/** 벽 달리기 중 재생할 몽타주. 벽이 왼쪽에 있을 때 / 오른쪽에 있을 때. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun")
	TObjectPtr<UAnimMontage> WallRunLeftMontage;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun")
	TObjectPtr<UAnimMontage> WallRunRightMontage;

	/** 켜면 몽타주의 첫 구간을 벽 달리기가 끝날 때까지 반복한다. 한 걸음 주기짜리 반복 몽타주에 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun")
	bool bLoopWallRunMontage = false;

	/** 고정 재생 속도. WallRunAnimReferenceSpeed가 0일 때만 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0.1"))
	float WallRunMontagePlayRate = 1.f;

	/**
	 * 몽타주를 1배속으로 재생할 때 디딤 발이 몸에 대해 뒤로 가는 속도 (cm/s). 0이면 고정 재생 속도를 쓴다.
	 * 재생 속도 = 벽 달리기 속도 / 이 값. 발이 벽에서 미끄러지지 않게 걸음 속도를 이동 속도에 맞춘다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallRunAnimReferenceSpeed = 0.f;

	/** 속도 맞춤 재생 속도의 범위. 너무 빠른 발놀림을 막는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0.1"))
	FFloatInterval WallRunPlayRateRange = FFloatInterval(1.f, 3.f);

	/** 벽 달리기가 끝날 때 몽타주를 끄는 블렌드 시간 (초). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRun", meta = (ClampMin = "0"))
	float WallRunMontageBlendOut = 0.2f;

	/** 낙하 연출 화면 효과(회색·비네트). 평소에는 가중치 0이다. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FreeRunner|Fall")
	TObjectPtr<UPostProcessComponent> FallPostProcess;

	/** 낙하 연출 화면 효과가 다 걸리기까지의 실제 시간 (초). 슬로우 모션과 상관없이 실제 시간으로 잰다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Fall", meta = (ClampMin = "0.01"))
	float FallScreenFadeInSeconds = 0.4f;

	/** 낙하 연출 중 채도 (0 = 흑백, 1 = 원래 색). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Fall", meta = (ClampMin = "0", ClampMax = "1"))
	float FallScreenSaturation = 0.1f;

	/** 낙하 연출 중 비네트 세기. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Fall", meta = (ClampMin = "0"))
	float FallScreenVignette = 0.8f;

	/** 랙돌 동안 메시가 쓸 충돌 프로필. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Fall")
	FName FallRagdollCollisionProfile = TEXT("Ragdoll");

	/** 랙돌 동안 캡슐(과 카메라)이 따라갈 본. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Fall")
	FName FallFollowBone = TEXT("pelvis");

private:
	void HandleWallRunStarted(EFRWallSide Side);
	void HandleWallRunEnded(EFRWallRunEndReason Reason);
	void HandleWallRunUpReachedLedge();
	void HandleWallRunUpStarted();
	void HandleWallRunUpEnded(bool bReachedLedge);
	void HandleWallRunUpBoosted();

	FDelegateHandle WallRunUpLedgeHandle;
	FDelegateHandle WallRunUpStartedHandle;
	FDelegateHandle WallRunUpEndedHandle;
	FDelegateHandle WallRunUpBoostedHandle;
	FDelegateHandle WallRunStartedHandle;
	FDelegateHandle WallRunEndedHandle;
	/** 샘플 올라서기가 시작됐는지 확인하는 타이머. */
	FTimerHandle LedgeMountCheckTimer;
	void CheckSampleLedgeMount();

	/** 랙돌 상태와, 끝낼 때 되돌릴 원래 값들. */
	bool bInFallRagdoll = false;
	float FallScreenWeight = 0.f;
	FTransform SavedMeshRelativeTransform;
	FName SavedMeshCollisionProfile;
	ECollisionEnabled::Type SavedCapsuleCollision = ECollisionEnabled::QueryAndPhysics;
};
