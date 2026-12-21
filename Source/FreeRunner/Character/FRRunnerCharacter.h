// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/FRTypes.h"
#include "FRRunnerCharacter.generated.h"

class UFRCharacterMovementComponent;
class UFRMovementFeedbackComponent;
class UFRMovementFXComponent;
class UFRRunSubsystem;
class UPostProcessComponent;
class UInputAction;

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

	UFRMovementFeedbackComponent* GetMovementFeedback() const { return MovementFeedback; }
	UFRMovementFXComponent* GetMovementFX() const { return MovementFX; }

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

	/** 늦은 점프 허용: 걸어서 땅을 벗어난 직후 CoyoteTime 안이면 공중에서도 첫 점프를 땅에서처럼 뛴다. */
	virtual bool CanJumpWhileFalling() const override;

	/**
	 * 엔진이 점프 입력을 처리한다. 실제로 뛰기 시작한 순간(뛰지 않던 상태 → 뜀)에만 점프 효과음을 낸다.
	 * OnJumped는 BP_FRRunner가 샘플 폴리용으로 재정의해 C++ 구현이 불리지 않으므로 여기서 잡는다.
	 */
	virtual void CheckJumpInput(float DeltaTime) override;

	/** 샘플 BP의 웅크리기 키(토글)에서 불린다. 달리는 중이면 웅크리면서 슬라이딩을 시작한다. */
	virtual void Crouch(bool bClientSimulation = false) override;

	/** 웅크리기를 풀면 슬라이딩도 끝낸다. */
	virtual void UnCrouch(bool bClientSimulation = false) override;

	/**
	 * 샘플 BP의 입력 이벤트와 별도로 난간 박차기 점프 입력(ParapetJumpAction = IA_Jump)을 받는다.
	 * 샘플 BP는 몽타주 재생 중 점프 입력을 막으므로, Vault 도중의 점프는 여기서만 처리된다.
	 */
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** 지금 점프 키를 누르면 난간 박차기 점프가 나가는지 (샘플 Traversal 중, 점프 가능 구간, 앞에 바닥 없음). 디버그·HUD용. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|ParapetJump")
	bool IsParapetJumpAvailable() const;

	// ---- 시작·엔딩 연출 (UFRPresentationSubsystem, 2026-12-07) ----

	/**
	 * 목표 지점까지 샘플 걷기 상태(WantsToWalk)로 똑바로 걸어간다. 반경 안에 닿거나 MaxTime이 지나면 멈추고 OnScriptedWalkFinished를 알린다.
	 * 샘플 BP는 컨트롤 회전 쪽을 바라보는 모드라 걷는 동안 컨트롤 회전을 걷는 방향으로 맞춘다. 플레이어 입력은 호출한 쪽이 막는다.
	 */
	void BeginScriptedWalk(const FVector& Target, float AcceptRadius, float MaxTime);

	/** 걷기 연출(과 돌아서기)을 알림 없이 멈추고 샘플 입력 상태를 되돌린다. 걷는 중이 아니면 아무것도 하지 않는다. */
	void StopScriptedWalk();

	/**
	 * 제자리에서 Yaw 쪽으로 RateDegrees(도/초)로 돌아선다 (엔딩에서 출발 지점을 되돌아봄). 컨트롤 회전도 함께 맞춘다.
	 * StopScriptedWalk가 함께 멈춘다.
	 */
	void BeginScriptedTurn(float Yaw, float RateDegrees);

	bool IsScriptedWalking() const { return bScriptedWalk; }

	/** 걷기 연출이 목표에 닿았거나 시간이 다 됐다. */
	FSimpleMulticastDelegate OnScriptedWalkFinished;

	/** 캐릭터와 거기 붙은 겉모습 액터(VisualOverride)를 함께 숨기거나 보인다. */
	void SetPresentationHidden(bool bHide);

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
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp",
		meta = (ClampMin = "0.1", EditCondition = "!bMatchMontageToClimbTime"))
	float WallRunUpMontagePlayRate = 1.f;

	/** 켜면 몽타주가 최대 높이까지 오르는 시간에 맞춰 끝나도록 재생 속도를 정한다. 오르기 높이·속도를 바꿔도 동작이 맞는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp")
	bool bMatchMontageToClimbTime = true;

	/** 재생 속도를 자동으로 맞출 때의 범위. 너무 빠르거나 느린 동작을 막는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|WallRunUp",
		meta = (ClampMin = "0.1", EditCondition = "bMatchMontageToClimbTime"))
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

	/**
	 * 난간 박차기 점프에 쓰는 입력. 샘플 점프 입력(IA_Jump)과 같은 것을 넣는다. 비어 있으면 난간 박차기 점프를 쓰지 않는다.
	 * 옥상 끝 난간처럼 뒤에 바닥이 없는 장애물에서는 샘플이 Vault를 골라 틈으로 떨어지므로, 그 도중에 점프해 건너편으로 뛴다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump")
	TObjectPtr<UInputAction> ParapetJumpAction;

	/**
	 * 점프 가능 구간: 샘플 Traversal 몽타주 진행률 (0~1).
	 * 측정(Vault_1_0_run_F, 2026-12-01): 진행률 0.29에서 시작해 0.42~0.5에 몸이 가장 높고(난간 위) 0.61쯤 끝난다.
	 * 더 일찍 뛰면 난간 앞 낮은 위치에서 떠서 건너편 벽에 부딪혔다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0", ClampMax = "1"))
	float ParapetJumpWindowStart = 0.42f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0", ClampMax = "1"))
	float ParapetJumpWindowEnd = 0.6f;

	/** 구간이 열리기 전에 누른 입력을 기억하는 시간 (초). 사람은 난간에 닿기 조금 전에 누르기 때문이다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0"))
	float ParapetJumpBufferTime = 0.25f;

	/** 앞에 바닥이 있는지 볼 지점: 발 앞 이 거리 (cm). 난간 너머를 봐야 하므로 난간 두께와 Vault 시작 거리보다 길게 둔다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0"))
	float ParapetJumpEdgeProbeForward = 200.f;

	/** 이 깊이 (cm) 안에 바닥이 있으면 허들·맨틀처럼 바닥이 이어지는 동작으로 보고 박차기 점프를 하지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|ParapetJump", meta = (ClampMin = "0"))
	float ParapetJumpEdgeProbeDepth = 300.f;

	/**
	 * 앉은 채로 누르면 일어서게 하는 달리기 입력 (2026-12-07). 샘플 달리기 입력(IA_Sprint)과 같은 것을 넣는다.
	 * 샘플 BP의 달리기 키는 질주 속도만 고르고 웅크림은 그대로 두어, 앉은 채 질주 키를 눌러도 계속 앉아 있었다.
	 * 비어 있으면 이 기능을 쓰지 않는다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Input")
	TObjectPtr<UInputAction> SprintStandAction;

	/**
	 * 늦은 점프 허용 시간 (초, 2026-12-07). 옥상 끝을 달려 나간 뒤 이 시간 안에 누른 점프는 땅에서 뛴 것과 같다.
	 * 사람은 가장자리를 눈으로 보고 누르므로, 한두 프레임 늦어 그냥 떨어지는 일을 막는다. 0이면 쓰지 않는다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Jump", meta = (ClampMin = "0", ClampMax = "0.5"))
	float CoyoteTime = 0.12f;

	/**
	 * 이른 점프 기억 시간 (초, 2026-12-07). 착지 전 이 시간 안에 누른 점프(벽 동작이 안 된 경우)는 착지 다음 틱에 뛴다.
	 * 옥상 사이를 연달아 건널 때 착지 직전 입력이 사라져 리듬이 끊기지 않게 한다. 0이면 쓰지 않는다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Jump", meta = (ClampMin = "0", ClampMax = "0.5"))
	float JumpBufferTime = 0.15f;

	/** 속도감 연출(시야각·기울임·착지 흔들림·속도선·바람 소리)의 설정과 상태. 조정값은 BP_FRRunner에서 바꾼다. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FreeRunner|Feedback")
	TObjectPtr<UFRMovementFeedbackComponent> MovementFeedback;

	/** 파쿠르 동작 이펙트 (만화·네온풍 나이아가라). 이펙트 목록은 DA_FX. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FreeRunner|Feedback")
	TObjectPtr<UFRMovementFXComponent> MovementFX;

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

	/** 랙돌 골반 아래 이 거리 (cm) 안에 바닥이 닿으면 부딪힌 것으로 보고 충격음을 한 번 낸다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Fall", meta = (ClampMin = "0"))
	float FallImpactProbeDistance = 50.f;

private:
	void HandleWallRunStarted(EFRWallSide Side);
	void HandleWallRunEnded(EFRWallRunEndReason Reason);
	void HandleWallRunUpReachedLedge();
	void HandleWallRunUpStarted();
	void HandleWallRunUpEnded(bool bReachedLedge);
	void HandleWallRunUpBoosted();

	FDelegateHandle WallRunUpLedgeHandle;
	FDelegateHandle LedgeRemountedHandle;
	FDelegateHandle WallRunUpStartedHandle;
	FDelegateHandle WallRunUpEndedHandle;
	FDelegateHandle WallRunUpBoostedHandle;
	FDelegateHandle WallRunStartedHandle;
	FDelegateHandle WallRunEndedHandle;
	/** 샘플 올라서기가 시작됐는지 확인하는 타이머. */
	FTimerHandle LedgeMountCheckTimer;
	void CheckSampleLedgeMount();
	/** 샘플 잡기가 가장자리 아래에서 끝나 이동 컴포넌트가 다시 올렸을 때: 보조 올라서기와 같은 박차기 몽타주. */
	void HandleLedgeRemounted();
	/** 보조 올라서기 겉모습(박차기 몽타주). */
	void PlayLedgeMountMontage();

	// ---- 걷기 연출 ----
	void TickScriptedWalk(float DeltaSeconds);
	/**
	 * 샘플 BP 변수 CharacterInputState(S_PlayerInputState)의 bool 멤버를 바꾸고 이전 값을 돌려준다.
	 * BP 구조체 멤버 이름에는 GUID 꼬리가 붙으므로 접두사로 찾는다. 못 찾으면 경고하고 false.
	 */
	bool SetSampleInputFlag(const TCHAR* MemberPrefix, bool bValue);

	void TickScriptedTurn(float DeltaSeconds);

	bool bScriptedWalk = false;
	bool bScriptedTurn = false;
	float ScriptedTurnYaw = 0.f;
	float ScriptedTurnRate = 240.f;
	FVector ScriptedWalkTarget = FVector::ZeroVector;
	float ScriptedWalkAcceptRadius = 25.f;
	float ScriptedWalkTimeLeft = 0.f;
	/** 걷기 연출 전 샘플 입력 상태 (끝나면 되돌린다). */
	bool bSavedWantsToWalk = false;
	bool bSavedWantsToSprint = false;

	/** 달리기 키를 누른 순간: 땅 위에서 (슬라이딩이 아니라) 앉아 있으면 일어선다. */
	void HandleSprintStandInput();

	// ---- 늦은 점프·이른 점프 ----
	/** 기억한 이른 점프와 대기 중인 착지 점프를 버린다 (리스폰, 랙돌, 종료). */
	void CancelBufferedJump();

	/** 걸어서 땅을 벗어난 시각 (게임 시간). 점프·Traversal로 떴거나 땅에 있으면 -1. */
	float WalkedOffGroundTime = -1.f;
	/** 공중에서 점프를 누른 시각 (게임 시간). 없으면 -1. */
	float BufferedJumpPressTime = -1.f;
	FTimerHandle BufferedJumpTimer;

	// ---- 난간 박차기 점프 ----
	void HandleParapetJumpInput();
	/** 점프 가능 구간이고 앞에 바닥이 없으면 샘플 몽타주를 끊고 다음 틱에 뛴다. @return 시작했으면 true */
	bool TryParapetJump();
	/** 대기 중인 입력·발사를 버린다 (리스폰, 랙돌, 종료). */
	void CancelParapetJump();
	/** 재생 중인 샘플 Traversal 몽타주와 진행률 (우리 벽 동작 몽타주·Flying이 아닌 경우는 nullptr). */
	const UAnimMontage* GetSampleTraversalMontage(float& OutProgress) const;
	bool HasFloorAhead() const;

	FTimerHandle ParapetJumpTimer;

	// ---- 파쿠르 점수 (2026-12-21) ----
	/**
	 * 샘플 Traversal이 시작된 다음 틱에 몽타주 이름으로 종류(허들·볼트·맨틀·가장자리 잡기)를 가리고,
	 * 앞의 장애물을 한 번 훑어 이동 연출 컴포넌트에 알린다 (효과 글자·점수).
	 */
	void ReportSampleTraversal();
	FTimerHandle TraversalReportTimer;

	/** 지금 Traversal이 시작된 시각. 이 Traversal을 시작시킨 바로 그 점프 입력을 무시하는 데 쓴다. */
	float TraversalStartTime = -1.f;
	/** 한 번의 Traversal에서 한 번만 뛴다. */
	bool bParapetJumpUsed = false;

	/** 랙돌 상태와, 끝낼 때 되돌릴 원래 값들. */
	bool bInFallRagdoll = false;
	/** 이번 낙하에서 충격음을 냈다 (한 번 떨어질 때 한 번). */
	bool bFallImpactPlayed = false;
	float FallScreenWeight = 0.f;
	FTransform SavedMeshRelativeTransform;
	FName SavedMeshCollisionProfile;
	ECollisionEnabled::Type SavedCapsuleCollision = ECollisionEnabled::QueryAndPhysics;
	/** 매 착지마다 GetSubsystem 조회를 피하기 위해 BeginPlay에서 캐시한다. */
	TWeakObjectPtr<UFRRunSubsystem> RunSubsystem;
};
