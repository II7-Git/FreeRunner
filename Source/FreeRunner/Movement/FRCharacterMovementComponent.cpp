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
	/** 손 높이 위아래로 벽 윗면을 찾는 범위 (cm). 한 프레임에 오르는 거리보다 넉넉해야 한다. */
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

namespace FRWallRun
{
	/** 옆·앞 사이로 쏘는 탐색 트레이스 길이 배율. 45도로 쏘므로 옆 거리보다 길어야 한다. */
	constexpr float DiagonalTraceScale = 1.5f;
	/** 머리·발 높이 확인 트레이스를 캡슐 끝에서 안쪽으로 들이는 거리 (cm). */
	constexpr float CoverageInset = 10.f;
	/** 머리·발 높이 확인 트레이스를 벽 거리보다 더 쏘는 여유 (cm). */
	constexpr float CoverageTolerance = 20.f;
	/** 벽 달리기 중 벽에 붙어 있도록 미는 속도 (cm/s). */
	constexpr float WallStickSpeed = 60.f;
	/** 한 프레임에 따라갈 수 있는 벽 법선 변화 (도). 넘으면 벽이 꺾인 것으로 보고 끝낸다. */
	constexpr float MaxNormalChangeDeg = 30.f;
	/** 이 이상 아래를 향한 면에 부딪히면 천장으로 본다 (법선 Z). */
	constexpr float CeilingNormalZ = 0.5f;
	/** 진행 방향과 이만큼 마주 보는 면에 부딪히면 앞이 막힌 것으로 본다 (내적). */
	constexpr float BlockedDot = 0.5f;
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

bool UFRCharacterMovementComponent::IsWallSurface(const FHitResult& Hit) const
{
	return Hit.bBlockingHit && FMath::Abs(Hit.ImpactNormal.Z) <= FRWallRunUp::MaxWallNormalZ;
}

bool UFRCharacterMovementComponent::TryStartWallRunUp()
{
	if (!CharacterOwner || !UpdatedComponent || IsWallRunningUp())
	{
		return false;
	}

	// 땅에서, 또는 공중에서 착지 전 한 번. 이미 빠르게 떨어지는 중이면 붙지 않는다.
	const bool bOnGround = IsMovingOnGround();
	if (!bOnGround)
	{
		if (!bAllowAirborneStart || !IsFalling() || bUsedWallRunUpInAir || Velocity.Z < -MaxAirborneStartFallSpeed)
		{
			return false;
		}
	}

	const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.f);
	if (HorizontalVelocity.Size() < MinEntrySpeed)
	{
		return false;
	}

	UWorld* World = GetWorld();
	const FVector Forward = HorizontalVelocity.GetSafeNormal();
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const float FeetZ = GetFeetZ();
	const float TraceLength = Radius + MaxWallDistance;

	// 시작할 때 한 번만 만들고, 오르는 동안(PhysWallRunUp)은 그대로 재사용한다.
	WallRunUpQueryParams = FCollisionQueryParams(SCENE_QUERY_STAT(FRWallRunUp), false, CharacterOwner);

	// 1) 앞쪽 벽
	FHitResult WallHit;
	if (!World->LineTraceSingleByChannel(WallHit, Center, Center + Forward * TraceLength, ECC_Visibility, WallRunUpQueryParams) || !IsWallSurface(WallHit))
	{
		return false;
	}
	const FVector WallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (FVector::DotProduct(Forward, -WallNormal) < MinFacingDot)
	{
		return false;
	}
	if (LastWallActor.IsValid() && LastWallActor.Get() == WallHit.GetActor())
	{
		return false;
	}

	// 2) 점프로 넘을 수 없을 만큼 높은 벽인지: MinWallHeight 높이에서도 앞이 벽이어야 한다.
	FHitResult HighHit;
	const FVector HighStart(Center.X, Center.Y, FeetZ + MinWallHeight);
	if (!World->LineTraceSingleByChannel(HighHit, HighStart, HighStart - WallNormal * TraceLength, ECC_Visibility, WallRunUpQueryParams) || !IsWallSurface(HighHit))
	{
		return false;
	}

	WallRunUpNormal = WallNormal;
	WallRunUpWallPoint = WallHit.ImpactPoint;
	WallRunUpApproachSpeed = HorizontalVelocity.Size();
	WallRunUpStartFeetZ = FeetZ;
	WallRunUpElapsed = 0.f;
	LastWallActor = WallHit.GetActor();
	bWallRunUpReachedLedge = false;
	bUsedWallRunUpInAir = true;
	SetMovementMode(MOVE_Custom, static_cast<uint8>(EFRCustomMovementMode::WallRunUp));
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기 시작 (%s)"), bOnGround ? TEXT("땅") : TEXT("공중"));
	OnWallRunUpStarted.Broadcast();
	return true;
}

float UFRCharacterMovementComponent::GetFullWallRunUpDuration() const
{
	// 상승 속도가 오른 높이에 비례해 줄어드므로(dh/dt = S - (S-E)h/H) 지수 감소 식으로 시간을 구한다.
	const float StartSpeed = FMath::Max(RunUpStartSpeed, KINDA_SMALL_NUMBER);
	const float EndSpeed = FMath::Max(RunUpEndSpeed, KINDA_SMALL_NUMBER);
	if (FMath::IsNearlyEqual(StartSpeed, EndSpeed))
	{
		return MaxClimbHeight / StartSpeed;
	}
	return MaxClimbHeight / (StartSpeed - EndSpeed) * FMath::Loge(StartSpeed / EndSpeed);
}

void UFRCharacterMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (GetFRCustomMovementMode() == EFRCustomMovementMode::WallRunUp)
	{
		PhysWallRunUp(DeltaTime, Iterations);
		return;
	}
	if (GetFRCustomMovementMode() == EFRCustomMovementMode::WallRun)
	{
		PhysWallRun(DeltaTime, Iterations);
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
	const float Climbed = GetFeetZ() - WallRunUpStartFeetZ;
	const float Alpha = MaxClimbHeight > KINDA_SMALL_NUMBER ? FMath::Clamp(Climbed / MaxClimbHeight, 0.f, 1.f) : 1.f;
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

	// 샘플 잡기 판정은 벽 바로 앞에서만 성공하므로, 벽에 붙은 뒤에만 가장자리를 본다.
	if (bTouchingWall)
	{
		const ELedgeCheck Ledge = CheckWallRunUpLedge();
		if (Ledge != ELedgeCheck::Continue)
		{
			EndWallRunUp(Ledge == ELedgeCheck::Reached);
			return;
		}
	}
	if (GetFeetZ() - WallRunUpStartFeetZ >= MaxClimbHeight || WallRunUpElapsed >= MaxRunUpDuration)
	{
		EndWallRunUp(false);
	}
}

UFRCharacterMovementComponent::ELedgeCheck UFRCharacterMovementComponent::CheckWallRunUpLedge()
{
	UWorld* World = GetWorld();
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const float HandZ = GetFeetZ() + LedgeReachOffset;
	const float ReachLength = Radius + FRWallRunUp::TouchTolerance + FRWallRunUp::LedgeProbeDepth;

	// 1) 손 높이에 아직 벽이 있으면 계속 오른다.
	FHitResult HandHit;
	const FVector HandStart(Center.X, Center.Y, HandZ);
	if (World->LineTraceSingleByChannel(HandHit, HandStart, HandStart - WallRunUpNormal * ReachLength, ECC_Visibility, WallRunUpQueryParams) && IsWallSurface(HandHit))
	{
		return ELedgeCheck::Continue;
	}

	// 2) 벽이 끝났다: 벽 안쪽에서 내려찍어 윗면을 찾는다.
	const FVector ProbeXY = HandStart - WallRunUpNormal * ReachLength;
	const FVector ProbeStart(ProbeXY.X, ProbeXY.Y, HandZ + FRWallRunUp::LedgeProbeMargin);
	const FVector ProbeEnd(ProbeXY.X, ProbeXY.Y, HandZ - FRWallRunUp::LedgeProbeMargin);
	FHitResult LedgeHit;
	if (!World->LineTraceSingleByChannel(LedgeHit, ProbeStart, ProbeEnd, ECC_Visibility, WallRunUpQueryParams) || !IsWalkable(LedgeHit))
	{
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 벽이 끝났지만 올라설 윗면이 없음"));
		return ELedgeCheck::Failed;
	}

	if (!CachedLedgeActorClass)
	{
		CachedLedgeActorClass = LedgeActorClass.LoadSynchronous();
	}
	const AActor* LedgeActor = LedgeHit.GetActor();
	if (CachedLedgeActorClass && !(IsValid(LedgeActor) && LedgeActor->IsA(CachedLedgeActorClass)))
	{
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 가장자리가 Traversal 블록이 아님 (%s)"), *GetNameSafe(LedgeActor));
		return ELedgeCheck::Failed;
	}
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 가장자리 도달 (오른 높이 %.0fcm)"), GetFeetZ() - WallRunUpStartFeetZ);
	return ELedgeCheck::Reached;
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
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 가장자리에 닿지 못하고 떨어짐"));
	}
}

bool UFRCharacterMovementComponent::WasWallRunUsed(const AActor* Wall) const
{
	for (const TWeakObjectPtr<AActor>& Used : UsedWallRunActors)
	{
		if (Used.Get() == Wall)
		{
			return true;
		}
	}
	return false;
}

bool UFRCharacterMovementComponent::FindWallRunWall(const FVector& Forward, EFRWallSide Side, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Center = UpdatedComponent->GetComponentLocation();

	// 언리얼은 Z 위 왼손 좌표계라 Up x Forward가 오른쪽이다.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector SideDir = Side == EFRWallSide::Right ? Right : -Right;

	// 옆과 앞 사이(45도)로 쏴서, 나란한 벽과 비스듬히 다가가는 벽을 트레이스 하나로 찾는다.
	const FVector TraceDir = (SideDir + Forward).GetSafeNormal();
	const float TraceLength = (Radius + MaxWallRunDistance) * FRWallRun::DiagonalTraceScale;
	if (!World->LineTraceSingleByChannel(OutHit, Center, Center + TraceDir * TraceLength, ECC_Visibility, WallRunQueryParams) || !IsWallSurface(OutHit))
	{
		return false;
	}

	const AActor* Wall = OutHit.GetActor();
	if (!IsValid(Wall) || Wall->ActorHasTag(NoWallRunTag) || WasWallRunUsed(Wall))
	{
		return false;
	}

	const FVector WallNormal = FVector(OutHit.ImpactNormal.X, OutHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (FVector::DotProduct(WallNormal, SideDir) >= 0.f)
	{
		return false;
	}

	// 진행 방향과 벽면 사이 각도. 정면에 가까운 벽은 벽 타고 오르기에 맡긴다.
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector::DotProduct(Forward, -WallNormal), -1.f, 1.f)));
	if (AngleDeg < MinWallRunAngle || AngleDeg > MaxWallRunAngle)
	{
		return false;
	}

	const float GapToWall = FVector::DotProduct(Center - OutHit.ImpactPoint, WallNormal) - Radius;
	if (GapToWall > MaxWallRunDistance)
	{
		return false;
	}

	// 머리와 발 높이 모두 벽이어야 한다 (낮은 난간·짧은 기둥 제외).
	const float CoverLength = Radius + GapToWall + FRWallRun::CoverageTolerance;
	const float CoverZ[] = { Center.Z + HalfHeight - FRWallRun::CoverageInset, Center.Z - HalfHeight + FRWallRun::CoverageInset };
	for (const float Z : CoverZ)
	{
		FHitResult CoverHit;
		const FVector Start(Center.X, Center.Y, Z);
		if (!World->LineTraceSingleByChannel(CoverHit, Start, Start - WallNormal * CoverLength, ECC_Visibility, WallRunQueryParams) || !IsWallSurface(CoverHit))
		{
			return false;
		}
	}
	return true;
}

bool UFRCharacterMovementComponent::TryStartWallRun()
{
	if (!CharacterOwner || !UpdatedComponent || !IsFalling())
	{
		return false;
	}

	// 트레이스 전에 값싼 조건부터 거른다 (공중에서 매 프레임 불린다).
	if (Velocity.Z < -MaxWallRunStartFallSpeed)
	{
		return false;
	}
	const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.f);
	if (HorizontalVelocity.SizeSquared() < FMath::Square(MinWallRunSpeed))
	{
		return false;
	}
	const FVector Forward = HorizontalVelocity.GetSafeNormal();
	const FVector Input2D = FVector(Acceleration.X, Acceleration.Y, 0.f).GetSafeNormal();
	if (Input2D.IsNearlyZero() || FVector::DotProduct(Input2D, Forward) < 0.f)
	{
		return false;
	}

	if (!bWallRunQueryParamsReady)
	{
		WallRunQueryParams = FCollisionQueryParams(SCENE_QUERY_STAT(FRWallRun), false, CharacterOwner);
		bWallRunQueryParamsReady = true;
	}

	FHitResult WallHit;
	EFRWallSide Side = EFRWallSide::Right;
	if (!FindWallRunWall(Forward, EFRWallSide::Right, WallHit))
	{
		Side = EFRWallSide::Left;
		if (!FindWallRunWall(Forward, EFRWallSide::Left, WallHit))
		{
			return false;
		}
	}

	// 발밑이 가까우면(점프 직후) 붙지 않는다.
	const FVector Feet(UpdatedComponent->GetComponentLocation().X, UpdatedComponent->GetComponentLocation().Y, GetFeetZ());
	FHitResult FloorHit;
	if (GetWorld()->LineTraceSingleByChannel(FloorHit, Feet, Feet - FVector(0.f, 0.f, MinWallRunHeightAboveFloor), ECC_Visibility, WallRunQueryParams))
	{
		return false;
	}

	WallRunSide = Side;
	WallRunNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	WallRunDirection = FVector::VectorPlaneProject(Forward, WallRunNormal).GetSafeNormal();
	WallRunSpeed = FMath::Clamp(FVector::DotProduct(HorizontalVelocity, WallRunDirection), MinWallRunSpeed, MaxWallRunSpeed);
	WallRunElapsed = 0.f;
	PendingWallRunEndReason = EFRWallRunEndReason::Cancelled;
	UsedWallRunActors.Add(WallHit.GetActor());
	Velocity = WallRunDirection * WallRunSpeed + FVector(0.f, 0.f, WallRunStartUpSpeed);

	SetMovementMode(MOVE_Custom, static_cast<uint8>(EFRCustomMovementMode::WallRun));
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 달리기 시작: %s, 속도 %.0f"), Side == EFRWallSide::Right ? TEXT("오른쪽") : TEXT("왼쪽"), WallRunSpeed);
	OnWallRunStarted.Broadcast(Side);
	return true;
}

void UFRCharacterMovementComponent::PhysFalling(float DeltaTime, int32 Iterations)
{
	Super::PhysFalling(DeltaTime, Iterations);
	if (MovementMode == MOVE_Falling)
	{
		TryStartWallRun();
	}
}

void UFRCharacterMovementComponent::PhysWallRun(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}
	WallRunElapsed += DeltaTime;

	// 입력을 벽 반대쪽으로 꺾으면 스스로 떨어진다.
	const FVector Input2D = FVector(Acceleration.X, Acceleration.Y, 0.f).GetSafeNormal();
	if (!Input2D.IsNearlyZero() && FVector::DotProduct(Input2D, WallRunNormal) >= WallRunReleaseInputDot)
	{
		EndWallRun(EFRWallRunEndReason::Released);
		return;
	}

	const float UpSpeed = Velocity.Z - WallRunGravity * DeltaTime;
	Velocity = WallRunDirection * WallRunSpeed - WallRunNormal * FRWallRun::WallStickSpeed + FVector(0.f, 0.f, UpSpeed);

	const FVector Delta = Velocity * DeltaTime;
	const FRotator Facing(0.f, WallRunDirection.Rotation().Yaw, 0.f);
	FHitResult Hit;
	SafeMoveUpdatedComponent(Delta, Facing, true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		if (IsWalkable(Hit))
		{
			EndWallRun(EFRWallRunEndReason::Landed);
			return;
		}
		const FVector HitNormal2D = FVector(Hit.Normal.X, Hit.Normal.Y, 0.f).GetSafeNormal();
		if (Hit.Normal.Z < -FRWallRun::CeilingNormalZ || FVector::DotProduct(HitNormal2D, WallRunDirection) < -FRWallRun::BlockedDot)
		{
			EndWallRun(EFRWallRunEndReason::Blocked);
			return;
		}
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}

	// 벽이 아직 옆에 있는지. 법선이 조금씩 바뀌는 벽(곡면)은 따라가고, 크게 꺾이면 끝낸다.
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	FHitResult WallHit;
	const FVector TraceEnd = Center - WallRunNormal * (Radius + MaxWallRunDistance);
	if (!GetWorld()->LineTraceSingleByChannel(WallHit, Center, TraceEnd, ECC_Visibility, WallRunQueryParams) || !IsWallSurface(WallHit))
	{
		EndWallRun(EFRWallRunEndReason::WallEnded);
		return;
	}
	const FVector NewNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (FVector::DotProduct(NewNormal, WallRunNormal) < FMath::Cos(FMath::DegreesToRadians(FRWallRun::MaxNormalChangeDeg)))
	{
		EndWallRun(EFRWallRunEndReason::WallEnded);
		return;
	}
	WallRunNormal = NewNormal;
	WallRunDirection = FVector::VectorPlaneProject(WallRunDirection, WallRunNormal).GetSafeNormal();

	if (WallRunElapsed >= MaxWallRunDuration)
	{
		EndWallRun(EFRWallRunEndReason::Timeout);
	}
}

void UFRCharacterMovementComponent::EndWallRun(EFRWallRunEndReason Reason)
{
	// OnMovementModeChanged에서 종료 이벤트에 이유를 실어 보낸다.
	PendingWallRunEndReason = Reason;
	SetMovementMode(MOVE_Falling);
	if (Reason != EFRWallRunEndReason::Landed)
	{
		Velocity += WallRunNormal * WallRunDetachSpeed;
	}
}

bool UFRCharacterMovementComponent::TryWallJump()
{
	if (!IsWallRunning())
	{
		return false;
	}
	PendingWallRunEndReason = EFRWallRunEndReason::Jumped;
	SetMovementMode(MOVE_Falling);
	Velocity = WallRunDirection * WallRunSpeed + WallRunNormal * WallJumpAwaySpeed + FVector(0.f, 0.f, WallJumpUpSpeed);
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 차고 점프"));
	return true;
}

void UFRCharacterMovementComponent::CancelWallRun()
{
	if (IsWallRunning())
	{
		PendingWallRunEndReason = EFRWallRunEndReason::Cancelled;
		SetMovementMode(MOVE_Falling);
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

bool UFRCharacterMovementComponent::TryStartSlide()
{
	if (bIsSliding || !CharacterOwner || !IsMovingOnGround())
	{
		return false;
	}
	if (GetWorld()->GetTimeSeconds() < SlideAvailableTime)
	{
		return false;
	}
	if (FVector(Velocity.X, Velocity.Y, 0.f).Size() < MinSlideStartSpeed)
	{
		return false;
	}

	bIsSliding = true;
	SlideElapsed = 0.f;
	UE_LOG(LogFRMovement, Verbose, TEXT("슬라이딩 시작: 속도 %.0f"), Velocity.Size2D());
	OnSlideChanged.Broadcast(true);
	return true;
}

void UFRCharacterMovementComponent::EndSlide()
{
	if (!bIsSliding)
	{
		return;
	}
	bIsSliding = false;
	SlideAvailableTime = GetWorld()->GetTimeSeconds() + SlideCooldown;
	UE_LOG(LogFRMovement, Verbose, TEXT("슬라이딩 끝: 속도 %.0f"), Velocity.Size2D());
	OnSlideChanged.Broadcast(false);
}

float UFRCharacterMovementComponent::GetMaxSpeed() const
{
	// 샘플 BP가 매 틱 걷기·웅크리기 최대 속도를 다시 넣으므로, 슬라이딩 중에는 여기서 상한을 풀어 준다.
	if (bIsSliding)
	{
		return FMath::Max3(InitialBoostSpeed, SteepSlopeSpeed, static_cast<float>(Velocity.Size2D()));
	}
	return Super::GetMaxSpeed();
}

void UFRCharacterMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (!bIsSliding || !IsMovingOnGround() || HasAnimRootMotion())
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}

	SlideElapsed += DeltaTime;

	const FVector Horizontal(Velocity.X, Velocity.Y, 0.f);
	const float Speed = Horizontal.Size();
	FVector Direction = Horizontal.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	}

	// 입력 방향으로 조금씩만 돌린다.
	const FVector InputDirection = FVector(Acceleration.X, Acceleration.Y, 0.f).GetSafeNormal();
	if (!InputDirection.IsNearlyZero())
	{
		Direction = FMath::VInterpNormalRotationTo(Direction, InputDirection, DeltaTime, SlideSteerRate);
	}

	// 바닥 경사: 진행 방향 기준 내리막이면 음수 (샘플 Mover 슬라이딩과 같은 정의).
	const FVector FloorNormal = CurrentFloor.HitResult.ImpactNormal.IsNearlyZero() ? FVector::UpVector : FVector(CurrentFloor.HitResult.ImpactNormal);
	const float SlopeAngle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(FloorNormal, Direction))) - 90.f;

	float TargetSpeed;
	float Rate;
	if (SlideElapsed < InitialBoostTime)
	{
		TargetSpeed = FMath::Max(InitialBoostSpeed, Speed);
		Rate = InitialBoostAcceleration;
	}
	else if (SlopeAngle > -ShallowSlopeAngle)
	{
		TargetSpeed = FlatGroundSpeed;
		Rate = FlatGroundDeceleration;
	}
	else
	{
		TargetSpeed = FMath::GetMappedRangeValueClamped(FVector2D(-ShallowSlopeAngle, -SteepSlopeAngle), FVector2D(ShallowSlopeSpeed, SteepSlopeSpeed), SlopeAngle);
		Rate = Speed < TargetSpeed ? SlopeAcceleration : FlatGroundDeceleration;
	}

	const float NewSpeed = FMath::FInterpConstantTo(Speed, TargetSpeed, DeltaTime, Rate);
	Velocity = Direction * NewSpeed + FVector(0.f, 0.f, Velocity.Z);

	// 충분히 느려지면 끝내고 일어선다. 머리 위가 막혀 있으면 엔진이 웅크림을 유지한다.
	if (SlideElapsed >= InitialBoostTime && NewSpeed <= SlideEndSpeed)
	{
		EndSlide();
		bWantsToCrouch = false;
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
	if (PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(EFRCustomMovementMode::WallRun) && !IsWallRunning())
	{
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 달리기 끝: %s"), *UEnum::GetValueAsString(PendingWallRunEndReason));
		OnWallRunEnded.Broadcast(PendingWallRunEndReason);
		PendingWallRunEndReason = EFRWallRunEndReason::Cancelled;
	}

	// 땅을 벗어나면(옥상 끝, Traversal, 벽 차고 오르기 등) 슬라이딩을 끝내고 일어선다.
	if (bIsSliding && MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking)
	{
		EndSlide();
		bWantsToCrouch = false;
	}

	// 땅에 서면 다시 벽을 오를 수 있다.
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		LastWallActor.Reset();
		bUsedWallRunUpInAir = false;
		UsedWallRunActors.Reset();
	}
}
