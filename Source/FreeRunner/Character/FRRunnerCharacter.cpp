// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRRunnerCharacter.h"
#include "Movement/FRCharacterMovementComponent.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "Character/FRMovementFXComponent.h"
#include "Core/FRLogChannels.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "UObject/ConstructorHelpers.h"

namespace FRRunnerCharacter
{
	/** Traversal 장애물 찾기: 발에서 무릎·허리·손 높이 (cm), 앞으로 훑는 거리와 구 반지름 (cm). 시작 순간 한 번만 쓴다. */
	constexpr float TraversalProbeHeights[] = {50.f, 90.f, 150.f};
	constexpr float TraversalProbeLength = 200.f;
	constexpr float TraversalProbeRadius = 15.f;
	/** 이보다 느리면 (cm/s) 속도 방향 대신 몸 방향으로만 장애물을 찾는다. */
	constexpr float TraversalProbeMinSpeed = 100.f;
	/** 리스폰 위치에서 바닥에 끼지 않도록 띄우는 높이. */
	constexpr float RespawnLift = 2.f;
	/** 가장자리 도달 후 샘플 올라서기가 시작됐는지 확인하기까지의 시간 (초). 몇 프레임이면 충분하다. */
	constexpr float SampleMountCheckDelay = 0.05f;
	/** Traversal이 시작된 뒤 이 시간 (초) 안의 점프 입력은 그 Traversal을 시작시킨 입력으로 보고 무시한다. */
	constexpr float ParapetJumpIgnoreAfterStart = 0.1f;
	/** 바닥 확인 트레이스를 발보다 이만큼 위에서 시작한다 (cm). 바닥이 발과 같은 높이여도 잡히도록. */
	constexpr float ParapetJumpProbeLift = 50.f;
	/** 구간이 열리는 시각보다 조금 늦게 확인해 진행률 반올림으로 놓치지 않게 한다 (초). */
	constexpr float ParapetJumpBufferSlack = 0.02f;
	/** 샘플 BP의 입력 상태 변수와 그 bool 멤버 접두사 (걷기 연출이 걷기 상태를 켜는 데 쓴다). */
	const FName SampleInputStateProperty(TEXT("CharacterInputState"));
	const TCHAR* WantsToWalkPrefix = TEXT("WantsToWalk");
	const TCHAR* WantsToSprintPrefix = TEXT("WantsToSprint");
	/** 샘플 달리기 입력. SprintStandAction의 기본값. */
	const TCHAR* DefaultSprintActionPath = TEXT("/Game/Input/IA_Sprint.IA_Sprint");
}

AFRRunnerCharacter::AFRRunnerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFRCharacterMovementComponent>(
		  ACharacter::CharacterMovementComponentName))
{
	// 샘플 BP가 Event Tick으로 이동·카메라를 갱신하므로 캐릭터 Tick은 엔진 기본값(켜짐)을 유지한다.

	// 낙하 연출 화면 효과. 카메라 위치와 상관없이 화면 전체에 걸리도록 범위 없음으로 둔다.
	FallPostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("FallPostProcess"));
	FallPostProcess->SetupAttachment(RootComponent);
	FallPostProcess->bUnbound = true;
	FallPostProcess->BlendWeight = 0.f;

	MovementFeedback = CreateDefaultSubobject<UFRMovementFeedbackComponent>(TEXT("MovementFeedback"));
	MovementFX = CreateDefaultSubobject<UFRMovementFXComponent>(TEXT("MovementFX"));

	static ConstructorHelpers::FObjectFinder<UInputAction> SprintActionFinder(
		FRRunnerCharacter::DefaultSprintActionPath);
	SprintStandAction = SprintActionFinder.Succeeded() ? SprintActionFinder.Object : nullptr;
}

UFRCharacterMovementComponent* AFRRunnerCharacter::GetFRMovementComponent() const
{
	return CastChecked<UFRCharacterMovementComponent>(GetCharacterMovement());
}

void AFRRunnerCharacter::BeginPlay()
{
	Super::BeginPlay();

	FPostProcessSettings& Settings = FallPostProcess->Settings;
	Settings.bOverride_ColorSaturation = true;
	Settings.ColorSaturation = FVector4(FallScreenSaturation, FallScreenSaturation, FallScreenSaturation, 1.f);
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = FallScreenVignette;
	FallPostProcess->BlendWeight = 0.f;

	UFRCharacterMovementComponent* Movement = GetFRMovementComponent();
	WallRunUpLedgeHandle =
		Movement->OnWallRunUpReachedLedge.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpReachedLedge);
	LedgeRemountedHandle = Movement->OnLedgeRemounted.AddUObject(this, &AFRRunnerCharacter::HandleLedgeRemounted);
	WallRunUpStartedHandle = Movement->OnWallRunUpStarted.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpStarted);
	WallRunUpBoostedHandle = Movement->OnWallRunUpBoosted.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpBoosted);
	WallRunUpEndedHandle = Movement->OnWallRunUpEnded.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpEnded);
	WallRunStartedHandle = Movement->OnWallRunStarted.AddUObject(this, &AFRRunnerCharacter::HandleWallRunStarted);
	WallRunEndedHandle = Movement->OnWallRunEnded.AddUObject(this, &AFRRunnerCharacter::HandleWallRunEnded);

	if (UWorld* World = GetWorld())
	{
		RunSubsystem = World->GetSubsystem<UFRRunSubsystem>();
	}
}

void AFRRunnerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UFRCharacterMovementComponent* Movement = Cast<UFRCharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->OnWallRunUpReachedLedge.Remove(WallRunUpLedgeHandle);
		Movement->OnLedgeRemounted.Remove(LedgeRemountedHandle);
		Movement->OnWallRunUpStarted.Remove(WallRunUpStartedHandle);
		Movement->OnWallRunUpBoosted.Remove(WallRunUpBoostedHandle);
		Movement->OnWallRunUpEnded.Remove(WallRunUpEndedHandle);
		Movement->OnWallRunStarted.Remove(WallRunStartedHandle);
		Movement->OnWallRunEnded.Remove(WallRunEndedHandle);
	}
	GetWorldTimerManager().ClearTimer(LedgeMountCheckTimer);
	CancelParapetJump();
	CancelBufferedJump();
	StopScriptedWalk();
	OnScriptedWalkFinished.Clear();
	Super::EndPlay(EndPlayReason);
}

void AFRRunnerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// 샘플 BP의 IA_Jump 이벤트와 같은 입력 컴포넌트에 묶이므로 두 처리가 모두 불린다. 이쪽은 샘플 Traversal 중에만 반응한다.
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (EnhancedInput && ParapetJumpAction)
	{
		EnhancedInput->BindAction(
			ParapetJumpAction, ETriggerEvent::Started, this, &AFRRunnerCharacter::HandleParapetJumpInput);
	}
	// 샘플 BP의 IA_Sprint 이벤트(질주 속도 선택)는 그대로 불리고, 이쪽은 누른 순간 웅크림만 푼다.
	if (EnhancedInput && SprintStandAction)
	{
		EnhancedInput->BindAction(
			SprintStandAction, ETriggerEvent::Started, this, &AFRRunnerCharacter::HandleSprintStandInput);
	}
}

void AFRRunnerCharacter::HandleSprintStandInput()
{
	const UFRCharacterMovementComponent* Movement = GetFRMovementComponent();
	// 슬라이딩은 달리기 키를 누른 채 시작하는 동작이고 느려지면 스스로 일어서므로 건드리지 않는다.
	// 머리 위가 막혀 있으면 엔진이 공간이 생길 때까지 일어서기를 다시 시도한다.
	if (!bIsCrouched || !Movement->IsMovingOnGround() || Movement->IsSliding())
	{
		return;
	}
	UE_LOG(LogFRMovement, Verbose, TEXT("달리기 입력: 웅크림을 풀고 일어선다"));
	UnCrouch();
}

const UAnimMontage* AFRRunnerCharacter::GetSampleTraversalMontage(float& OutProgress) const
{
	OutProgress = 0.f;
	// 샘플 Traversal은 몽타주 동안 Flying이다. 우리 벽 동작은 Custom 모드라 여기서 걸러진다.
	if (!GetCharacterMovement() || GetCharacterMovement()->MovementMode != MOVE_Flying)
	{
		return nullptr;
	}
	const UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* Montage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
	if (!Montage || Montage == WallRunUpMontage || Montage == WallClimbBoostMontage || Montage == WallRunLeftMontage ||
		Montage == WallRunRightMontage)
	{
		return nullptr;
	}
	const float Length = Montage->GetPlayLength();
	if (Length <= KINDA_SMALL_NUMBER)
	{
		return nullptr;
	}
	OutProgress = AnimInstance->Montage_GetPosition(Montage) / Length;
	return Montage;
}

void AFRRunnerCharacter::ReportSampleTraversal()
{
	float Progress = 0.f;
	const UAnimMontage* Montage = GetSampleTraversalMontage(Progress);
	if (bInFallRagdoll || !Montage || !IsValid(MovementFeedback))
	{
		return;
	}

	// 샘플 몽타주 이름: AM_M_<Neutral|Relaxed>_Traversal_<Hurdle|Vault|Mantle|Climb_Start|Catch_<종류>>_...
	// Catch_Hurdle·Catch_Vault·Catch_Mantle은 공중에서 잡은 같은 동작이고, Cliff(벽 오르기 끝 잡기)·Climb(2m 오르기)은 가장자리 잡기다.
	const FString Name = Montage->GetName();
	EFRParkourAction Action;
	if (Name.Contains(TEXT("Vault")))
	{
		Action = EFRParkourAction::Vault;
	}
	else if (Name.Contains(TEXT("Hurdle")))
	{
		Action = EFRParkourAction::Hurdle;
	}
	else if (Name.Contains(TEXT("Mantle")))
	{
		Action = EFRParkourAction::Mantle;
	}
	else if (Name.Contains(TEXT("Cliff")) || Name.Contains(TEXT("Climb")))
	{
		Action = EFRParkourAction::LedgeGrab;
	}
	else
	{
		UE_LOG(LogFRMovement, Verbose, TEXT("점수 없는 Traversal 몽타주: %s"), *Name);
		return;
	}

	// 넘은 장애물: 같은 장애물은 한 판에 한 번만 점수다.
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
	const AActor* Obstacle = nullptr;
	FVector Location = Feet;
	// 벽 타고 오르기가 넘긴 잡기(Catch_Cliff·Catch_Mantle 등)는 오른 벽이 장애물이다 (같은 벽을 다시 올라 잡아도 한 번만).
	// 캐릭터가 벽에 붙어 있어 앞 스윕이 벽을 못 잡는 경우가 있었다 (Catch_Mantle, 2026-12-21).
	const UFRCharacterMovementComponent* Movement = GetFRMovementComponent();
	const AActor* ClimbedWall = Movement->GetLastWallActor();
	if (Movement->IsCatchingClimbedLedge() && IsValid(ClimbedWall))
	{
		Obstacle = ClimbedWall;
	}
	else
	{
		// 진행 방향(거의 멈춰 있으면 쓰지 않음)과 몸 방향 앞을 무릎·허리·손 높이에서 훑어 처음 닿은 액터.
		// 아주 작은 속도의 방향은 엉뚱한 옆쪽일 수 있어 몸 방향도 함께 본다.
		const FVector Velocity2D = FVector(GetVelocity().X, GetVelocity().Y, 0.f);
		const FVector Directions[] = {Velocity2D.Size() >= FRRunnerCharacter::TraversalProbeMinSpeed
				? Velocity2D.GetSafeNormal()
				: FVector::ZeroVector,
			GetActorForwardVector().GetSafeNormal2D()};
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(FRTraversalObstacle), false, this);
		const FCollisionShape Probe = FCollisionShape::MakeSphere(FRRunnerCharacter::TraversalProbeRadius);
		for (const FVector& Forward : Directions)
		{
			if (Forward.IsNearlyZero() || Obstacle)
			{
				continue;
			}
			for (const float Height : FRRunnerCharacter::TraversalProbeHeights)
			{
				const FVector Start = Feet + FVector(0.f, 0.f, Height);
				FHitResult Hit;
				if (GetWorld()->SweepSingleByChannel(Hit, Start,
						Start + Forward * FRRunnerCharacter::TraversalProbeLength, FQuat::Identity, ECC_Visibility,
						Probe, Params) &&
					Hit.GetActor())
				{
					Obstacle = Hit.GetActor();
					Location = Hit.ImpactPoint;
					break;
				}
			}
		}
	}
	UE_LOG(LogFRMovement, Verbose, TEXT("Traversal 점수: %s, 장애물 %s (%s)"), *UEnum::GetValueAsString(Action),
		*GetNameSafe(Obstacle), *Name);
	MovementFeedback->NotifyTraversed(Action, Obstacle, Location);
}

bool AFRRunnerCharacter::HasFloorAhead() const
{
	const UWorld* World = GetWorld();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!IsValid(World) || !IsValid(Capsule))
	{
		return false;
	}
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const FVector Start = Feet + GetActorForwardVector().GetSafeNormal2D() * ParapetJumpEdgeProbeForward +
		FVector(0.f, 0.f, FRRunnerCharacter::ParapetJumpProbeLift);
	const FVector End = Start - FVector(0.f, 0.f, FRRunnerCharacter::ParapetJumpProbeLift + ParapetJumpEdgeProbeDepth);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRParapetJumpFloor), false, this);
	FHitResult Hit;
	return World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
}

bool AFRRunnerCharacter::IsParapetJumpAvailable() const
{
	float Progress = 0.f;
	if (bInFallRagdoll || bParapetJumpUsed || !GetSampleTraversalMontage(Progress))
	{
		return false;
	}
	return Progress >= ParapetJumpWindowStart && Progress <= ParapetJumpWindowEnd && !HasFloorAhead();
}

bool AFRRunnerCharacter::TryParapetJump()
{
	float Progress = 0.f;
	const UAnimMontage* Montage = GetSampleTraversalMontage(Progress);
	if (bInFallRagdoll || bParapetJumpUsed || !Montage || Progress < ParapetJumpWindowStart ||
		Progress > ParapetJumpWindowEnd || HasFloorAhead())
	{
		return false;
	}
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return false;
	}
	bParapetJumpUsed = true;
	GetWorldTimerManager().ClearTimer(ParapetJumpTimer);

	// 블렌드 아웃 동안 남은 루트 모션이 발사 속도를 덮어쓰지 않도록 바로 끊는다.
	AnimInstance->Montage_Stop(0.f, Montage);
	// 몽타주가 끊기면 샘플(AC_TraversalLogic)이 충돌을 되돌리고 이동 모드를 Walking 등으로 바꾼다.
	// Walking으로 바뀌면 위쪽 속도가 지워지므로, 그 정리가 끝난 다음 틱에 뛴다.
	ParapetJumpTimer = GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (!bInFallRagdoll)
		{
			GetFRMovementComponent()->LaunchParapetJump(GetActorForwardVector());
		}
	}));
	return true;
}

void AFRRunnerCharacter::HandleParapetJumpInput()
{
	float Progress = 0.f;
	const UAnimMontage* Montage = GetSampleTraversalMontage(Progress);
	if (!Montage || bParapetJumpUsed || bInFallRagdoll)
	{
		return;
	}
	// 샘플 BP가 같은 입력으로 막 시작한 Traversal이면, 그 입력은 박차기 요청이 아니다.
	if (GetWorld()->GetTimeSeconds() - TraversalStartTime < FRRunnerCharacter::ParapetJumpIgnoreAfterStart)
	{
		return;
	}
	if (TryParapetJump() || Progress >= ParapetJumpWindowStart)
	{
		return;
	}
	// 구간이 열리기 전에 눌렀으면, 기억 시간 안에 열릴 때 한 번 더 시도한다.
	const UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	const float PlayRate = FMath::Max(AnimInstance->Montage_GetPlayRate(Montage), KINDA_SMALL_NUMBER);
	const float Wait = (ParapetJumpWindowStart - Progress) * Montage->GetPlayLength() / PlayRate;
	if (Wait <= ParapetJumpBufferTime)
	{
		GetWorldTimerManager().SetTimer(ParapetJumpTimer,
			FTimerDelegate::CreateWeakLambda(this, [this]() { TryParapetJump(); }),
			Wait + FRRunnerCharacter::ParapetJumpBufferSlack, false);
	}
}

void AFRRunnerCharacter::CancelParapetJump()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ParapetJumpTimer);
	}
	bParapetJumpUsed = false;
}

void AFRRunnerCharacter::HandleWallRunUpStarted()
{
	if (!WallRunUpMontage)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		float PlayRate = WallRunUpMontagePlayRate;
		const float ClimbDuration = GetFRMovementComponent()->GetFullWallRunUpDuration();
		if (bMatchMontageToClimbTime && ClimbDuration > KINDA_SMALL_NUMBER)
		{
			PlayRate = FMath::Clamp(WallRunUpMontage->GetPlayLength() / ClimbDuration, MatchedMontagePlayRateRange.Min,
				MatchedMontagePlayRateRange.Max);
		}
		AnimInstance->Montage_Play(WallRunUpMontage, PlayRate);
	}
}

void AFRRunnerCharacter::HandleWallRunUpEnded(bool bReachedLedge)
{
	// 가장자리에 닿았으면 곧이어 샘플 잡기 몽타주가 같은 슬롯을 덮어쓰므로 그대로 둔다.
	if (bReachedLedge)
	{
		return;
	}
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return;
	}
	// 박차기 도중에 떨어질 수도 있으므로 오르기·박차기 몽타주를 모두 끈다.
	for (UAnimMontage* Montage : {WallRunUpMontage.Get(), WallClimbBoostMontage.Get()})
	{
		if (Montage && AnimInstance->Montage_IsPlaying(Montage))
		{
			AnimInstance->Montage_Stop(WallRunUpMontageBlendOut, Montage);
		}
	}
}

void AFRRunnerCharacter::HandleWallRunUpBoosted()
{
	if (!WallClimbBoostMontage)
	{
		HandleWallRunUpStarted();
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		AnimInstance->Montage_Play(WallClimbBoostMontage, WallClimbBoostMontagePlayRate);
	}
}

void AFRRunnerCharacter::HandleWallRunStarted(EFRWallSide Side)
{
	UAnimMontage* Montage = Side == EFRWallSide::Left ? WallRunLeftMontage : WallRunRightMontage;
	if (!Montage)
	{
		return;
	}
	if (UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		float PlayRate = WallRunMontagePlayRate;
		if (WallRunAnimReferenceSpeed > KINDA_SMALL_NUMBER)
		{
			PlayRate = FMath::Clamp(GetFRMovementComponent()->GetWallRunSpeed() / WallRunAnimReferenceSpeed,
				WallRunPlayRateRange.Min, WallRunPlayRateRange.Max);
		}
		if (AnimInstance->Montage_Play(Montage, PlayRate) > 0.f && bLoopWallRunMontage && Montage->GetNumSections() > 0)
		{
			// 한 걸음 주기 몽타주를 벽 달리기가 끝날 때까지 반복한다. 끝날 때 HandleWallRunEnded가 끈다.
			const FName Section = Montage->GetSectionName(0);
			AnimInstance->Montage_SetNextSection(Section, Section, Montage);
		}
	}
}

void AFRRunnerCharacter::HandleWallRunEnded(EFRWallRunEndReason Reason)
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return;
	}
	// 반복 몽타주라 끝날 때 반드시 끈다. 이어지는 동작(샘플 잡기 등)은 자기 몽타주로 덮어쓴다.
	for (UAnimMontage* Montage : {WallRunLeftMontage.Get(), WallRunRightMontage.Get()})
	{
		if (Montage && AnimInstance->Montage_IsPlaying(Montage))
		{
			AnimInstance->Montage_Stop(WallRunMontageBlendOut, Montage);
		}
	}
}

void AFRRunnerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bScriptedWalk)
	{
		TickScriptedWalk(DeltaSeconds);
	}
	if (bScriptedTurn)
	{
		TickScriptedTurn(DeltaSeconds);
	}
	if (!bInFallRagdoll)
	{
		return;
	}

	// 캡슐을 골반 위치로 옮겨 카메라가 랙돌을 따라가게 한다. 메시는 떼어 두었으므로 캡슐 이동에 끌려가지 않는다.
	const FVector PelvisLocation = GetMesh()->GetSocketLocation(FallFollowBone);
	SetActorLocation(PelvisLocation, false, nullptr, ETeleportType::None);

	// 거리에 처음 부딪힌 순간 충격음 (랙돌 동안 트레이스 하나, 소리를 낸 뒤에는 하지 않는다).
	if (!bFallImpactPlayed)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FRFallImpact), false, this);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, PelvisLocation,
				PelvisLocation - FVector(0.f, 0.f, FallImpactProbeDistance), ECC_Visibility, Params))
		{
			bFallImpactPlayed = true;
			if (IsValid(MovementFeedback))
			{
				MovementFeedback->NotifyFallImpact(Hit.ImpactPoint, Hit.ImpactNormal);
			}
		}
	}

	// 화면 효과는 슬로우 모션과 상관없이 실제 시간으로 서서히 건다.
	const float Dilation = FMath::Max(UGameplayStatics::GetGlobalTimeDilation(this), KINDA_SMALL_NUMBER);
	FallScreenWeight = FMath::Min(1.f, FallScreenWeight + (DeltaSeconds / Dilation) / FallScreenFadeInSeconds);
	FallPostProcess->BlendWeight = FallScreenWeight;
}

void AFRRunnerCharacter::EnterFallRagdoll()
{
	if (bInFallRagdoll)
	{
		return;
	}
	bInFallRagdoll = true;
	bFallImpactPlayed = false;
	GetWorldTimerManager().ClearTimer(LedgeMountCheckTimer);
	CancelParapetJump();
	CancelBufferedJump();
	StopScriptedWalk();
	if (IsValid(MovementFeedback))
	{
		MovementFeedback->NotifyFallStarted();
	}

	UFRCharacterMovementComponent* Movement = GetFRMovementComponent();
	Movement->CancelWallRunUp();
	Movement->CancelWallRun();
	Movement->EndSlide();
	const FVector FallVelocity = Movement->Velocity;
	Movement->StopMovementImmediately();
	Movement->DisableMovement();

	USkeletalMeshComponent* SkeletalMesh = GetMesh();
	if (UAnimInstance* AnimInstance = SkeletalMesh->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.f);
	}

	// 연출 중 샘플 입력(점프·Traversal·웅크리기)이 랙돌을 건드리지 않게 폰 입력을 끈다. R 재시작은 컨트롤러 입력이라 남는다.
	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		DisableInput(PlayerController);
	}

	SavedMeshRelativeTransform = SkeletalMesh->GetRelativeTransform();
	SavedMeshCollisionProfile = SkeletalMesh->GetCollisionProfileName();
	SavedCapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();

	// 캡슐은 몸을 따라다니기만 하므로 충돌을 끈다 (옥상 영역·점수 오브젝트를 건드리지 않게).
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkeletalMesh->SetCollisionProfileName(FallRagdollCollisionProfile);
	// 캡슐에 붙어 있으면 캡슐을 골반으로 옮길 때 메시도 함께 끌려가 계속 아래로 파고든다. 랙돌 동안은 떼어 둔다.
	SkeletalMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	SkeletalMesh->SetAllBodiesSimulatePhysics(true);
	SkeletalMesh->SetSimulatePhysics(true);
	SkeletalMesh->WakeAllRigidBodies();
	SkeletalMesh->SetAllPhysicsLinearVelocity(FallVelocity);

	FallScreenWeight = 0.f;
}

void AFRRunnerCharacter::ExitFallRagdoll()
{
	if (!bInFallRagdoll)
	{
		return;
	}
	bInFallRagdoll = false;

	USkeletalMeshComponent* SkeletalMesh = GetMesh();
	SkeletalMesh->SetSimulatePhysics(false);
	SkeletalMesh->SetAllBodiesSimulatePhysics(false);
	SkeletalMesh->SetCollisionProfileName(SavedMeshCollisionProfile);
	SkeletalMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	SkeletalMesh->SetRelativeTransform(SavedMeshRelativeTransform);
	// 랙돌 동안 메시 컴포넌트가 몸을 따라 기울어 있었으므로, 애님 그래프가 월드 기준으로 기억한 상태
	// (Offset Root Bone의 루트 위치·회전, 포즈 기록, 관성 블렌드)가 기운 자세를 끌고 온다. 애님 인스턴스를 새로 시작한다.
	SkeletalMesh->InitAnim(true);
	SkeletalMesh->ResetAnimInstanceDynamics(ETeleportType::ResetPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(SavedCapsuleCollision);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		EnableInput(PlayerController);
	}

	FallScreenWeight = 0.f;
	FallPostProcess->BlendWeight = 0.f;
}

void AFRRunnerCharacter::Jump()
{
	UFRCharacterMovementComponent* Movement = GetFRMovementComponent();

	// 슬라이딩 점프: 웅크린 상태로는 점프할 수 없으므로 바로 일어서고, 미끄러지던 속도를 그대로 가지고 뛴다.
	if (Movement->IsSliding())
	{
		UnCrouch();
		Movement->UnCrouch(false);
		Super::Jump();
		return;
	}

	if (Movement->TryWallJump() || Movement->TryWallClimbBoost())
	{
		return;
	}
	if (Movement->TryStartWallAction(true))
	{
		return;
	}
	// 공중에서 뛸 수 없는 점프(늦은 점프 시간 밖)는 기억했다가 착지하면 뛴다.
	if (Movement->IsFalling() && !CanJumpWhileFalling())
	{
		BufferedJumpPressTime = GetWorld()->GetTimeSeconds();
	}
	Super::Jump();
}

bool AFRRunnerCharacter::CanJumpWhileFalling() const
{
	if (WalkedOffGroundTime < 0.f || CoyoteTime <= 0.f || JumpCurrentCount > 0)
	{
		return false;
	}
	return GetWorld()->GetTimeSeconds() - WalkedOffGroundTime <= CoyoteTime;
}

void AFRRunnerCharacter::CheckJumpInput(float DeltaTime)
{
	const bool bWasJumpingBefore = bWasJumping;
	Super::CheckJumpInput(DeltaTime);
	// 엔진은 점프에 성공하면 bWasJumping을 참으로 둔다. 거짓 → 참으로 바뀐 프레임이 점프가 시작된 순간이다.
	if (bPressedJump && !bWasJumpingBefore && bWasJumping && !bInFallRagdoll && IsValid(MovementFeedback))
	{
		MovementFeedback->NotifyJumped();
	}
}

void AFRRunnerCharacter::CancelBufferedJump()
{
	BufferedJumpPressTime = -1.f;
	WalkedOffGroundTime = -1.f;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BufferedJumpTimer);
	}
}

void AFRRunnerCharacter::Crouch(bool bClientSimulation)
{
	Super::Crouch(bClientSimulation);
	GetFRMovementComponent()->TryStartSlide();
}

void AFRRunnerCharacter::UnCrouch(bool bClientSimulation)
{
	GetFRMovementComponent()->EndSlide();
	Super::UnCrouch(bClientSimulation);
}

void AFRRunnerCharacter::HandleWallRunUpReachedLedge()
{
	// 이동 컴포넌트 갱신 도중이므로, 샘플 Traversal(몽타주·이동 모드 변경)은 다음 틱에 요청한다.
	// 핸들을 LedgeMountCheckTimer에 보관해 같은 프레임의 리스폰·랙돌·종료 시 함께 취소되게 한다.
	LedgeMountCheckTimer = GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (bInFallRagdoll)
		{
			return;
		}
		RequestSampleTraversal();
		// 샘플이 이 모양을 못 오르면(지붕 끝 얇은 난간 등) 아무 동작 없이 떨어지므로, 잠시 뒤 확인해 보조 올라서기로 넘긴다.
		GetWorldTimerManager().SetTimer(LedgeMountCheckTimer, this, &AFRRunnerCharacter::CheckSampleLedgeMount,
			FRRunnerCharacter::SampleMountCheckDelay, false);
	}));
}

void AFRRunnerCharacter::CheckSampleLedgeMount()
{
	if (bInFallRagdoll)
	{
		return;
	}
	// 샘플 Traversal은 몽타주를 재생하며 이동 모드를 Flying으로 바꾼다. 우리 오르기·박차기 몽타주만 남아 있으면 실패한 것이다.
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* Active = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
	const bool bSampleStarted = GetCharacterMovement()->MovementMode == MOVE_Flying ||
		(Active && Active != WallRunUpMontage && Active != WallClimbBoostMontage);
	if (bSampleStarted)
	{
		return;
	}
	if (GetFRMovementComponent()->TryLedgeMountFallback())
	{
		PlayLedgeMountMontage();
	}
}

void AFRRunnerCharacter::HandleLedgeRemounted()
{
	if (!bInFallRagdoll)
	{
		PlayLedgeMountMontage();
	}
}

void AFRRunnerCharacter::PlayLedgeMountMontage()
{
	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (AnimInstance && WallClimbBoostMontage)
	{
		AnimInstance->Montage_Play(WallClimbBoostMontage, WallClimbBoostMontagePlayRate);
	}
}

void AFRRunnerCharacter::ResetForRespawn(const FTransform& FeetTransform)
{
	GetWorldTimerManager().ClearTimer(LedgeMountCheckTimer);
	CancelParapetJump();
	CancelBufferedJump();
	StopScriptedWalk();
	if (IsValid(MovementFeedback))
	{
		MovementFeedback->ResetFeedback();
	}
	GetFRMovementComponent()->CancelWallRunUp();
	GetFRMovementComponent()->CancelWallRun();
	UnCrouch();

	// Traversal 몽타주 도중에 옮기면 이동 모드가 Flying으로 남으므로 동작을 먼저 끊는다.
	if (USkeletalMeshComponent* SkeletalMesh = GetMesh())
	{
		if (UAnimInstance* AnimInstance = SkeletalMesh->GetAnimInstance())
		{
			AnimInstance->StopAllMontages(0.f);
		}
	}
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Falling);
	}

	const FRotator Rotation(0.f, FeetTransform.Rotator().Yaw, 0.f);
	FVector Location = FeetTransform.GetLocation();
	Location.Z += GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + FRRunnerCharacter::RespawnLift;

	TeleportTo(Location, Rotation, false, true);
	// 랙돌은 옮긴 뒤에 푼다. 캡슐 충돌을 떨어진 자리(낙하 영역 안)에서 다시 켜면 곧바로 낙하로 또 처리된다.
	ExitFallRagdoll();
	if (AController* OwnerController = GetController())
	{
		OwnerController->SetControlRotation(Rotation);
	}
}

void AFRRunnerCharacter::BeginScriptedWalk(const FVector& Target, float AcceptRadius, float MaxTime)
{
	if (!bScriptedWalk)
	{
		bSavedWantsToWalk = SetSampleInputFlag(FRRunnerCharacter::WantsToWalkPrefix, true);
		bSavedWantsToSprint = SetSampleInputFlag(FRRunnerCharacter::WantsToSprintPrefix, false);
	}
	bScriptedWalk = true;
	ScriptedWalkTarget = Target;
	ScriptedWalkAcceptRadius = FMath::Max(AcceptRadius, 1.f);
	ScriptedWalkTimeLeft = MaxTime;
}

void AFRRunnerCharacter::BeginScriptedTurn(float Yaw, float RateDegrees)
{
	bScriptedTurn = true;
	ScriptedTurnYaw = FRotator::NormalizeAxis(Yaw);
	ScriptedTurnRate = FMath::Max(RateDegrees, 1.f);
}

void AFRRunnerCharacter::TickScriptedTurn(float DeltaSeconds)
{
	const float CurrentYaw = GetActorRotation().Yaw;
	const float Delta = FMath::FindDeltaAngleDegrees(CurrentYaw, ScriptedTurnYaw);
	const float Step = ScriptedTurnRate * DeltaSeconds;
	const bool bDone = FMath::Abs(Delta) <= Step;
	const FRotator NewRotation(0.f, bDone ? ScriptedTurnYaw : CurrentYaw + FMath::Sign(Delta) * Step, 0.f);
	SetActorRotation(NewRotation);
	// 샘플 BP가 컨트롤 회전 쪽을 바라보는 모드일 때 되돌리지 않게 같이 맞춘다.
	if (AController* OwnerController = GetController())
	{
		OwnerController->SetControlRotation(NewRotation);
	}
	bScriptedTurn = !bDone;
}

void AFRRunnerCharacter::StopScriptedWalk()
{
	bScriptedTurn = false;
	if (!bScriptedWalk)
	{
		return;
	}
	bScriptedWalk = false;
	SetSampleInputFlag(FRRunnerCharacter::WantsToWalkPrefix, bSavedWantsToWalk);
	SetSampleInputFlag(FRRunnerCharacter::WantsToSprintPrefix, bSavedWantsToSprint);
}

void AFRRunnerCharacter::TickScriptedWalk(float DeltaSeconds)
{
	FVector ToTarget = ScriptedWalkTarget - GetActorLocation();
	ToTarget.Z = 0.f;
	ScriptedWalkTimeLeft -= DeltaSeconds;
	const bool bReached = ToTarget.SizeSquared() <= FMath::Square(ScriptedWalkAcceptRadius);
	if (bReached || ScriptedWalkTimeLeft <= 0.f)
	{
		if (!bReached)
		{
			UE_LOG(
				LogFRGameplay, Log, TEXT("걷기 연출: 목표까지 %.0fcm 남기고 시간이 다 돼 멈춥니다."), ToTarget.Size());
		}
		StopScriptedWalk();
		OnScriptedWalkFinished.Broadcast();
		return;
	}

	const FVector Direction = ToTarget.GetSafeNormal();
	if (AController* OwnerController = GetController())
	{
		OwnerController->SetControlRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));
	}
	AddMovementInput(Direction, 1.f);
}

bool AFRRunnerCharacter::SetSampleInputFlag(const TCHAR* MemberPrefix, bool bValue)
{
	const FStructProperty* StateProperty =
		FindFProperty<FStructProperty>(GetClass(), FRRunnerCharacter::SampleInputStateProperty);
	if (!StateProperty)
	{
		UE_LOG(LogFRGameplay, Warning,
			TEXT("샘플 입력 상태 변수 %s를 찾지 못해 걷기 연출이 달리기로 보일 수 있습니다."),
			*FRRunnerCharacter::SampleInputStateProperty.ToString());
		return false;
	}
	void* StateData = StateProperty->ContainerPtrToValuePtr<void>(this);
	for (TFieldIterator<FBoolProperty> It(StateProperty->Struct); It; ++It)
	{
		if (It->GetName().StartsWith(MemberPrefix))
		{
			const bool bOld = It->GetPropertyValue_InContainer(StateData);
			It->SetPropertyValue_InContainer(StateData, bValue);
			return bOld;
		}
	}
	UE_LOG(LogFRGameplay, Warning, TEXT("샘플 입력 상태에 %s 멤버가 없습니다."), MemberPrefix);
	return false;
}

void AFRRunnerCharacter::SetPresentationHidden(bool bHide)
{
	SetActorHiddenInGame(bHide);
	TArray<AActor*> AttachedActors;
	GetAttachedActors(AttachedActors, true, true);
	for (AActor* Attached : AttachedActors)
	{
		if (IsValid(Attached))
		{
			Attached->SetActorHiddenInGame(bHide);
		}
	}
}

void AFRRunnerCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	UFRRunSubsystem* Run = RunSubsystem.Get();
	if (!IsValid(Run) && GetWorld())
	{
		Run = GetWorld()->GetSubsystem<UFRRunSubsystem>();
		RunSubsystem = Run;
	}
	if (IsValid(Run))
	{
		Run->NotifyFell(this);
		return;
	}
	Super::FellOutOfWorld(DmgType);
}

void AFRRunnerCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	// 샘플 Traversal 시작: 난간 박차기 점프를 새로 허용하고, 시작시킨 입력을 가려낼 시각을 남긴다.
	if (Movement && Movement->MovementMode == MOVE_Flying && PrevMovementMode != MOVE_Flying)
	{
		CancelParapetJump();
		TraversalStartTime = GetWorld()->GetTimeSeconds();
		// 샘플 BP가 이동 모드와 몽타주를 같은 프레임 어느 순서로 바꾸는지 기대지 않도록 다음 틱에 몽타주를 읽는다.
		// 샘플이 한 프레임에 Flying을 두 번 거치는 경우가 있어, 이미 걸려 있으면 다시 걸지 않는다.
		if (!GetWorldTimerManager().TimerExists(TraversalReportTimer))
		{
			TraversalReportTimer = GetWorldTimerManager().SetTimerForNextTick(
				FTimerDelegate::CreateUObject(this, &AFRRunnerCharacter::ReportSampleTraversal));
		}
	}

	// 늦은 점프: 점프 입력 없이 걸어서(달리다·미끄러지다) 땅을 벗어난 시각만 기억한다. 점프로 뜨면 bPressedJump가 켜져 있다.
	const UWorld* World = GetWorld();
	if (Movement && World)
	{
		const bool bWalkedOff =
			PrevMovementMode == MOVE_Walking && Movement->MovementMode == MOVE_Falling && !bPressedJump;
		WalkedOffGroundTime = bWalkedOff ? World->GetTimeSeconds() : -1.f;

		// 이른 점프: 공중에서 누른 점프가 기억 시간 안이면 착지 다음 틱에 뛴다. 이동 모드를 바꾸는 도중이므로 바로 부르지 않는다.
		if (PrevMovementMode == MOVE_Falling && Movement->MovementMode == MOVE_Walking &&
			BufferedJumpPressTime >= 0.f && JumpBufferTime > 0.f &&
			World->GetTimeSeconds() - BufferedJumpPressTime <= JumpBufferTime)
		{
			UE_LOG(LogFRMovement, Verbose, TEXT("이른 점프: 착지 %.2f초 전 입력으로 뛴다"),
				World->GetTimeSeconds() - BufferedJumpPressTime);
			BufferedJumpTimer =
				GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (!bInFallRagdoll && GetCharacterMovement()->IsMovingOnGround())
				{
					Jump();
				}
			}));
		}
		if (Movement->MovementMode != MOVE_Falling)
		{
			BufferedJumpPressTime = -1.f;
		}
	}

	// 착지와 Traversal 종료 모두 Walking으로 바뀌므로 여기서 한 번에 처리한다.
	// 엔진 이동 컴포넌트가 Walking으로 들어올 때 바닥을 먼저 찾으므로 CurrentFloor는 새 바닥이다.
	if (Movement && Movement->MovementMode == MOVE_Walking)
	{
		UFRRunSubsystem* Run = RunSubsystem.Get();
		if (!IsValid(Run) && GetWorld())
		{
			Run = GetWorld()->GetSubsystem<UFRRunSubsystem>();
			RunSubsystem = Run;
		}
		if (IsValid(Run))
		{
			const FHitResult& FloorHit = Movement->CurrentFloor.HitResult;
			const UPrimitiveComponent* FloorComponent = FloorHit.GetComponent();
			const AActor* FloorActor = FloorHit.GetActor();
			const FName& BgTag = FRTags::Background();
			const bool bOnBackground = Movement->CurrentFloor.bBlockingHit &&
				((IsValid(FloorComponent) && FloorComponent->ComponentHasTag(BgTag)) ||
					(IsValid(FloorActor) && FloorActor->ActorHasTag(BgTag)));
			if (bOnBackground)
			{
				Run->NotifyLandedOnBackground(this);
			}
			else
			{
				Run->NotifyPawnGrounded(this);
			}
		}
	}
}
