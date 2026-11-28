// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRRunnerCharacter.h"
#include "Movement/FRCharacterMovementComponent.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "TimerManager.h"

namespace FRRunnerCharacter
{
	/** 리스폰 위치에서 바닥에 끼지 않도록 띄우는 높이. */
	constexpr float RespawnLift = 2.f;
}

AFRRunnerCharacter::AFRRunnerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFRCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// 샘플 BP가 Event Tick으로 이동·카메라를 갱신하므로 캐릭터 Tick은 엔진 기본값(켜짐)을 유지한다.
}

UFRCharacterMovementComponent* AFRRunnerCharacter::GetFRMovementComponent() const
{
	return CastChecked<UFRCharacterMovementComponent>(GetCharacterMovement());
}

void AFRRunnerCharacter::BeginPlay()
{
	Super::BeginPlay();
	UFRCharacterMovementComponent* Movement = GetFRMovementComponent();
	WallRunUpLedgeHandle = Movement->OnWallRunUpReachedLedge.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpReachedLedge);
	WallRunUpStartedHandle = Movement->OnWallRunUpStarted.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpStarted);
	WallRunUpBoostedHandle = Movement->OnWallRunUpBoosted.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpBoosted);
	WallRunUpEndedHandle = Movement->OnWallRunUpEnded.AddUObject(this, &AFRRunnerCharacter::HandleWallRunUpEnded);
	WallRunStartedHandle = Movement->OnWallRunStarted.AddUObject(this, &AFRRunnerCharacter::HandleWallRunStarted);
	WallRunEndedHandle = Movement->OnWallRunEnded.AddUObject(this, &AFRRunnerCharacter::HandleWallRunEnded);
}

void AFRRunnerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UFRCharacterMovementComponent* Movement = Cast<UFRCharacterMovementComponent>(GetCharacterMovement()))
	{
		Movement->OnWallRunUpReachedLedge.Remove(WallRunUpLedgeHandle);
		Movement->OnWallRunUpStarted.Remove(WallRunUpStartedHandle);
		Movement->OnWallRunUpBoosted.Remove(WallRunUpBoostedHandle);
		Movement->OnWallRunUpEnded.Remove(WallRunUpEndedHandle);
		Movement->OnWallRunStarted.Remove(WallRunStartedHandle);
		Movement->OnWallRunEnded.Remove(WallRunEndedHandle);
	}
	Super::EndPlay(EndPlayReason);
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
			PlayRate = FMath::Clamp(WallRunUpMontage->GetPlayLength() / ClimbDuration, MatchedMontagePlayRateRange.Min, MatchedMontagePlayRateRange.Max);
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
	for (UAnimMontage* Montage : { WallRunUpMontage.Get(), WallClimbBoostMontage.Get() })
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
			PlayRate = FMath::Clamp(GetFRMovementComponent()->GetWallRunSpeed() / WallRunAnimReferenceSpeed, WallRunPlayRateRange.Min, WallRunPlayRateRange.Max);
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
	for (UAnimMontage* Montage : { WallRunLeftMontage.Get(), WallRunRightMontage.Get() })
	{
		if (Montage && AnimInstance->Montage_IsPlaying(Montage))
		{
			AnimInstance->Montage_Stop(WallRunMontageBlendOut, Montage);
		}
	}
}

void AFRRunnerCharacter::Jump()
{
	UFRCharacterMovementComponent* Movement = GetFRMovementComponent();

	// 슬라이딩 점프: 웅크린 상태로는 점프할 수 없으므로 바로 일어서고, 미끄러지던 속도를 그대로 가지고 뛴다.
	if (Movement->IsSliding())
	{
		Movement->EndSlide();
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
	Super::Jump();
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
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		RequestSampleTraversal();
	}));
}

void AFRRunnerCharacter::ResetForRespawn(const FTransform& FeetTransform)
{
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
	if (AController* OwnerController = GetController())
	{
		OwnerController->SetControlRotation(Rotation);
	}
}

void AFRRunnerCharacter::FellOutOfWorld(const UDamageType& DmgType)
{
	if (UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Run->NotifyFell(this);
		return;
	}
	Super::FellOutOfWorld(DmgType);
}

void AFRRunnerCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	// 착지와 Traversal 종료 모두 Walking으로 바뀌므로 여기서 한 번에 처리한다.
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement && Movement->MovementMode == MOVE_Walking)
	{
		if (UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>())
		{
			Run->NotifyPawnGrounded(this);
		}
	}
}
