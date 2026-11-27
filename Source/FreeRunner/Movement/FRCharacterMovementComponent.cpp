// Copyright Epic Games, Inc. All Rights Reserved.

#include "Movement/FRCharacterMovementComponent.h"
#include "Core/FRLogChannels.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace FRWallRunUp
{
	/** 벽 윗면을 찾을 때 벽 안쪽으로 들어가 내려찍는 거리 (cm). */
	constexpr float LedgeProbeDepth = 25.f;
	/** 벽 윗면 탐색을 상한보다 조금 위에서 시작한다 (cm). */
	constexpr float LedgeProbeMargin = 50.f;
	/** 이 기울기 이상인 면은 벽으로 보지 않는다 (법선 Z 절댓값). */
	constexpr float MaxWallNormalZ = 0.3f;
	/** 오르는 동안 벽에 붙어 있도록 미는 속도 (cm/s). */
	constexpr float WallStickSpeed = 60.f;
	/** 캡슐 표면과 벽 사이가 이 거리 이하면 벽에 닿은 것으로 본다 (cm). */
	constexpr float TouchTolerance = 15.f;
	/** 가장자리에 닿은 직후 남기는 최소 상승 속도 (cm/s). 샘플 잡기 판정이 공중 상태를 기대한다. */
	constexpr float LedgeHandoffUpSpeed = 150.f;
	const TCHAR* DefaultLedgeActorClass = TEXT("/Game/Levels/LevelPrototyping/LevelBlock_Traversable.LevelBlock_Traversable_C");
}

UFRCharacterMovementComponent::UFRCharacterMovementComponent()
{
	// 샘플 Traversal 블록. 다른 가장자리 액터를 쓰려면 BP_FRRunner의 이동 컴포넌트에서 바꾼다.
	LedgeActorClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRWallRunUp::DefaultLedgeActorClass));
}

EFRCustomMovementMode UFRCharacterMovementComponent::GetFRCustomMovementMode() const
{
	if (MovementMode != MOVE_Custom)
	{
		return EFRCustomMovementMode::None;
	}
	return static_cast<EFRCustomMovementMode>(CustomMovementMode);
}

bool UFRCharacterMovementComponent::IsInFRCustomMovementMode(EFRCustomMovementMode Mode) const
{
	return Mode != EFRCustomMovementMode::None && GetFRCustomMovementMode() == Mode;
}

float UFRCharacterMovementComponent::GetFeetZ() const
{
	const ACharacter* Owner = CharacterOwner;
	const float HalfHeight = Owner ? Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
	return UpdatedComponent->GetComponentLocation().Z - HalfHeight;
}

bool UFRCharacterMovementComponent::TryStartWallRunUp()
{
	if (!CharacterOwner || !UpdatedComponent || !IsMovingOnGround())
	{
		return false;
	}

	const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.f);
	if (HorizontalVelocity.Size() < MinEntrySpeed)
	{
		return false;
	}

	if (!CachedLedgeActorClass)
	{
		CachedLedgeActorClass = LedgeActorClass.LoadSynchronous();
	}

	UWorld* World = GetWorld();
	const FVector Forward = HorizontalVelocity.GetSafeNormal();
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const float FeetZ = GetFeetZ();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRWallRunUp), false, CharacterOwner);

	// 1) 앞쪽 벽
	FHitResult WallHit;
	const FVector WallTraceEnd = Center + Forward * (Radius + MaxWallDistance);
	if (!World->LineTraceSingleByChannel(WallHit, Center, WallTraceEnd, ECC_Visibility, Params))
	{
		return false;
	}
	const FVector WallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (FMath::Abs(WallHit.ImpactNormal.Z) > FRWallRunUp::MaxWallNormalZ || FVector::DotProduct(Forward, -WallNormal) < MinFacingDot)
	{
		return false;
	}
	if (LastWallActor.IsValid() && LastWallActor.Get() == WallHit.GetActor())
	{
		return false;
	}

	// 2) 벽 윗면(가장자리) 높이: 벽 안쪽에서 위에서 아래로 찍는다.
	FHitResult LedgeHit;
	const FVector ProbeXY = WallHit.ImpactPoint - WallNormal * FRWallRunUp::LedgeProbeDepth;
	const FVector ProbeStart(ProbeXY.X, ProbeXY.Y, FeetZ + MaxWallHeight + FRWallRunUp::LedgeProbeMargin);
	const FVector ProbeEnd(ProbeXY.X, ProbeXY.Y, FeetZ + MinWallHeight - FRWallRunUp::LedgeProbeMargin);
	if (!World->LineTraceSingleByChannel(LedgeHit, ProbeStart, ProbeEnd, ECC_Visibility, Params))
	{
		return false;
	}
	const float LedgeHeight = LedgeHit.ImpactPoint.Z - FeetZ;
	if (LedgeHeight < MinWallHeight || LedgeHeight > MaxWallHeight)
	{
		return false;
	}
	if (CachedLedgeActorClass && !(LedgeHit.GetActor() && LedgeHit.GetActor()->IsA(CachedLedgeActorClass)))
	{
		return false;
	}

	WallRunUpNormal = WallNormal;
	WallRunUpWallPoint = WallHit.ImpactPoint;
	WallRunUpApproachSpeed = HorizontalVelocity.Size();
	WallRunUpLedgeZ = LedgeHit.ImpactPoint.Z;
	WallRunUpElapsed = 0.f;
	LastWallActor = WallHit.GetActor();
	bWallRunUpReachedLedge = false;
	SetMovementMode(MOVE_Custom, static_cast<uint8>(EFRCustomMovementMode::WallRunUp));
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 차고 오르기 시작: 가장자리 높이 %.0fcm"), LedgeHeight);
	OnWallRunUpStarted.Broadcast();
	return true;
}

void UFRCharacterMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (GetFRCustomMovementMode() == EFRCustomMovementMode::WallRunUp)
	{
		PhysWallRunUp(DeltaTime, Iterations);
		return;
	}
	Super::PhysCustom(DeltaTime, Iterations);
}

void UFRCharacterMovementComponent::PhysWallRunUp(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	WallRunUpElapsed += DeltaTime;
	const float Alpha = FMath::Clamp(WallRunUpElapsed / MaxRunUpDuration, 0.f, 1.f);
	const float UpSpeed = FMath::Lerp(RunUpStartSpeed, RunUpEndSpeed, Alpha);

	// 벽까지 남은 거리. 닿기 전에는 달려온 속도로 벽에 다가가고, 닿은 뒤에는 붙어 있을 만큼만 민다.
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float GapToWall = FVector::DotProduct(UpdatedComponent->GetComponentLocation() - WallRunUpWallPoint, WallRunUpNormal) - Radius;
	const bool bTouchingWall = GapToWall <= FRWallRunUp::TouchTolerance;
	const float TowardWallSpeed = bTouchingWall ? FRWallRunUp::WallStickSpeed : FMath::Max(WallRunUpApproachSpeed, FRWallRunUp::WallStickSpeed);
	Velocity = FVector(0.f, 0.f, UpSpeed) - WallRunUpNormal * TowardWallSpeed;

	const FVector Delta = Velocity * DeltaTime;
	const FRotator FacingWall(0.f, (-WallRunUpNormal).Rotation().Yaw, 0.f);
	FHitResult Hit;
	SafeMoveUpdatedComponent(Delta, FacingWall, true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}

	// 샘플 잡기 판정은 벽 바로 앞에서만 성공하므로, 벽에 붙은 뒤에만 넘긴다.
	if (bTouchingWall && GetFeetZ() + LedgeReachOffset >= WallRunUpLedgeZ)
	{
		EndWallRunUp(true);
		return;
	}
	if (WallRunUpElapsed >= MaxRunUpDuration)
	{
		EndWallRunUp(false);
	}
}

void UFRCharacterMovementComponent::EndWallRunUp(bool bReachedLedge)
{
	// OnMovementModeChanged에서 종료 이벤트를 보낼 때 결과를 함께 넘긴다.
	bWallRunUpReachedLedge = bReachedLedge;
	SetMovementMode(MOVE_Falling);
	if (bReachedLedge)
	{
		Velocity = FVector(0.f, 0.f, FMath::Max(Velocity.Z * 0.5f, FRWallRunUp::LedgeHandoffUpSpeed));
		OnWallRunUpReachedLedge.Broadcast();
	}
	else
	{
		Velocity = WallRunUpNormal * PushOffSpeed;
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 차고 오르기: 가장자리에 닿지 못함"));
	}
}

void UFRCharacterMovementComponent::CancelWallRunUp()
{
	if (IsWallRunningUp())
	{
		bWallRunUpReachedLedge = false;
		SetMovementMode(MOVE_Falling);
	}
}

void UFRCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	// 어떤 경로로 끝나든(가장자리 도달, 시간 초과, 리스폰, 다른 동작) 한 곳에서 종료를 알린다.
	if (PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(EFRCustomMovementMode::WallRunUp) && !IsWallRunningUp())
	{
		OnWallRunUpEnded.Broadcast(bWallRunUpReachedLedge);
		bWallRunUpReachedLedge = false;
	}

	// 땅에 서면 다시 벽을 오를 수 있다.
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		LastWallActor.Reset();
	}
}
