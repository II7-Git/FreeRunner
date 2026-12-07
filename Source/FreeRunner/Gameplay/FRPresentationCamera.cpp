// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRPresentationCamera.h"
#include "Camera/CameraComponent.h"

namespace FRPresentationCamera
{
	/** 부드럽게 출발하고 멈추는 보간 (smootherstep). */
	float Ease(float Alpha)
	{
		const float T = FMath::Clamp(Alpha, 0.f, 1.f);
		return T * T * T * (T * (T * 6.f - 15.f) + 10.f);
	}
}

AFRPresentationCamera::AFRPresentationCamera(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	// 연출은 플레이어 카메라 갱신보다 먼저 자세를 정해야 그 프레임에 바로 보인다.
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	if (UCameraComponent* Camera = GetCameraComponent())
	{
		// 게임 화면 비율 그대로 그린다 (16:9로 고정하면 다른 비율 창에서 검은 띠가 생긴다).
		Camera->SetConstraintAspectRatio(false);
	}
}

void AFRPresentationCamera::SetView(const FVector& Location, const FRotator& Rotation, float FOV)
{
	SetActorLocationAndRotation(Location, Rotation);
	if (UCameraComponent* Camera = GetCameraComponent())
	{
		Camera->SetFieldOfView(FOV);
	}
}

void AFRPresentationCamera::HoldAt(const FVector& Location, const FRotator& Rotation, float FOV)
{
	Shot = EShot::None;
	SetActorTickEnabled(false);
	SetView(Location, Rotation, FOV);
}

void AFRPresentationCamera::PlayFlight(
	const FMinimalViewInfo& From, const FMinimalViewInfo& To, float Duration, float Lift)
{
	FlightFrom = From;
	FlightTo = To;
	FlightDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	FlightControl = (From.Location + To.Location) * 0.5f + FVector(0.f, 0.f, Lift);

	Shot = EShot::Flight;
	Elapsed = 0.f;
	bFinishedNotified = false;
	ApplyFlight(0.f);
	SetActorTickEnabled(true);
}

void AFRPresentationCamera::PlayOrbit(const FFROrbitShot& InShot)
{
	Orbit = InShot;
	Shot = EShot::Orbit;
	Elapsed = 0.f;
	DriftYaw = 0.f;
	bFinishedNotified = false;
	ApplyOrbit(0.f, 0.f);
	SetActorTickEnabled(true);
}

void AFRPresentationCamera::JumpToShotEnd()
{
	switch (Shot)
	{
	case EShot::Flight:
		Elapsed = FlightDuration;
		break;
	case EShot::Orbit:
		Elapsed = Orbit.Duration;
		break;
	default:
		return;
	}
	Tick(0.f);
}

void AFRPresentationCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	switch (Shot)
	{
	case EShot::Flight:
	{
		const float Alpha = Elapsed / FlightDuration;
		ApplyFlight(Alpha);
		if (Alpha >= 1.f)
		{
			Shot = EShot::None;
			SetActorTickEnabled(false);
			FinishShot();
		}
		break;
	}
	case EShot::Orbit:
	{
		const bool bEndless = Orbit.Duration <= 0.f;
		const float Alpha = bEndless ? 1.f : Elapsed / Orbit.Duration;
		if (Alpha >= 1.f)
		{
			// 끝난 뒤에는 끝 자세에서 천천히 돈다 (원경 유지).
			DriftYaw += Orbit.DriftYawSpeed * DeltaSeconds;
		}
		ApplyOrbit(Alpha, DriftYaw);
		if (Alpha >= 1.f)
		{
			if (Orbit.DriftYawSpeed == 0.f && !Orbit.FollowActor.IsValid())
			{
				SetActorTickEnabled(false);
			}
			FinishShot();
		}
		break;
	}
	default:
		SetActorTickEnabled(false);
		break;
	}
}

void AFRPresentationCamera::FinishShot()
{
	if (!bFinishedNotified)
	{
		bFinishedNotified = true;
		OnShotFinished.Broadcast();
	}
}

FVector AFRPresentationCamera::EvalFlightPath(const FVector& From, const FVector& To, float Lift, float Alpha)
{
	const FVector Control = (From + To) * 0.5f + FVector(0.f, 0.f, Lift);
	const float U = 1.f - Alpha;
	return U * U * From + 2.f * U * Alpha * Control + Alpha * Alpha * To;
}

void AFRPresentationCamera::ApplyFlight(float Alpha)
{
	const float T = FRPresentationCamera::Ease(Alpha);
	const float U = 1.f - T;
	const FVector Location = U * U * FlightFrom.Location + 2.f * U * T * FlightControl + T * T * FlightTo.Location;
	const FQuat Rotation = FQuat::Slerp(FlightFrom.Rotation.Quaternion(), FlightTo.Rotation.Quaternion(), T);
	SetView(Location, Rotation.Rotator(), FMath::Lerp(FlightFrom.FOV, FlightTo.FOV, T));
}

void AFRPresentationCamera::ApplyOrbit(float Alpha, float ExtraYaw)
{
	if (const AActor* Follow = Orbit.FollowActor.Get())
	{
		Orbit.Pivot = Follow->GetActorLocation();
	}
	const float T = FRPresentationCamera::Ease(Alpha);
	const float Yaw = FMath::Lerp(Orbit.StartYaw, Orbit.EndYaw, T) + ExtraYaw;
	const float Distance = FMath::Lerp(Orbit.StartDistance, Orbit.EndDistance, T);
	const float Height = FMath::Lerp(Orbit.StartHeight, Orbit.EndHeight, T);
	const FVector Location = Orbit.Pivot + FRotator(0.f, Yaw, 0.f).Vector() * Distance + FVector(0.f, 0.f, Height);

	const FVector NearLook = Orbit.Pivot + FVector(0.f, 0.f, Orbit.NearLookHeight);
	const float LookT = Orbit.LookBlendStartAlpha > 0.f ? FMath::SmoothStep(Orbit.LookBlendStartAlpha, 1.f, T) : T;
	const float LookBlend = FMath::Lerp(Orbit.StartLookBlend, Orbit.EndLookBlend, LookT);
	// 끝난 뒤 더 돈 만큼 먼 점도 함께 돌려, 원경 구도가 유지된 채 천천히 돌게 한다.
	const FVector FarLook = Orbit.Pivot + FRotator(0.f, ExtraYaw, 0.f).RotateVector(Orbit.FarLookPoint - Orbit.Pivot);
	const FVector Target = FMath::Lerp(NearLook, FarLook, LookBlend);
	const FRotator Rotation = (Target - Location).GetSafeNormal().Rotation();

	SetView(Location, Rotation, FMath::Lerp(Orbit.StartFOV, Orbit.EndFOV, T));
}
