// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "FRPresentationCamera.generated.h"

/** 궤도 숏: 기준점(따라갈 액터) 둘레를 돌며 거리·높이·시야각을 바꾸고, 바라보는 점을 가까운 점 → 먼 점으로 옮긴다. */
struct FFROrbitShot
{
	/** 따라갈 액터. 비어 있거나 사라지면 마지막 기준점에 머문다. */
	TWeakObjectPtr<AActor> FollowActor;
	FVector Pivot = FVector::ZeroVector;
	/** 카메라가 기준점에서 놓인 방향 (Yaw, 도). EndYaw는 회전 방향대로 풀어 쓴 값이라 360을 넘을 수 있다. */
	float StartYaw = 0.f;
	float EndYaw = 0.f;
	float StartDistance = 300.f;
	float EndDistance = 300.f;
	/** 기준점 기준 카메라 높이 (cm). */
	float StartHeight = 0.f;
	float EndHeight = 0.f;
	float StartFOV = 80.f;
	float EndFOV = 80.f;
	/** 가까이 볼 점: 기준점 + (0, 0, NearLookHeight). */
	float NearLookHeight = 0.f;
	/** 멀리 볼 점 (월드). LookBlend가 0이면 가까운 점만 본다. */
	FVector FarLookPoint = FVector::ZeroVector;
	float StartLookBlend = 0.f;
	float EndLookBlend = 0.f;
	/**
	 * 숏 진행(0~1)이 이 값을 지난 뒤에야 먼 점으로 옮기기 시작한다 (0 = 처음부터 진행에 맞춰).
	 * 먼 점이 카메라 등 뒤에 있는 동안 옮기면 카메라가 기준점을 등지고 휙 돌기 때문.
	 */
	float LookBlendStartAlpha = 0.f;
	/** 0이면 끝 값에서 멈추지 않고 DriftYawSpeed로 계속 돈다. */
	float Duration = 1.f;
	/** 끝난 뒤(또는 Duration 0) 도는 속도 (도/초, 부호 = 방향). */
	float DriftYawSpeed = 0.f;
};

/**
 * 시작·엔딩 연출 카메라 (2026-12-07). UFRPresentationSubsystem이 스폰해 시점으로 쓴다.
 * 숏(곡선 비행·궤도)을 하나씩 재생하고, 재생하는 동안만 Tick한다. 연출 시간은 게임 시간이라 일시정지하면 함께 멈춘다.
 */
UCLASS(NotPlaceable, Transient)
class FREERUNNER_API AFRPresentationCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AFRPresentationCamera(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;

	/** 지금 시점에 멈춰 선다 (숏 재생 중이면 끊는다). */
	void HoldAt(const FVector& Location, const FRotator& Rotation, float FOV);

	/**
	 * 두 자세 사이를 2차 베지어로 날아간다. Lift가 0이면 직선, 크면 가운데가 위로 휜 곡선 (건물을 넘을 때).
	 * @param Lift 곡선 조절점을 두 끝의 가운데보다 띄울 높이 (cm)
	 */
	void PlayFlight(const FMinimalViewInfo& From, const FMinimalViewInfo& To, float Duration, float Lift);

	/** PlayFlight와 같은 곡선 위의 점 (Alpha 0~1, 시간 보간 전). 경로가 막히는지 미리 확인할 때 쓴다. */
	static FVector EvalFlightPath(const FVector& From, const FVector& To, float Lift, float Alpha);

	void PlayOrbit(const FFROrbitShot& Shot);

	/** 재생 중인 숏을 끝 값으로 바로 옮긴다 (건너뛰기). 궤도는 끝 값에서 계속 돈다. */
	void JumpToShotEnd();

	/** 숏이 끝났다 (끊긴 경우는 알리지 않는다). 궤도의 계속 돌기는 끝을 알린 뒤에도 이어진다. */
	FSimpleMulticastDelegate OnShotFinished;

private:
	enum class EShot : uint8
	{
		None,
		Flight,
		Orbit,
	};

	void ApplyFlight(float Alpha);
	/** 궤도 진행률 Alpha (0~1)와 끝난 뒤 더 돈 각도로 자세를 정한다. */
	void ApplyOrbit(float Alpha, float ExtraYaw);
	void SetView(const FVector& Location, const FRotator& Rotation, float FOV);
	void FinishShot();

	EShot Shot = EShot::None;
	float Elapsed = 0.f;
	bool bFinishedNotified = false;

	// 비행
	FMinimalViewInfo FlightFrom;
	FMinimalViewInfo FlightTo;
	FVector FlightControl = FVector::ZeroVector;
	float FlightDuration = 1.f;

	// 궤도
	FFROrbitShot Orbit;
	float DriftYaw = 0.f;
};
