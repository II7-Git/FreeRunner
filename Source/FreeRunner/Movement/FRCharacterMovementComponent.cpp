// Copyright Epic Games, Inc. All Rights Reserved.

#include "Movement/FRCharacterMovementComponent.h"
#include "Core/FRLogChannels.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"

namespace FRWallRunUp
{
	/** 벽 윗면을 찾을 때 벽 안쪽으로 들어가 내려찍는 거리 (cm). */
	constexpr float LedgeProbeDepth = 10.f;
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
	/** 오르기를 시작할 때 벽까지 다가가는 최소 속도 (cm/s). 거의 멈춘 채 시작해도 벽에 금방 붙는다. */
	constexpr float MinApproachSpeed = 300.f;
	/** 샘플 잡기가 끝난 뒤 캡슐 표면과 벽 사이가 이 안이어야 다시 올린다 (cm). 멀면 이미 벽에서 떨어진 것. */
	constexpr float RemountMaxWallGap = 60.f;
	/** 다시 올리기 판정을 이 시간 안의 PhysFalling에서만 쓴다 (초). 샘플이 Walking을 거쳐 Falling으로 바꾸는 경우 포함. */
	constexpr float RemountPendingTime = 0.3f;
	const TCHAR* DefaultLedgeActorClass =
		TEXT("/Game/Levels/LevelPrototyping/LevelBlock_Traversable.LevelBlock_Traversable_C");
}

namespace FRWallAction
{
	/** 법선이 이만큼(내적) 같고 */
	constexpr float SameWallMinNormalDot = 0.98f;
	/** 면 사이 거리가 이 안이면 다른 액터라도 같은 벽으로 본다 (cm). 건물 본체·캡·난간이 같은 면에 쌓인 경우. */
	constexpr float SameWallMaxPlaneDistance = 30.f;
}

namespace FRAirSteer
{
	/** 이보다 느린 수평 속도는 방향이 의미 없으므로 틀지 않고 가속만 한다 (cm/s). */
	constexpr float MinSteerSpeed = 50.f;
}

namespace FRWallRun
{
	/** 머리·발 높이 확인 트레이스를 캡슐 끝에서 안쪽으로 들이는 거리 (cm). */
	constexpr float CoverageInset = 10.f;
	/** 머리·발 높이 확인 트레이스를 벽 거리보다 더 쏘는 여유 (cm). */
	constexpr float CoverageTolerance = 20.f;
	/** 발밑 이 거리 안에 바닥이 있으면 벽 달리기를 미룬다 (cm). 점프로 이만큼 뜬 뒤 붙어야 건너편 옥상에 닿는 높이가 나온다. */
	constexpr float MinRunHeightAboveFloor = 50.f;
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
	NoWallRunTag = FRTags::NoWallRun();
	// 샘플 Traversal 블록. 다른 가장자리 액터를 쓰려면 BP_FRRunner의 이동 컴포넌트에서 바꾼다.
	LedgeActorClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRWallRunUp::DefaultLedgeActorClass));
}

void UFRCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	EnsureWallQueryParams();
	if (!CachedLedgeActorClass && !LedgeActorClass.IsNull())
	{
		// 첫 벽 오르기 도중 동기 로드로 프레임이 튀지 않도록 시작 시 미리 로드한다.
		CachedLedgeActorClass = LedgeActorClass.LoadSynchronous();
	}
	CosWallClimbMaxCameraAngle = FMath::Cos(FMath::DegreesToRadians(WallClimbMaxCameraAngle));
	CosWallRunMaxCameraAngle = FMath::Cos(FMath::DegreesToRadians(WallRunMaxCameraAngle));
	FMath::SinCos(&SinAirMaxTurnAngle, &CosAirMaxTurnAngle, FMath::DegreesToRadians(AirMaxTurnAngle));
}

void UFRCharacterMovementComponent::TickComponent(
	float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 엘리베이터처럼 Tick에서 옮기는 메시는 컴포넌트 속도가 0이라, 위치 변화로 직접 잰다.
	const UPrimitiveComponent* Base = CharacterOwner ? CharacterOwner->GetMovementBase() : nullptr;
	const FVector BaseLocation = IsValid(Base) ? Base->GetComponentLocation() : FVector::ZeroVector;
	MovingBaseSpeed = (IsValid(Base) && Base == LastMovementBase.Get() && DeltaTime > KINDA_SMALL_NUMBER)
		? static_cast<float>(FVector::Dist(BaseLocation, LastMovementBaseLocation)) / DeltaTime
		: 0.f;
	LastMovementBase = Base;
	LastMovementBaseLocation = BaseLocation;
	bOnMovingBase = MovingBaseSpeed > MovingBaseSpeedThreshold;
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
	if (DeltaTime < MIN_TICK_TIME || !CharacterOwner || !UpdatedComponent)
	{
		return;
	}

	WallRunUpElapsed += DeltaTime;
	const float Climbed = GetFeetZ() - WallRunUpProfileStartZ;
	const float Alpha =
		WallRunUpProfileHeight > KINDA_SMALL_NUMBER ? FMath::Clamp(Climbed / WallRunUpProfileHeight, 0.f, 1.f) : 1.f;
	const float UpSpeed = FMath::Lerp(WallRunUpProfileStartSpeed, RunUpEndSpeed, Alpha);

	// 벽까지 남은 거리. 닿기 전에는 달려온 속도로 벽에 다가가고, 닿은 뒤에는 붙어 있을 만큼만 민다.
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float GapToWall =
		FVector::DotProduct(UpdatedComponent->GetComponentLocation() - WallRunUpWallPoint, WallRunUpNormal) - Radius;
	const bool bTouchingWall = GapToWall <= FRWallRunUp::TouchTolerance;
	const float TowardWallSpeed =
		bTouchingWall ? FRWallRunUp::WallStickSpeed : FMath::Max(WallRunUpApproachSpeed, FRWallRunUp::WallStickSpeed);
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
	const float ClimbLimit = MaxClimbHeight + (bWallClimbBoostUsed ? ClimbBoostHeight : 0.f);
	if (GetFeetZ() - WallRunUpStartFeetZ >= ClimbLimit || WallRunUpElapsed >= MaxRunUpDuration)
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
	if (World->LineTraceSingleByChannel(
			HandHit, HandStart, HandStart - WallRunUpNormal * ReachLength, ECC_Visibility, WallQueryParams) &&
		IsWallSurface(HandHit))
	{
		return ELedgeCheck::Continue;
	}

	// 2) 벽이 끝났다: 벽면 바로 안쪽(LedgeProbeDepth)에서 내려찍어 윗면을 찾는다.
	// 지붕 끝 난간처럼 얇은 벽(20cm)도 잡도록, 고정 거리 대신 지금 벽면까지의 거리를 기준으로 찍는다.
	const float GapToWall = FMath::Max(FVector::DotProduct(Center - WallRunUpWallPoint, WallRunUpNormal) - Radius, 0.f);
	const FVector ProbeXY = HandStart - WallRunUpNormal * (Radius + GapToWall + FRWallRunUp::LedgeProbeDepth);
	const FVector ProbeStart(ProbeXY.X, ProbeXY.Y, HandZ + FRWallRunUp::LedgeProbeMargin);
	const FVector ProbeEnd(ProbeXY.X, ProbeXY.Y, HandZ - FRWallRunUp::LedgeProbeMargin);
	FHitResult LedgeHit;
	if (!World->LineTraceSingleByChannel(LedgeHit, ProbeStart, ProbeEnd, ECC_Visibility, WallQueryParams) ||
		!IsWalkable(LedgeHit))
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
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 가장자리가 Traversal 블록이 아님 (%s)"),
			*GetNameSafe(LedgeActor));
		return ELedgeCheck::Failed;
	}
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 가장자리 도달 (오른 높이 %.0fcm)"),
		GetFeetZ() - WallRunUpStartFeetZ);
	LastLedgeTop = LedgeHit.ImpactPoint;
	LastLedgeWallNormal = WallRunUpNormal;
	return ELedgeCheck::Reached;
}

void UFRCharacterMovementComponent::EndWallRunUp(bool bReachedLedge)
{
	// OnMovementModeChanged에서 종료 이벤트를 보낼 때 결과를 함께 넘긴다.
	bWallRunUpReachedLedge = bReachedLedge;
	SetMovementMode(MOVE_Falling);
	if (bReachedLedge)
	{
		LedgeCatchTime = GetWorld()->GetTimeSeconds();
		Velocity = FVector(0.f, 0.f, FMath::Max(Velocity.Z * 0.5f, FRWallRunUp::LedgeHandoffUpSpeed));
		RememberAirLaunchDirection();
		OnWallRunUpReachedLedge.Broadcast();
	}
	else
	{
		Velocity = WallRunUpNormal * PushOffSpeed;
		// OnMovementModeChanged는 벽 쪽 속도(WallStickSpeed)일 때 기준 방향을 잡았으므로, 밀어낸 속도로 다시 맞춘다.
		RememberAirLaunchDirection();
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 가장자리에 닿지 못하고 떨어짐"));
	}
}

void UFRCharacterMovementComponent::EnsureWallQueryParams()
{
	if (!bWallQueryParamsReady && CharacterOwner)
	{
		WallQueryParams = FCollisionQueryParams(SCENE_QUERY_STAT(FRWallAction), false, CharacterOwner);
		bWallQueryParamsReady = true;
	}
}

bool UFRCharacterMovementComponent::CanUseWall(const FHitResult& Hit) const
{
	const AActor* Wall = Hit.GetActor();
	return IsWallSurface(Hit) && IsValid(Wall) && !IsNoWallActionHit(Hit) && !WasWallUsed(Hit);
}

bool UFRCharacterMovementComponent::IsNoWallActionHit(const FHitResult& Hit) const
{
	// 옥상 오브젝트의 일반 조각은 자식 액터가 아니라 한 액터의 충돌 상자 ISM이라 컴포넌트 태그로 구분한다.
	const AActor* Actor = Hit.GetActor();
	const UPrimitiveComponent* Component = Hit.GetComponent();
	return (IsValid(Actor) && Actor->ActorHasTag(NoWallRunTag)) ||
		(IsValid(Component) && Component->ComponentHasTag(NoWallRunTag));
}

bool UFRCharacterMovementComponent::WasWallUsed(const FHitResult& Hit) const
{
	if (LastWallActor.IsValid() && LastWallActor.Get() == Hit.GetActor())
	{
		return true;
	}
	if (!bHasLastWall)
	{
		return false;
	}
	const FVector Normal = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
	return FVector::DotProduct(Normal, LastWallNormal) >= FRWallAction::SameWallMinNormalDot &&
		FMath::Abs(FVector::DotProduct(Hit.ImpactPoint - LastWallPoint, LastWallNormal)) <=
		FRWallAction::SameWallMaxPlaneDistance;
}

void UFRCharacterMovementComponent::RememberWall(const FHitResult& WallHit)
{
	LastWallActor = WallHit.GetActor();
	LastWallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	LastWallPoint = WallHit.ImpactPoint;
	bHasLastWall = true;
}

float UFRCharacterMovementComponent::GetGapToWall(const FHitResult& Hit) const
{
	const FVector WallNormal = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f).GetSafeNormal();
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	return FVector::DotProduct(UpdatedComponent->GetComponentLocation() - Hit.ImpactPoint, WallNormal) - Radius;
}

bool UFRCharacterMovementComponent::FindNearestWall(
	const FVector& Forward, const FVector& InputDir, float MaxGap, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const float TraceLength = Radius + MaxGap;

	// 입력 방향과 진행 방향의 좌우를 본다. 벽과 나란히 날아가도(입력·속도가 벽을 향하지 않아도) 옆 벽을 놓치지 않는다.
	// 입력 방향이 좌/우 방향과 거의 같으면 중복 트레이스를 건너뛴다.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	FVector Dirs[3];
	int32 DirCount = 0;
	if (!InputDir.IsNearlyZero())
	{
		Dirs[DirCount++] = InputDir;
	}
	constexpr float DuplicateDirDot = 0.99f;
	if (!Right.IsNearlyZero())
	{
		if (DirCount == 0 || FVector::DotProduct(InputDir, Right) < DuplicateDirDot)
		{
			Dirs[DirCount++] = Right;
		}
		if (DirCount == 0 || FVector::DotProduct(InputDir, -Right) < DuplicateDirDot)
		{
			Dirs[DirCount++] = -Right;
		}
	}

	bool bFound = false;
	float BestGap = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < DirCount; ++Index)
	{
		const FVector& Dir = Dirs[Index];
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(
				Hit, Center, Center + Dir * TraceLength, ECC_Visibility, WallQueryParams) ||
			!CanUseWall(Hit))
		{
			continue;
		}
		const float Gap = GetGapToWall(Hit);
		if (Gap <= MaxGap && Gap < BestGap)
		{
			BestGap = Gap;
			OutHit = Hit;
			bFound = true;
		}
	}
	return bFound;
}

bool UFRCharacterMovementComponent::HasWallRunCoverage(const FHitResult& WallHit) const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const FVector WallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();

	// 머리와 발 높이 모두 벽이어야 옆으로 달린다 (낮은 난간·짧은 기둥·벽 윗부분에서는 벽 동작을 하지 않는다).
	const float CoverLength = Radius + FMath::Max(GetGapToWall(WallHit), 0.f) + FRWallRun::CoverageTolerance;
	const float CoverZ[] = {
		Center.Z + HalfHeight - FRWallRun::CoverageInset, Center.Z - HalfHeight + FRWallRun::CoverageInset};
	for (const float Z : CoverZ)
	{
		FHitResult CoverHit;
		const FVector Start(Center.X, Center.Y, Z);
		if (!World->LineTraceSingleByChannel(
				CoverHit, Start, Start - WallNormal * CoverLength, ECC_Visibility, WallQueryParams) ||
			!IsWallSurface(CoverHit))
		{
			return false;
		}
	}
	return true;
}

bool UFRCharacterMovementComponent::IsFloorWithin(float Distance) const
{
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const FVector Feet(Center.X, Center.Y, GetFeetZ());
	FHitResult FloorHit;
	return GetWorld()->LineTraceSingleByChannel(
		FloorHit, Feet, Feet - FVector(0.f, 0.f, Distance), ECC_Visibility, WallQueryParams);
}

FVector UFRCharacterMovementComponent::GetCameraForward2D() const
{
	// GASP 카메라는 컨트롤 회전을 따른다. 컨트롤러가 없으면(AI·테스트) 캐릭터가 보는 방향을 쓴다.
	const AController* Controller = CharacterOwner->GetController();
	const float Yaw = Controller ? Controller->GetControlRotation().Yaw : CharacterOwner->GetActorRotation().Yaw;
	return FRotator(0.f, Yaw, 0.f).Vector();
}

bool UFRCharacterMovementComponent::TryStartWallAction(bool bFromJumpInput)
{
	const bool bHadImpact = bHasPendingWallImpact;
	bHasPendingWallImpact = false;

	if (!CharacterOwner || !UpdatedComponent || IsWallRunningUp() || IsWallRunning())
	{
		return false;
	}

	// 땅에서는 점프 키로만, 공중에서는 닿으면 자동으로. 너무 빨리 떨어지는 중이면 붙지 않는다.
	const bool bOnGround = IsMovingOnGround();
	if (bOnGround ? !bFromJumpInput : (!IsFalling() || Velocity.Z < -MaxWallActionFallSpeed))
	{
		return false;
	}

	// 이동 입력이 있어야 한다. 입력을 놓은 채 벽 옆으로 떨어질 때는 붙지 않는다.
	const FVector Input2D = FVector(Acceleration.X, Acceleration.Y, 0.f).GetSafeNormal();
	if (Input2D.IsNearlyZero())
	{
		return false;
	}
	EnsureWallQueryParams();

	const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.f);
	const FVector Forward =
		HorizontalVelocity.SizeSquared() > KINDA_SMALL_NUMBER ? HorizontalVelocity.GetSafeNormal() : Input2D;
	const float MaxGap = bOnGround ? GroundWallActionDistance : AirWallContactDistance;

	// 이번 이동에서 캡슐이 부딪힌 벽을 먼저 쓰고, 없으면 가까운 벽을 찾는다.
	FHitResult WallHit;
	bool bFound = bHadImpact && CanUseWall(PendingWallImpact);
	if (bFound)
	{
		WallHit = PendingWallImpact;
	}
	else
	{
		bFound = FindNearestWall(Forward, Input2D, MaxGap, WallHit);
	}
	if (!bFound)
	{
		return false;
	}

	const FVector WallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (FVector::DotProduct(Input2D, WallNormal) >= WallRunReleaseInputDot)
	{
		return false;
	}

	// 카메라가 벽을 정면에 가깝게 보면 오르고, 옆에서 보면 그 방향으로 달린다. 벽을 등지면 아무것도 하지 않는다.
	// 코사인은 0~180도에서 단조 감소하므로 내적 비교로 Acos를 피한다.
	const FVector CameraForward = GetCameraForward2D();
	const float CameraDot = FVector::DotProduct(CameraForward, -WallNormal);
	if (CameraDot < CosWallRunMaxCameraAngle)
	{
		return false;
	}
	bool bStartWallRun = false;
	if (CameraDot < CosWallClimbMaxCameraAngle)
	{
		// 바닥 바로 위에서 붙으면 낮게 달리다 끝나므로, 먼저 일반 점프로 떠오른 뒤(MinRunHeightAboveFloor) 다음 프레임에 판정한다.
		// 땅에서 false를 돌려주면 캐릭터가 일반 점프를 한다. 발 높이 판정보다 먼저 해야, 아래가 비어 있는 벽
		// (기둥 위 광고판 등)에서 뛰자마자 발 높이가 벽이 아니라는 이유로 오르기로 바뀌지 않는다.
		if (bOnGround || IsFloorWithin(FRWallRun::MinRunHeightAboveFloor))
		{
			return false;
		}
		// 머리나 발 높이가 벽이 아니면(벽 윗부분·낮은 난간에 옆으로 닿음) 아무것도 하지 않는다.
		// 예전에는 오르기로 넘겼는데, 옆으로 달리던 중 갑자기 벽을 타고 올라 가장자리를 잡는 것이 어색했다 (2026-12-07).
		if (!HasWallRunCoverage(WallHit))
		{
			return false;
		}
		bStartWallRun = true;
	}
	if (bStartWallRun)
	{
		StartWallRun(WallHit, CameraForward);
	}
	else
	{
		StartWallRunUp(WallHit);
	}
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 동작 시작 (%s, 카메라 각도 %.0f도)"), bOnGround ? TEXT("땅") : TEXT("공중"),
		FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(CameraDot, -1.f, 1.f))));
	return true;
}

void UFRCharacterMovementComponent::StartWallRunUp(const FHitResult& WallHit)
{
	const FVector WallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.f);

	WallRunUpNormal = WallNormal;
	WallRunUpWallPoint = WallHit.ImpactPoint;
	// 느리게 다가와도 벽에 금방 붙도록 최소 접근 속도를 둔다.
	WallRunUpApproachSpeed =
		FMath::Max(FVector::DotProduct(HorizontalVelocity, -WallNormal), FRWallRunUp::MinApproachSpeed);
	WallRunUpStartFeetZ = GetFeetZ();
	WallRunUpElapsed = 0.f;
	WallRunUpProfileStartZ = WallRunUpStartFeetZ;
	WallRunUpProfileStartSpeed = RunUpStartSpeed;
	WallRunUpProfileHeight = MaxClimbHeight;
	bWallClimbBoostUsed = false;
	bWallRunUpReachedLedge = false;
	LedgeCatchTime = -1.f;
	bLedgeRemountPending = false;
	RememberWall(WallHit);
	SetMovementMode(MOVE_Custom, static_cast<uint8>(EFRCustomMovementMode::WallRunUp));
	OnWallRunUpStarted.Broadcast();
}

void UFRCharacterMovementComponent::StartWallRun(const FHitResult& WallHit, const FVector& CameraForward)
{
	const FVector WallNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	const FVector HorizontalVelocity(Velocity.X, Velocity.Y, 0.f);

	WallRunNormal = WallNormal;
	WallRunDirection = FVector::VectorPlaneProject(CameraForward, WallNormal).GetSafeNormal();
	// 언리얼은 Z 위 왼손 좌표계라 Up x Forward가 오른쪽이다. 벽(법선 반대쪽)이 오른쪽에 있으면 Right.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, WallRunDirection);
	WallRunSide = FVector::DotProduct(-WallNormal, Right) >= 0.f ? EFRWallSide::Right : EFRWallSide::Left;
	WallRunSpeed =
		FMath::Clamp(FVector::DotProduct(HorizontalVelocity, WallRunDirection), MinWallRunSpeed, MaxWallRunSpeed);
	WallRunElapsed = 0.f;
	PendingWallRunEndReason = EFRWallRunEndReason::Cancelled;
	RememberWall(WallHit);
	Velocity = WallRunDirection * WallRunSpeed + FVector(0.f, 0.f, WallRunStartUpSpeed);

	SetMovementMode(MOVE_Custom, static_cast<uint8>(EFRCustomMovementMode::WallRun));
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 달리기 시작: %s, 속도 %.0f"),
		WallRunSide == EFRWallSide::Right ? TEXT("오른쪽") : TEXT("왼쪽"), WallRunSpeed);
	OnWallRunStarted.Broadcast(WallRunSide);
}

void UFRCharacterMovementComponent::HandleImpact(const FHitResult& Hit, float TimeSlice, const FVector& MoveDelta)
{
	Super::HandleImpact(Hit, TimeSlice, MoveDelta);
	// 공중에서 부딪힌 벽은 이번 프레임 PhysFalling 끝에서 벽 동작 판정에 쓴다.
	if (IsFalling() && IsWallSurface(Hit))
	{
		PendingWallImpact = Hit;
		bHasPendingWallImpact = true;
	}
}

void UFRCharacterMovementComponent::PhysFalling(float DeltaTime, int32 Iterations)
{
	// 엔진이 CalcVelocity 동안 Acceleration을 AirControl로 줄여 두므로, 원래 입력은 여기서 기억해 둔다.
	AirInputAcceleration = Acceleration;
	// 샘플 잡기가 가장자리 아래에서 끝났으면, 벽 동작(같은 벽 오르기 재시작 -> 윗면 없음으로 낙하) 대신 다시 올린다.
	const bool bRemounted = TryLedgeRemount();
	Super::PhysFalling(DeltaTime, Iterations);
	if (bRemounted)
	{
		bHasPendingWallImpact = false;
	}
	else if (MovementMode == MOVE_Falling)
	{
		TryStartWallAction(false);
	}
	else
	{
		bHasPendingWallImpact = false;
	}
}

void UFRCharacterMovementComponent::PhysWallRun(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME || !CharacterOwner || !UpdatedComponent)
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
		if (Hit.Normal.Z < -FRWallRun::CeilingNormalZ ||
			FVector::DotProduct(HitNormal2D, WallRunDirection) < -FRWallRun::BlockedDot)
		{
			EndWallRun(EFRWallRunEndReason::Blocked);
			return;
		}
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}

	// 벽이 아직 옆에 있는지. 법선이 조금씩 바뀌는 벽(곡면)은 따라가고, 크게 꺾이거나 제외 태그 벽에 닿으면 끝낸다.
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	FHitResult WallHit;
	const FVector TraceEnd = Center - WallRunNormal * (Radius + MaxWallRunDistance);
	if (!GetWorld()->LineTraceSingleByChannel(WallHit, Center, TraceEnd, ECC_Visibility, WallQueryParams) ||
		!IsWallSurface(WallHit))
	{
		EndWallRun(EFRWallRunEndReason::WallEnded);
		return;
	}
	if (IsNoWallActionHit(WallHit))
	{
		EndWallRun(EFRWallRunEndReason::WallEnded);
		return;
	}
	static const float CosMaxNormalChange = FMath::Cos(FMath::DegreesToRadians(FRWallRun::MaxNormalChangeDeg));
	const FVector NewNormal = FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal();
	if (FVector::DotProduct(NewNormal, WallRunNormal) < CosMaxNormalChange)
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
		RememberAirLaunchDirection();
	}
}

bool UFRCharacterMovementComponent::CanWallJump() const
{
	if (IsWallRunning())
	{
		return true;
	}
	return IsFalling() && WallRunEndTime >= 0.f && GetWorld()->GetTimeSeconds() - WallRunEndTime <= WallJumpGraceTime;
}

bool UFRCharacterMovementComponent::ShouldJumpBypassSampleTraversal() const
{
	if (CanWallJump())
	{
		return true;
	}
	return LastWallJumpTime >= 0.f && GetWorld()->GetTimeSeconds() - LastWallJumpTime <= WallJumpTraversalBlockTime;
}

bool UFRCharacterMovementComponent::TryWallJump()
{
	if (!CanWallJump())
	{
		return false;
	}
	// 벽 달리기가 막 끝난 뒤(이미 공중)라면 마지막 벽 방향·속도로 찬다.
	if (IsWallRunning())
	{
		PendingWallRunEndReason = EFRWallRunEndReason::Jumped;
		SetMovementMode(MOVE_Falling);
	}
	WallRunEndTime = -1.f;
	LastWallJumpTime = GetWorld()->GetTimeSeconds();
	// 벽에서 떨어지는 속도는 그대로 두고, 수평 속도 합이 상한을 넘으면 벽을 따라가는 속도를 줄인다.
	// 연속 벽 점프로 속도가 쌓여 기본 점프보다 멀리 뛰는 것을 막는다.
	const float AwaySpeed = FMath::Min(WallJumpAwaySpeed, WallJumpMaxHorizontalSpeed);
	const float MaxAlongSpeed =
		FMath::Sqrt(FMath::Max(FMath::Square(WallJumpMaxHorizontalSpeed) - FMath::Square(AwaySpeed), 0.f));
	const float AlongSpeed = FMath::Min(WallRunSpeed, MaxAlongSpeed);
	Velocity = WallRunDirection * AlongSpeed + WallRunNormal * AwaySpeed + FVector(0.f, 0.f, WallJumpUpSpeed);
	bAirSteerBlockedUntilLanded = true;
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 차고 점프: 수평 %.0f"), FVector(Velocity.X, Velocity.Y, 0.f).Size());
	OnWallJumped.Broadcast();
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

bool UFRCharacterMovementComponent::TryWallClimbBoost()
{
	if (!IsWallRunningUp() || bWallClimbBoostUsed)
	{
		return false;
	}
	// 현재 위치에서 새 상승 곡선을 시작하고, 오를 수 있는 높이를 늘린다. 가장자리 판정·잡기 연결은 그대로 쓴다.
	bWallClimbBoostUsed = true;
	const float FeetZ = GetFeetZ();
	WallRunUpProfileStartZ = FeetZ;
	WallRunUpProfileStartSpeed = ClimbBoostSpeed;
	WallRunUpProfileHeight =
		FMath::Max(WallRunUpStartFeetZ + MaxClimbHeight + ClimbBoostHeight - FeetZ, KINDA_SMALL_NUMBER);
	WallRunUpElapsed = 0.f;
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 박차기 (오른 높이 %.0fcm)"), FeetZ - WallRunUpStartFeetZ);
	OnWallRunUpBoosted.Broadcast();
	return true;
}

bool UFRCharacterMovementComponent::TryLedgeMountFallback()
{
	if (!IsFalling() || LastLedgeWallNormal.IsNearlyZero())
	{
		return false;
	}
	// 발이 가장자리 위 여유 높이에 닿을 만큼의 위쪽 속도 (v = sqrt(2 g h)).
	const float Rise = FMath::Max(LastLedgeTop.Z + LedgeMountClearance - GetFeetZ(), 0.f);
	const float UpSpeed = FMath::Sqrt(2.f * FMath::Abs(GetGravityZ()) * Rise);
	Velocity = -LastLedgeWallNormal * LedgeMountForwardSpeed + FVector(0.f, 0.f, UpSpeed);
	SuppressAirSteering();
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 샘플 올라서기 실패 -> 보조 올라서기 (위 %.0f)"), UpSpeed);
	// 보조 올라서기로 넘어갔으므로 이 가장자리의 샘플 잡기는 더 지켜보지 않는다.
	LedgeCatchTime = -1.f;
	bLedgeRemountPending = false;
	return true;
}

bool UFRCharacterMovementComponent::IsBelowCaughtLedge() const
{
	if (!CharacterOwner || !UpdatedComponent || LastLedgeWallNormal.IsNearlyZero())
	{
		return false;
	}
	const float Shortfall = LastLedgeTop.Z - GetFeetZ();
	if (Shortfall < LedgeRemountMinShortfall || Shortfall > LedgeRemountMaxShortfall)
	{
		return false;
	}
	// 가장자리 지점(벽면 바로 안쪽)에서 벽 바깥쪽으로 잰 캡슐 중심 거리. 벽에 붙어 있으면 대략 캡슐 반지름이다.
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float OutDistance =
		FVector::DotProduct(UpdatedComponent->GetComponentLocation() - LastLedgeTop, LastLedgeWallNormal);
	return OutDistance >= 0.f && OutDistance <= Radius + FRWallRunUp::LedgeProbeDepth + FRWallRunUp::RemountMaxWallGap;
}

bool UFRCharacterMovementComponent::TryLedgeRemount()
{
	if (!bLedgeRemountPending)
	{
		return false;
	}
	bLedgeRemountPending = false;
	const bool bInTime = GetWorld()->GetTimeSeconds() - LedgeCatchTime <= FRWallRunUp::RemountPendingTime;
	LedgeCatchTime = -1.f;
	if (!bInTime || !IsBelowCaughtLedge())
	{
		return false;
	}
	UE_LOG(LogFRMovement, Verbose, TEXT("벽 타고 오르기: 샘플 잡기가 가장자리 %.0fcm 아래에서 끝남 -> 다시 올림"),
		LastLedgeTop.Z - GetFeetZ());
	if (!TryLedgeMountFallback())
	{
		return false;
	}
	// 샘플이 끝나며 잠깐 Walking을 거치면 쓴 벽 기억이 지워진다. 같은 벽에 다시 붙어 오르기를 시작하지 않게 다시 기억한다.
	LastWallNormal = LastLedgeWallNormal;
	LastWallPoint = LastLedgeTop;
	bHasLastWall = true;
	OnLedgeRemounted.Broadcast();
	return true;
}

bool UFRCharacterMovementComponent::LaunchParapetJump(const FVector& Direction)
{
	const FVector Dir = Direction.GetSafeNormal2D();
	if (!CharacterOwner || Dir.IsNearlyZero())
	{
		return false;
	}
	const float Forward = FMath::Clamp(PreTraversalGroundSpeed, ParapetJumpMinForwardSpeed, ParapetJumpMaxForwardSpeed);
	// 일부러 몽타주를 끊고 뛰는 것이므로 샘플 잡기 실패로 보고 다시 올리지 않는다.
	LedgeCatchTime = -1.f;
	bLedgeRemountPending = false;
	SetMovementMode(MOVE_Falling);
	Velocity = Dir * Forward + FVector(0.f, 0.f, ParapetJumpUpSpeed);
	SuppressAirSteering();
	UE_LOG(LogFRMovement, Verbose, TEXT("난간 박차기 점프: 앞 %.0f, 위 %.0f (Traversal 직전 속도 %.0f)"), Forward,
		ParapetJumpUpSpeed, PreTraversalGroundSpeed);
	OnParapetJumped.Broadcast();
	return true;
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
	if (Velocity.SizeSquared2D() < FMath::Square(MinSlideStartSpeed))
	{
		return false;
	}

	bIsSliding = true;
	bSlideCoverFound = false;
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

void UFRCharacterMovementComponent::CheckSlideCover()
{
	// 찾은 뒤에는 트레이스하지 않으므로 슬라이딩 한 번에 길어야 1초 남짓, 프레임마다 짧은 선 하나다.
	if (bSlideCoverFound || !UpdatedComponent || SlideCoverCheckHeight <= 0.f)
	{
		return;
	}
	EnsureWallQueryParams();
	const FVector Center = UpdatedComponent->GetComponentLocation();
	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Top(Center.X, Center.Y, Center.Z - HalfHeight + SlideCoverCheckHeight);
	FHitResult CoverHit;
	if (GetWorld()->LineTraceSingleByChannel(CoverHit, Center, Top, ECC_Visibility, WallQueryParams) &&
		CoverHit.GetComponent())
	{
		bSlideCoverFound = true;
		UE_LOG(LogFRMovement, Verbose, TEXT("슬라이딩: 머리 위 %s 밑을 지남"), *GetNameSafe(CoverHit.GetActor()));
		OnSlideUnderCover.Broadcast(CoverHit.GetComponent());
	}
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

bool UFRCharacterMovementComponent::ShouldUseAirSteering() const
{
	return bUseAirSteering && MovementMode == MOVE_Falling && !HasAnimRootMotion();
}

void UFRCharacterMovementComponent::SuppressAirSteering()
{
	if (const UWorld* World = GetWorld())
	{
		AirSteerResumeTime = World->GetTimeSeconds() + AirSteerDelayAfterLaunch;
	}
	// 발사형 점프는 모드를 Falling으로 바꾼 뒤 속도를 넣으므로, 기준 방향을 발사 속도로 다시 잡는다.
	RememberAirLaunchDirection();
}

void UFRCharacterMovementComponent::RememberAirLaunchDirection()
{
	const FVector Horizontal(Velocity.X, Velocity.Y, 0.f);
	bHasAirLaunchDirection = Horizontal.SizeSquared() > FMath::Square(FRAirSteer::MinSteerSpeed);
	AirLaunchDirection = bHasAirLaunchDirection ? Horizontal.GetSafeNormal() : FVector::ZeroVector;
}

FVector UFRCharacterMovementComponent::ClampToAirTurnLimit(const FVector& Dir) const
{
	if (!bHasAirLaunchDirection)
	{
		return Dir;
	}
	const float Dot = FVector::DotProduct(Dir, AirLaunchDirection);
	if (Dot >= CosAirMaxTurnAngle)
	{
		return Dir;
	}
	// 기준 방향(수평 단위 벡터)에서 같은 쪽(좌/우)으로 최대 각도만큼만 Z축 회전한다.
	const float SinAngle =
		FVector::CrossProduct(AirLaunchDirection, Dir).Z >= 0.f ? SinAirMaxTurnAngle : -SinAirMaxTurnAngle;
	return FVector(AirLaunchDirection.X * CosAirMaxTurnAngle - AirLaunchDirection.Y * SinAngle,
		AirLaunchDirection.X * SinAngle + AirLaunchDirection.Y * CosAirMaxTurnAngle, 0.f);
}

void UFRCharacterMovementComponent::ApplyAirSteering(float DeltaTime)
{
	const FVector Input(AirInputAcceleration.X, AirInputAcceleration.Y, 0.f);
	const float MaxAccel = GetMaxAcceleration();
	const float InputAmount = MaxAccel > KINDA_SMALL_NUMBER ? FMath::Clamp(Input.Size() / MaxAccel, 0.f, 1.f) : 0.f;
	if (InputAmount <= KINDA_SMALL_NUMBER)
	{
		// 입력이 없으면 공중 속도를 그대로 둔다 (엔진과 같이 공중 마찰 없음).
		return;
	}
	const FVector InputDir = Input.GetSafeNormal();

	FVector Horizontal(Velocity.X, Velocity.Y, 0.f);
	float Speed = Horizontal.Size();
	bool bBraking = false;
	if (Speed > FRAirSteer::MinSteerSpeed)
	{
		FVector Dir = Horizontal / Speed;
		if (FVector::DotProduct(Dir, InputDir) <= AirBrakeInputDot)
		{
			// 뒤로 꺾으면 돌아서 날아가지 않고 멈추는 쪽으로만 쓴다.
			bBraking = true;
			Speed = FMath::Max(Speed - AirBrakeDecel * InputAmount * DeltaTime, 0.f);
		}
		else
		{
			Dir = ClampToAirTurnLimit(
				FMath::VInterpNormalRotationTo(Dir, InputDir, DeltaTime, AirSteerRate * InputAmount));
		}
		Horizontal = Dir * Speed;
	}
	else
	{
		// 거의 멈췄으면(제자리 점프, 뒤로 꺾어 멈춤) 기준 방향을 비워 새로 움직이는 방향을 기준으로 삼는다.
		bHasAirLaunchDirection = false;
	}

	// 느린 점프만 진행 속도까지 조금 가속한다. 빠르게 뛴 점프의 비거리는 늘리지 않는다.
	if (!bBraking && Speed < AirAccelSpeedLimit)
	{
		Horizontal += InputDir * (AirAccel * InputAmount * DeltaTime);
		Horizontal = Horizontal.GetClampedToMaxSize(AirAccelSpeedLimit);
		const float NewSpeed = Horizontal.Size();
		if (NewSpeed > FRAirSteer::MinSteerSpeed)
		{
			if (!bHasAirLaunchDirection)
			{
				AirLaunchDirection = Horizontal / NewSpeed;
				bHasAirLaunchDirection = true;
			}
			Horizontal = ClampToAirTurnLimit(Horizontal / NewSpeed) * NewSpeed;
		}
	}

	Velocity.X = Horizontal.X;
	Velocity.Y = Horizontal.Y;
}

FRotator UFRCharacterMovementComponent::GetDeltaRotation(float DeltaTime) const
{
	if (ShouldUseAirSteering())
	{
		return FRotator(0.f, AirRotationRate * DeltaTime, 0.f);
	}
	return Super::GetDeltaRotation(DeltaTime);
}

void UFRCharacterMovementComponent::CalcVelocity(
	float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (ShouldUseAirSteering())
	{
		// 엔진 AirControl 대신 공중 조향. 발사형 점프 직후에는 아무것도 하지 않아 발사 속도를 지킨다.
		const UWorld* World = GetWorld();
		if (!bAirSteerBlockedUntilLanded && (!World || World->GetTimeSeconds() >= AirSteerResumeTime))
		{
			ApplyAirSteering(DeltaTime);
		}
		return;
	}

	if (!bIsSliding || !IsMovingOnGround() || HasAnimRootMotion())
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}

	SlideElapsed += DeltaTime;
	CheckSlideCover();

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
	const FVector FloorNormal = CurrentFloor.HitResult.ImpactNormal.IsNearlyZero()
		? FVector::UpVector
		: FVector(CurrentFloor.HitResult.ImpactNormal);
	const float SlopeAngle =
		FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(FloorNormal, Direction), -1.f, 1.f))) -
		90.f;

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
		TargetSpeed = FMath::GetMappedRangeValueClamped(
			FVector2D(-ShallowSlopeAngle, -SteepSlopeAngle), FVector2D(ShallowSlopeSpeed, SteepSlopeSpeed), SlopeAngle);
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

	// 착지·벽 동작·Traversal 등 공중을 벗어나면 벽 차고 점프의 조향 금지와 늦은 벽 차고 점프를 푼다.
	if (MovementMode != MOVE_Falling)
	{
		bAirSteerBlockedUntilLanded = false;
		WallRunEndTime = -1.f;
	}
	else if (PreviousMovementMode != MOVE_Falling)
	{
		// 공중에 뜬 순간의 진행 방향이 방향 전환 한계(AirMaxTurnAngle)의 기준이다.
		RememberAirLaunchDirection();
	}

	// 샘플 Traversal은 몽타주를 시작하며 Flying으로 바꾼다. 그 순간의 속도는 아직 달리던 속도다 (난간 박차기 점프에 쓴다).
	if (MovementMode == MOVE_Flying && PreviousMovementMode != MOVE_Flying)
	{
		PreTraversalGroundSpeed = Velocity.Size2D();
	}

	// 벽 타고 오르기가 넘긴 샘플 잡기가 끝났다(Flying을 벗어남). 발이 가장자리 아래에 남았으면 다음 PhysFalling에서 다시 올린다.
	// 샘플은 끝날 때 Walking을 거쳐 바닥이 없으면 Falling이 되므로 둘 다 본다.
	if (PreviousMovementMode == MOVE_Flying && LedgeCatchTime >= 0.f)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		const bool bWatch = Now - LedgeCatchTime <= LedgeRemountWatchTime &&
			(MovementMode == MOVE_Falling || MovementMode == MOVE_Walking) && IsBelowCaughtLedge();
		bLedgeRemountPending = bWatch;
		LedgeCatchTime = bWatch ? Now : -1.f;
	}
	else if (MovementMode == MOVE_Walking && PreviousMovementMode != MOVE_Flying)
	{
		// 다른 경로로 착지했으면 지난 가장자리는 잊는다.
		LedgeCatchTime = -1.f;
		bLedgeRemountPending = false;
	}

	// 어떤 경로로 끝나든(가장자리 도달, 시간 초과, 리스폰, 다른 동작) 한 곳에서 종료를 알린다.
	if (PreviousMovementMode == MOVE_Custom &&
		PreviousCustomMode == static_cast<uint8>(EFRCustomMovementMode::WallRunUp) && !IsWallRunningUp())
	{
		OnWallRunUpEnded.Broadcast(bWallRunUpReachedLedge);
		bWallRunUpReachedLedge = false;
	}
	if (PreviousMovementMode == MOVE_Custom &&
		PreviousCustomMode == static_cast<uint8>(EFRCustomMovementMode::WallRun) && !IsWallRunning())
	{
		UE_LOG(LogFRMovement, Verbose, TEXT("벽 달리기 끝: %s"), *UEnum::GetValueAsString(PendingWallRunEndReason));
		// 벽이 끝났거나 시간이 다 된 순간에 누른 점프도 벽 차고 점프로 받는다 (착지·점프·취소 제외).
		const bool bAllowLateWallJump = MovementMode == MOVE_Falling &&
			PendingWallRunEndReason != EFRWallRunEndReason::Jumped &&
			PendingWallRunEndReason != EFRWallRunEndReason::Landed &&
			PendingWallRunEndReason != EFRWallRunEndReason::Cancelled;
		WallRunEndTime = bAllowLateWallJump ? GetWorld()->GetTimeSeconds() : -1.f;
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
		bHasLastWall = false;
		bHasPendingWallImpact = false;
	}
}
