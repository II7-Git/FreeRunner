// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/FRTypes.h"
#include "FRPresentationSubsystem.generated.h"

class AFRGoalBeacon;
class AFRPresentationCamera;
class AFRRunnerCharacter;
class APlayerController;
class UAnimMontage;
class UFRPresentationSettings;

DECLARE_MULTICAST_DELEGATE_OneParam(FFROnPresentationPhaseChangedSignature, EFRPresentationPhase);

/**
 * 게임 시작·엔딩 연출 (2026-12-07, 사용자 승인 설계).
 * 시작(타이틀 START만): 타이틀 원경 → 출발 옥상 시작 숏으로 비행 → 캐릭터가 카메라 뒤에서 걸어 들어오며 팔을 풂 → 게임 카메라로 넘김.
 * 엔딩(빛 기둥에 닿음): 기둥이 꺼지고 캐릭터가 가운데로 걸어감 + 카메라가 정면으로 돎 → 같은 방향으로 돌며 원경 → 계속 천천히 돎.
 * 단계가 바뀌면 OnPhaseChanged로 알린다 (HUD가 주행 화면·기록 창을 맞춘다). 연출 시간은 게임 시간이라 일시정지하면 함께 멈춘다.
 * 기록 확정·저장은 연출과 상관없이 기둥에 닿는 순간 UFRRunSubsystem이 한다.
 */
UCLASS()
class FREERUNNER_API UFRPresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * 시작 연출. 캐릭터가 출발 지점에 막 놓인 직후(UFRRunSubsystem::StartRunFromTitle) 부른다.
	 * @return 연출을 시작했으면 true. 설정·캐릭터가 없으면 false (호출한 쪽은 그대로 게임을 시작한다).
	 */
	bool PlayIntro(APlayerController* Controller);

	/**
	 * 엔딩 연출. 기둥에 닿은 순간 판을 끝내기 직전에 부른다 (HUD가 도착 알림을 받을 때 연출 중인지 알 수 있게).
	 * @param CourseStart 출발 지점. 원경 숏이 이쪽(지나온 코스)을 바라본다.
	 * @return 연출을 시작했으면 true. false면 HUD가 바로 기록 창을 띄워야 한다.
	 */
	bool PlayOutro(AFRRunnerCharacter* Runner, AFRGoalBeacon* Beacon, const FVector& CourseStart);

	/** 건너뛰기: 시작 연출은 바로 주행 상태로, 엔딩 연출은 원경(기록 창)으로. 원경 유지 중에는 아무것도 하지 않는다. */
	void Skip();

	/** 연출을 끊고 캐릭터 시점·입력·걷기·몽타주를 원래대로 돌린다 (재시작·타이틀 복귀·낙하·순간이동·도착 화면 NO). */
	void Cancel();

	EFRPresentationPhase GetPhase() const { return Phase; }
	bool IsPlaying() const { return Phase != EFRPresentationPhase::None; }
	bool IsIntroPlaying() const;

	FFROnPresentationPhaseChangedSignature OnPhaseChanged;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

private:
	const UFRPresentationSettings* GetSettings();
	AFRPresentationCamera* GetCamera();
	void SetPhase(EFRPresentationPhase NewPhase);

	// 시작
	/** 비행이 끝나기 IntroWalkLeadTime 전: 캐릭터를 보이게 하고 걷기 시작. */
	void StartIntroWalkIn();
	void HandleIntroFlightFinished();
	/** 타이틀 카메라에서 시작 숏까지 직선이 비어 있으면 0, 막히면 넘을 수 있는 가장 낮은 곡선 높이. */
	float FindFlightLift(const FVector& From, const FVector& To) const;
	void StartIntroStretch();
	void HandleIntroStretchFinished();
	void HandleIntroWalkFinished();
	/** 걷기와 팔 풀기가 모두 끝났으면 게임 카메라로 넘긴다. */
	void TryIntroHandoff();
	void StartIntroHandoff();
	void FinishIntro();
	/**
	 * 시작 숏을 고른다: 설정 오프셋을 출발 지점 둘레로 돌려 가며, 카메라 자리가 비어 있고 출발 지점의 캐릭터(발·허리·머리)가
	 * 가리지 않고 보이는 첫 각도. 모두 막히면 기본 각도에서 카메라를 막힌 곳 앞으로 당긴다.
	 * 각도마다 걸어 들어올 시작점도 함께 찾아 우선순위(출발 방향과 맞는 걷기 > 화면 가장자리가 가까운 벽에 안 가림 >
	 * 화면 밖에서 시작 > 화면에 보이며 걷는 거리)로 고른다.
	 * @param OutWalkStart 고른 숏에서 걸어 들어올 시작점 (발).
	 */
	FMinimalViewInfo FindIntroShot(
		const AFRRunnerCharacter* Runner, const FVector& MarkFeet, const FRotator& Facing, FVector& OutWalkStart) const;
	/** 걷기 시작점에서 출발 지점으로 가는 길에서 캐릭터가 처음 시작 숏 화면 안에 드는 지점까지의 거리 (cm). */
	float FindDistanceIntoShot(
		const FMinimalViewInfo& ShotView, const FVector& WalkStart, const FVector& MarkFeet) const;
	/**
	 * 걸어 들어올 시작점을 찾는다: 바닥이 이어지고 캡슐이 막히지 않는 후보 가운데, 화면 밖에서 시작해
	 * 시작 숏 화면 안에서 걷는 거리가 가장 긴 곳. 걷는 방향이 출발 방향(RunForward)에서 크게 벗어나면 뒤로 미룬다.
	 * bPreferStraight면 출발 지점 바로 뒤에서 출발 방향 그대로 걸어오는 후보를 가장 먼저 고른다 (막혀 있을 때만 다른 후보).
	 */
	FVector FindWalkInStart(const AFRRunnerCharacter* Runner, const FVector& MarkFeet, const FVector& Forward,
		const FVector& RunForward, const FMinimalViewInfo& ShotView, bool bPreferStraight, float& OutVisible,
		int32& OutRank) const;
	/** 걷기 시작점이 시작 숏 화면에서 설정한 쪽(IntroWalkInSide)에 있는지. */
	bool IsOnPreferredSide(const FMinimalViewInfo& ShotView, const FVector& WalkStart, const FVector& MarkFeet) const;

	// 엔딩
	/** 기둥 가운데에 닿았다: 출발 지점 쪽으로 돌아선다. */
	void HandleOutroWalkFinished();
	void HandleOutroFrontFinished();
	void StartOutroPullBack();
	void HandleOutroPullBackFinished();

	/** 카메라 숏 끝 알림을 지금 단계 처리로 보낸다. */
	void HandleShotFinished();
	/** 지금 단계의 타이머·걷기·숏 알림을 정리한다 (단계 전환·취소 공통). */
	void ClearPending();
	/** 캐릭터를 보이게 하고 입력·시점을 캐릭터로 돌린다. */
	void RestoreRunnerControl(float BlendTime);

	EFRPresentationPhase Phase = EFRPresentationPhase::None;

	UPROPERTY(Transient)
	TObjectPtr<const UFRPresentationSettings> Settings;

	UPROPERTY(Transient)
	TObjectPtr<AFRPresentationCamera> Camera;

	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<AFRRunnerCharacter> Runner;
	TWeakObjectPtr<AFRGoalBeacon> Beacon;

	FDelegateHandle WalkFinishedHandle;
	FTimerHandle StepTimer;

	/** 시작: 출발 지점(발)과 앞 방향. */
	FVector IntroMarkFeet = FVector::ZeroVector;
	FVector IntroForward = FVector::ForwardVector;
	bool bIntroWalkDone = false;
	bool bIntroFlightDone = false;
	bool bIntroWalkStarted = false;
	bool bIntroStretchDone = false;

	/** 시작 연출 동안 쓰는 팔 풀기 몽타주 (PlayIntro에서 미리 읽는다). */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> IntroStretchMontage;

	/** 엔딩: 회전 방향(+1 = Yaw 증가), 정면 Yaw, 원경 끝 Yaw (풀어 쓴 값). */
	float OutroDirection = 1.f;
	float OutroStartYaw = 0.f;
	float OutroFrontYaw = 0.f;
	float OutroFinalYaw = 0.f;
	/** 캐릭터가 돌아설 방향 (출발 지점 쪽 Yaw). */
	float OutroFaceYaw = 0.f;
	FVector OutroFarLookPoint = FVector::ZeroVector;
};
