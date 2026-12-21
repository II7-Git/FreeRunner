// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/FRTypes.h"
#include "FRMovementFeedbackComponent.generated.h"

class AFRRunnerCharacter;
class UAudioComponent;
class UFRCharacterMovementComponent;
class UFRSoundSet;
class UFRRunSubsystem;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USoundBase;

/** 이펙트·연출이 듣는 이동 이벤트 (2026-12-08). 시작·한 번 터지는 이벤트는 낙하 연출 중에 오지 않는다. */
enum class EFRMovementEvent : uint8
{
	Jumped,
	Landed,
	WallRunStarted,
	WallRunEnded,
	WallJumped,
	SlideStarted,
	SlideEnded,
	/** 벽 타고 오르기 시작 (Normal = 벽 바깥). */
	ClimbStarted,
	/** 벽 오르기 중 박차기 (Location = 손 높이 벽면). */
	ClimbBoosted,
	/** 난간 박차기 점프. */
	ParapetJumped,
	/** 땅에서 질주 속도에 막 들어섰다 (Normal = 진행 반대 방향, 뒤에 남는 충격파). */
	SpeedBurst,
	/** 낙하 랙돌이 거리에 처음 부딪혔다 (낙하 연출 중에도 온다). */
	FallImpact,
	/** 낙하 뒤 옥상에 다시 나타났다. */
	Respawned,
	/** 점수 오브젝트를 먹었다 (Strength = 줄어든 초). */
	BonusCollected,
	/** 리스폰·낙하·재시작: 계속 도는 효과를 모두 즉시 끈다. */
	Reset,
	/** 샘플 Traversal(허들·볼트·맨틀·가장자리 잡기)을 시작했다 (Action = 종류, 2026-12-21). */
	Traversed,
	Count
};

/** 이동 이벤트가 일어난 곳. */
struct FFRMovementEventContext
{
	/** Traversed 이벤트의 동작 종류. 다른 이벤트에서는 쓰지 않는다. */
	EFRParkourAction Action = EFRParkourAction::Hurdle;
	/** 발밑(점프·착지), 벽면(벽 차고 점프) 등 효과를 놓을 월드 위치. */
	FVector Location = FVector::ZeroVector;
	/** 효과가 향할 면 법선 (바닥이면 위, 벽이면 벽 바깥). */
	FVector Normal = FVector::UpVector;
	/** 이벤트 세기. 착지는 낙하 속도 (cm/s), 나머지는 0. */
	float Strength = 0.f;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(
	FFROnMovementEventSignature, EFRMovementEvent /*Event*/, const FFRMovementEventContext& /*Context*/);

/**
 * 이동 속도감 연출의 설정과 상태 (2026-12-01): 질주 시야각, 벽 달리기 카메라 기울임, 큰 낙하 착지 흔들림, 속도선, 바람 소리.
 * 벽 동작·박차기 점프 효과음(2026-12-05)도 이동 컴포넌트 이벤트를 받아 여기서 낸다.
 * 스스로 Tick하지 않는다. 플레이어 카메라 수정자(UFRCameraModifier)가 카메라를 갱신할 때마다 UpdateFeedback을 불러
 * 매 프레임 계산을 한 곳에서만 한다. 모든 보간은 실제 시간 기준이라 낙하 슬로우 모션 중에도 느려지지 않는다.
 */
UCLASS(ClassGroup = (FreeRunner), meta = (BlueprintSpawnableComponent))
class FREERUNNER_API UFRMovementFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFRMovementFeedbackComponent();

	/** 상태를 실제 시간 RealDeltaSeconds만큼 갱신한다. 카메라 수정자가 카메라 갱신마다 부른다. */
	void UpdateFeedback(float RealDeltaSeconds);

	/** 게임 일시정지 상태에 맞춰 바람 소리 재생을 멈추거나 재개한다. */
	void SetPaused(bool bInPaused);

	/** 캐릭터가 일반 점프로 실제로 뛰었을 때 부른다 (점프 효과음). 벽 차고 점프는 CMC 델리게이트로 따로 받는다. */
	void NotifyJumped();

	/** 낙하 랙돌이 거리에 부딪혔다 (충격음·먼지). 다른 이동 효과음과 달리 낙하 연출 중에 낸다. */
	void NotifyFallImpact(const FVector& Location, const FVector& Normal);

	/** 낙하 뒤 옥상에 다시 섰다 (나타나는 이펙트). UFRRunSubsystem이 낙하 리스폰 직후 부른다. */
	void NotifyRespawned();

	/** 리스폰·재시작·순간이동: 시야각·기울임·흔들림·바람 소리를 즉시 원래대로. 계속 도는 이펙트도 끈다. */
	void ResetFeedback();

	/** 낙하 랙돌이 시작됐다: 계속 도는 이펙트(벽 달리기 꼬리·슬라이딩 불꽃)를 즉시 끈다. */
	void NotifyFallStarted();

	/**
	 * 샘플 Traversal을 시작했다 (캐릭터가 몽타주 이름으로 종류를 가려 부른다). 효과 글자 이벤트를 내고 점수를 요청한다.
	 * @param Obstacle 넘은 장애물 (같은 장애물은 한 판에 한 번만 점수). 못 찾았으면 nullptr — 위치로 대신 구분한다.
	 */
	void NotifyTraversed(EFRParkourAction Action, const UObject* Obstacle, const FVector& Location);

	/** 이동 이벤트 (이펙트 컴포넌트가 구독한다). 게임플레이는 이펙트를 모르고 이 알림만 낸다. */
	FFROnMovementEventSignature OnMovementEvent;

	float GetFOVBonus() const { return CurrentFOVBonus; }
	float GetRoll() const { return CurrentRoll; }
	/** 착지 흔들림: 카메라 위치(아래로)·피치 오프셋. */
	float GetShakeDrop() const { return CurrentShakeDrop; }
	float GetShakePitch() const { return CurrentShakePitch; }
	/** 속도선 머티리얼과 세기 (0이면 그리지 않는다). */
	UMaterialInstanceDynamic* GetSpeedLinesMaterial() const { return SpeedLinesMID; }
	float GetSpeedLinesAlpha() const { return CurrentSpeedLines; }
	/** 카메라를 샘플 리그 위치보다 뒤로 물릴 거리와 올릴 높이 (cm, 충돌은 카메라 수정자가 막는다). */
	float GetCameraPullBack() const { return CurrentCameraPullBack; }
	float GetCameraLift() const { return CurrentCameraLift; }
	/** 카메라를 내려다보게 하는 각도 (도, 양수 = 아래). */
	float GetCameraPitchDown() const { return CurrentCameraPitchDown; }

	// ---- 시야각 ----

	/** 이 수평 속도부터 시야각이 넓어지기 시작한다 (cm/s, 달리기 600). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|FOV", meta = (ClampMin = "0"))
	float SpeedFOVStartSpeed = 600.f;

	/** 이 수평 속도에서 시야각이 가장 넓다 (cm/s, 질주 840). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|FOV", meta = (ClampMin = "0"))
	float SpeedFOVMaxSpeed = 840.f;

	/** 최대로 더해지는 시야각 (도). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|FOV", meta = (ClampMin = "0"))
	float SpeedFOVBonus = 8.f;

	/** 시야각이 목표로 따라가는 빠르기 (FInterpTo 속도). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|FOV", meta = (ClampMin = "0"))
	float FOVInterpSpeed = 4.f;

	// ---- 카메라 거리 ----

	/** 샘플 카메라 리그보다 늘 이만큼 뒤에서 본다 (cm). 2026-12-08 사용자: 점프 이펙트가 잘 안 보여 카메라를 물림. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera", meta = (ClampMin = "0"))
	float CameraExtraDistance = 110.f;

	/** 질주 속도(SpeedFOVMaxSpeed)에서 더 물리는 거리 (cm). 빨라질수록 화면이 넓어지는 느낌. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera", meta = (ClampMin = "0"))
	float CameraSpeedExtraDistance = 50.f;

	/** 물린 카메라를 올리는 높이 (cm). 뒤로만 빼면 캐릭터가 화면 아래로 내려간다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera")
	float CameraExtraHeight = 25.f;

	/** 벽 달리기 중 더 물리는 거리와 높이 (cm). 벽에 붙은 샘플 카메라가 캐릭터 바로 뒤 수평이라 발 리본이 화면
	 * 아래로 빠졌다 (2026-12-08 PIE). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera", meta = (ClampMin = "0"))
	float CameraWallRunExtraDistance = 80.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera")
	float CameraWallRunExtraHeight = 40.f;

	/** 벽 달리기 중 내려다보는 각도 (도). 높이만 올리면 시선이 수평이라 캐릭터가 화면 맨 아래에 걸렸다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera", meta = (ClampMin = "0", ClampMax = "45"))
	float CameraWallRunPitchDown = 15.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Camera", meta = (ClampMin = "0"))
	float CameraDistanceInterpSpeed = 3.f;

	// ---- 질주 돌입 ----

	/** 땅에서 수평 속도가 이 값을 아래에서 넘으면 질주 돌입 이벤트 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|SpeedBurst", meta = (ClampMin = "0"))
	float SpeedBurstSpeed = 740.f;

	/** 질주 돌입 이벤트 사이 최소 간격 (초, 실제 시간). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|SpeedBurst", meta = (ClampMin = "0"))
	float SpeedBurstCooldown = 2.5f;

	// ---- 벽 달리기 기울임 ----

	/** 벽 달리기 중 카메라가 벽 반대쪽으로 기우는 각도 (도). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Roll", meta = (ClampMin = "0"))
	float WallRunRoll = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Roll", meta = (ClampMin = "0"))
	float RollInterpSpeed = 6.f;

	// ---- 착지 흔들림 ----

	/** 이 낙하 속도 이상으로 착지하면 흔든다 (cm/s, 아래 방향 크기). 기본 점프 착지는 약 500. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Landing", meta = (ClampMin = "0"))
	float HardLandingSpeed = 900.f;

	/** 이 낙하 속도에서 흔들림이 가장 크다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Landing", meta = (ClampMin = "0"))
	float MaxLandingSpeed = 1800.f;

	/** 가장 클 때 카메라가 내려가는 거리 (cm)와 숙이는 각도 (도). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Landing", meta = (ClampMin = "0"))
	float LandingShakeDrop = 25.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Landing", meta = (ClampMin = "0"))
	float LandingShakePitch = 4.f;

	/** 흔들림 지속 시간 (초, 실제 시간). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Landing", meta = (ClampMin = "0.01"))
	float LandingShakeDuration = 0.35f;

	// ---- 속도선 ----

	/** 화면 가장자리 속도선 후처리 머티리얼 (Intensity 스칼라 파라미터). 비어 있으면 그리지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|SpeedLines")
	TObjectPtr<UMaterialInterface> SpeedLinesMaterial;

	/** 이 수평 속도부터 속도선이 나타나 SpeedFOVMaxSpeed에서 가장 진하다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|SpeedLines", meta = (ClampMin = "0"))
	float SpeedLinesStartSpeed = 720.f;

	/** 공중에서 이 낙하 속도 이상이면 속도선을 켠다 (cm/s). 높은 곳에서 떨어질 때 속도감. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|SpeedLines", meta = (ClampMin = "0"))
	float SpeedLinesFallSpeed = 1200.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|SpeedLines", meta = (ClampMin = "0"))
	float SpeedLinesInterpSpeed = 5.f;

	// ---- 바람 소리 ----

	/** 반복 재생할 바람 소리. 비어 있으면 소리를 내지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Wind")
	TObjectPtr<USoundBase> WindSound;

	/** 속력(수평 속도와 낙하 속도를 합친 크기)이 이 범위일 때 볼륨이 최소 → 최대로 오른다 (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Wind")
	FFloatInterval WindSpeedRange = FFloatInterval(300.f, 1600.f);

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Wind")
	FFloatInterval WindVolumeRange = FFloatInterval(0.f, 0.8f);

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Wind")
	FFloatInterval WindPitchRange = FFloatInterval(0.8f, 1.3f);

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Wind", meta = (ClampMin = "0"))
	float WindInterpSpeed = 3.f;

	// ---- 효과음 ----

	/** 효과음 목록. 비어 있으면 벽 동작 효과음을 내지 않는다 (샘플 폴리 발소리는 그대로). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Feedback|Sound")
	TSoftObjectPtr<UFRSoundSet> SoundSet;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleLanded(const FHitResult& Hit);

	UFUNCTION()
	void HandleWindFinished();

	UFUNCTION()
	void HandleBonusCollected(float Seconds);

	void HandleWallRunStarted(EFRWallSide Side);
	void HandleWallRunEnded(EFRWallRunEndReason Reason);
	void HandleSlideChanged(bool bIsSliding);
	/** 이동 이벤트를 알린다. bSuppressible이면 낙하 연출 중에는 알리지 않는다 (끝·초기화 이벤트는 항상 알린다). */
	void BroadcastMovementEvent(
		EFRMovementEvent Event, const FFRMovementEventContext& Context, bool bSuppressible) const;
	/** 캐릭터 발밑 (캡슐 바닥) 위치. */
	FVector GetFeetLocation() const;
	/** 벽 오르기 중 캐릭터 앞 벽면의 이벤트 위치 (발에서 Height cm 위, 법선 = 벽 바깥). */
	FFRMovementEventContext MakeWallContext(float Height) const;
	void HandleWallRunUpStarted();
	void HandleWallRunUpBoosted();
	void HandleWallJumped();
	void HandleParapetJumped();
	void HandleSlideUnderCover(const UPrimitiveComponent* Cover);
	/** 낙하 연출 중이 아니면 주행 관리에 파쿠르 점수를 요청한다. */
	void ScoreAction(EFRParkourAction Action, const UObject* Obstacle, const FVector& Location) const;
	/** 낙하 연출 중이 아니면 효과음을 낸다. 일시정지하면 함께 멈추도록 UI 소리가 아니다. */
	void PlayMovementSound(const struct FFRSoundCue& Cue) const;

	/** 낙하 연출(랙돌·슬로우 모션) 중인지. 연출 중에는 속도감 효과를 끈다. */
	bool IsFallPresentationActive() const;

	TWeakObjectPtr<AFRRunnerCharacter> Runner;
	TWeakObjectPtr<UFRRunSubsystem> RunSubsystem;
	TWeakObjectPtr<UFRCharacterMovementComponent> BoundMovement;

	UPROPERTY(Transient)
	TObjectPtr<UFRSoundSet> Sounds;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WindAudio;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpeedLinesMID;

	float CurrentFOVBonus = 0.f;
	float CurrentRoll = 0.f;
	float CurrentSpeedLines = 0.f;
	float CurrentWind = 0.f;
	float CurrentShakeDrop = 0.f;
	float CurrentShakePitch = 0.f;
	float CurrentCameraPullBack = 0.f;
	float CurrentCameraLift = 0.f;
	float CurrentCameraPitchDown = 0.f;
	/** 질주 돌입 판정: 지난 갱신의 수평 속도와 다음 이벤트까지 남은 시간 (실제 시간). */
	float PreviousSpeed2D = 0.f;
	float SpeedBurstCooldownLeft = 0.f;
	/** 착지 흔들림 남은 시간과 세기 (0~1). */
	float ShakeTimeLeft = 0.f;
	float ShakeStrength = 0.f;
	/** 속도선 세기를 값이 바뀔 때만 머티리얼에 넣는다. */
	float AppliedSpeedLines = -1.f;
	/** 바람 세기를 값이 바뀔 때만 오디오 컴포넌트에 넣는다. */
	float AppliedWind = -1.f;
	bool bPaused = false;
};
