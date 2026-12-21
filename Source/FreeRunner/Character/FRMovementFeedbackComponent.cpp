// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRMovementFeedbackComponent.h"
#include "Character/FRRunnerCharacter.h"
#include "Movement/FRCharacterMovementComponent.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Core/FRSoundSet.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"

namespace FRMovementFeedback
{
	const FName SpeedLinesIntensityParam(TEXT("Intensity"));
	/** 속도선 세기를 머티리얼에 다시 넣는 최소 변화량. */
	constexpr float SpeedLinesApplyThreshold = 0.01f;
	/** 바람 세기를 오디오에 다시 넣는 최소 변화량. */
	constexpr float WindApplyThreshold = 0.005f;
	/** 착지 흔들림의 최소 세기 (기준 속도에서 막 넘었을 때도 느껴지게). */
	constexpr float MinShakeStrength = 0.25f;
	/** 낙하 속도선이 최대가 되는 속도 = SpeedLinesFallSpeed × 이 배수. */
	constexpr float FallSpeedLinesFullScale = 1.5f;
	/** 벽 오르기 시작 이펙트를 놓을 높이 (발에서, cm): 무릎께 벽을 차는 곳. */
	constexpr float ClimbFXHeight = 50.f;
	/** 박차기 이펙트 높이 (발에서, cm): 손이 벽 위를 짚는 곳. */
	constexpr float BoostFXHeight = 160.f;
	/** 점수 오브젝트 이펙트 높이 (발에서, cm). */
	constexpr float BonusFXHeight = 100.f;
	/** 질주 돌입 충격파 높이 (발에서, cm): 몸 가운데를 감싸는 세로 링. */
	constexpr float SpeedBurstFXHeight = 90.f;
	/** 난간 박차기 이펙트 높이 (발에서, cm). 발밑이면 뛰어오르는 순간 화면 아래 끝에 걸렸다 (2026-12-09 PIE). */
	constexpr float ParapetJumpFXHeight = 70.f;

	float RangeAlpha(float Min, float Max, float Value)
	{
		return Max > Min ? FMath::Clamp((Value - Min) / (Max - Min), 0.f, 1.f) : (Value >= Max ? 1.f : 0.f);
	}
}

UFRMovementFeedbackComponent::UFRMovementFeedbackComponent()
{
	// 매 프레임 계산은 카메라 수정자(UFRCameraModifier)가 UpdateFeedback으로 맡는다.
	PrimaryComponentTick.bCanEverTick = false;
	SoundSet = TSoftObjectPtr<UFRSoundSet>(FSoftObjectPath(FRSound::DefaultSoundSetPath));
}

void UFRMovementFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();

	AFRRunnerCharacter* Owner = Cast<AFRRunnerCharacter>(GetOwner());
	Runner = Owner;
	if (!IsValid(Owner))
	{
		return;
	}
	Owner->LandedDelegate.AddDynamic(this, &UFRMovementFeedbackComponent::HandleLanded);
	if (UWorld* World = GetWorld())
	{
		UFRRunSubsystem* Run = World->GetSubsystem<UFRRunSubsystem>();
		RunSubsystem = Run;
		if (IsValid(Run))
		{
			Run->OnBonusCollected.AddDynamic(this, &UFRMovementFeedbackComponent::HandleBonusCollected);
		}
	}

	// 효과음 목록은 작은 데이터 에셋이라 시작할 때 한 번 동기 로드한다.
	Sounds = SoundSet.IsNull() ? nullptr : SoundSet.LoadSynchronous();
	if (UFRCharacterMovementComponent* Movement = Owner->GetFRMovementComponent())
	{
		BoundMovement = Movement;
		Movement->OnWallRunStarted.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunStarted);
		Movement->OnWallRunEnded.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunEnded);
		Movement->OnSlideChanged.AddUObject(this, &UFRMovementFeedbackComponent::HandleSlideChanged);
		Movement->OnWallRunUpStarted.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunUpStarted);
		Movement->OnWallRunUpBoosted.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunUpBoosted);
		Movement->OnWallJumped.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallJumped);
		Movement->OnParapetJumped.AddUObject(this, &UFRMovementFeedbackComponent::HandleParapetJumped);
		Movement->OnSlideUnderCover.AddUObject(this, &UFRMovementFeedbackComponent::HandleSlideUnderCover);
	}

	if (IsValid(SpeedLinesMaterial))
	{
		SpeedLinesMID = UMaterialInstanceDynamic::Create(SpeedLinesMaterial, this);
	}

	if (IsValid(WindSound))
	{
		WindAudio = NewObject<UAudioComponent>(Owner, TEXT("FRWindAudio"));
		WindAudio->SetSound(WindSound);
		WindAudio->bAutoActivate = false;
		WindAudio->bIsUISound = true; // 캐릭터를 따라다니는 2D 소리로 쓴다 (감쇠·공간화 없음).
		WindAudio->SetupAttachment(Owner->GetRootComponent());
		WindAudio->RegisterComponent();
		WindAudio->SetVolumeMultiplier(0.f);
		// 샘플 바람 소리는 반복 설정이 없으므로 끝나면 다시 튼다 (샘플 에셋은 고치지 않는다).
		WindAudio->OnAudioFinished.AddDynamic(this, &UFRMovementFeedbackComponent::HandleWindFinished);
		WindAudio->Play();
	}
}

void UFRMovementFeedbackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AFRRunnerCharacter* Owner = Runner.Get())
	{
		Owner->LandedDelegate.RemoveDynamic(this, &UFRMovementFeedbackComponent::HandleLanded);
	}
	if (UFRRunSubsystem* Run = RunSubsystem.Get())
	{
		Run->OnBonusCollected.RemoveDynamic(this, &UFRMovementFeedbackComponent::HandleBonusCollected);
	}
	if (UFRCharacterMovementComponent* Movement = BoundMovement.Get())
	{
		Movement->OnWallRunStarted.RemoveAll(this);
		Movement->OnWallRunEnded.RemoveAll(this);
		Movement->OnSlideChanged.RemoveAll(this);
		Movement->OnWallRunUpStarted.RemoveAll(this);
		Movement->OnWallRunUpBoosted.RemoveAll(this);
		Movement->OnWallJumped.RemoveAll(this);
		Movement->OnParapetJumped.RemoveAll(this);
		Movement->OnSlideUnderCover.RemoveAll(this);
	}
	if (IsValid(WindAudio))
	{
		WindAudio->OnAudioFinished.RemoveDynamic(this, &UFRMovementFeedbackComponent::HandleWindFinished);
		WindAudio->Stop();
		WindAudio->DestroyComponent();
		WindAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool UFRMovementFeedbackComponent::IsFallPresentationActive() const
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	const AFRRunnerCharacter* Owner = Runner.Get();
	return (Run && Run->IsFallPresentationActive()) || (IsValid(Owner) && Owner->IsInFallRagdoll());
}

void UFRMovementFeedbackComponent::UpdateFeedback(float RealDeltaSeconds)
{
	using namespace FRMovementFeedback;
	AFRRunnerCharacter* Owner = Runner.Get();
	if (!IsValid(Owner))
	{
		return;
	}
	const UFRCharacterMovementComponent* Movement = Owner->GetFRMovementComponent();
	const bool bSuppressed = IsFallPresentationActive();
	const FVector Velocity = Owner->GetVelocity();
	const float Speed2D = Velocity.Size2D();
	const float FallSpeed = FMath::Max(-Velocity.Z, 0.f);

	float TargetFOV = 0.f;
	float TargetRoll = 0.f;
	float TargetLines = 0.f;
	float TargetWind = 0.f;
	if (!bSuppressed)
	{
		TargetFOV = SpeedFOVBonus * RangeAlpha(SpeedFOVStartSpeed, SpeedFOVMaxSpeed, Speed2D);
		if (Movement && Movement->IsWallRunning())
		{
			// 벽 반대쪽으로 기운다: 오른쪽 벽이면 왼쪽(음수 롤)으로.
			TargetRoll = (Movement->GetWallRunSide() == EFRWallSide::Right ? -1.f : 1.f) * WallRunRoll;
		}
		TargetLines = RangeAlpha(SpeedLinesStartSpeed, SpeedFOVMaxSpeed, Speed2D);
		if (Movement && Movement->IsFalling())
		{
			TargetLines = FMath::Max(
				TargetLines, RangeAlpha(SpeedLinesFallSpeed, SpeedLinesFallSpeed * FallSpeedLinesFullScale, FallSpeed));
		}
		TargetWind = RangeAlpha(WindSpeedRange.Min, WindSpeedRange.Max, Velocity.Size());
	}

	// 카메라 거리: 늘 조금 뒤에서, 빠를수록 더 뒤에서 본다 (낙하 연출 중에도 유지해 화면이 튀지 않게).
	// 벽 달리기 중에는 더 뒤·위에서 내려다봐 벽에 남는 리본이 보이게 한다.
	const bool bWallRunCamera = Movement && Movement->IsWallRunning();
	const float TargetPullBack = CameraExtraDistance +
		CameraSpeedExtraDistance * RangeAlpha(SpeedFOVStartSpeed, SpeedFOVMaxSpeed, Speed2D) +
		(bWallRunCamera ? CameraWallRunExtraDistance : 0.f);
	const float TargetLift = CameraExtraHeight + (bWallRunCamera ? CameraWallRunExtraHeight : 0.f);
	CurrentCameraPullBack =
		FMath::FInterpTo(CurrentCameraPullBack, TargetPullBack, RealDeltaSeconds, CameraDistanceInterpSpeed);
	CurrentCameraLift = FMath::FInterpTo(CurrentCameraLift, TargetLift, RealDeltaSeconds, CameraDistanceInterpSpeed);
	CurrentCameraPitchDown = FMath::FInterpTo(CurrentCameraPitchDown, bWallRunCamera ? CameraWallRunPitchDown : 0.f,
		RealDeltaSeconds, CameraDistanceInterpSpeed);

	// 질주 돌입: 땅에서 속도가 기준을 아래에서 넘는 순간 한 번 (뒤에 충격파를 남긴다).
	SpeedBurstCooldownLeft = FMath::Max(SpeedBurstCooldownLeft - RealDeltaSeconds, 0.f);
	if (!bSuppressed && Movement && Movement->IsMovingOnGround() && PreviousSpeed2D < SpeedBurstSpeed &&
		Speed2D >= SpeedBurstSpeed && SpeedBurstCooldownLeft <= 0.f)
	{
		SpeedBurstCooldownLeft = SpeedBurstCooldown;
		FFRMovementEventContext Context;
		Context.Location = GetFeetLocation() + FVector(0.f, 0.f, SpeedBurstFXHeight);
		Context.Normal = -Velocity.GetSafeNormal2D();
		Context.Strength = Speed2D;
		BroadcastMovementEvent(EFRMovementEvent::SpeedBurst, Context, true);
	}
	PreviousSpeed2D = Speed2D;

	CurrentFOVBonus = FMath::FInterpTo(CurrentFOVBonus, TargetFOV, RealDeltaSeconds, FOVInterpSpeed);
	CurrentRoll = FMath::FInterpTo(CurrentRoll, TargetRoll, RealDeltaSeconds, RollInterpSpeed);
	CurrentSpeedLines = FMath::FInterpTo(CurrentSpeedLines, TargetLines, RealDeltaSeconds, SpeedLinesInterpSpeed);
	CurrentWind = FMath::FInterpTo(CurrentWind, TargetWind, RealDeltaSeconds, WindInterpSpeed);

	// 착지 흔들림: 내려갔다 돌아오는 한 번의 출렁임, 뒤로 갈수록 약해진다.
	if (ShakeTimeLeft > 0.f && !bSuppressed)
	{
		ShakeTimeLeft = FMath::Max(ShakeTimeLeft - RealDeltaSeconds, 0.f);
		const float T = 1.f - ShakeTimeLeft / LandingShakeDuration;
		const float Envelope = ShakeStrength * FMath::Sin(T * PI) * (1.f - T);
		CurrentShakeDrop = LandingShakeDrop * Envelope;
		CurrentShakePitch = LandingShakePitch * Envelope;
	}
	else
	{
		ShakeTimeLeft = 0.f;
		CurrentShakeDrop = 0.f;
		CurrentShakePitch = 0.f;
	}

	if (IsValid(SpeedLinesMID) && FMath::Abs(CurrentSpeedLines - AppliedSpeedLines) > SpeedLinesApplyThreshold)
	{
		AppliedSpeedLines = CurrentSpeedLines;
		SpeedLinesMID->SetScalarParameterValue(SpeedLinesIntensityParam, CurrentSpeedLines);
	}
	if (IsValid(WindAudio) && FMath::Abs(CurrentWind - AppliedWind) > WindApplyThreshold)
	{
		AppliedWind = CurrentWind;
		WindAudio->SetVolumeMultiplier(FMath::Lerp(WindVolumeRange.Min, WindVolumeRange.Max, CurrentWind));
		WindAudio->SetPitchMultiplier(FMath::Lerp(WindPitchRange.Min, WindPitchRange.Max, CurrentWind));
	}
}

void UFRMovementFeedbackComponent::SetPaused(bool bInPaused)
{
	if (bPaused == bInPaused)
	{
		return;
	}
	bPaused = bInPaused;
	if (IsValid(WindAudio))
	{
		WindAudio->SetPaused(bPaused);
	}
}

void UFRMovementFeedbackComponent::ResetFeedback()
{
	CurrentFOVBonus = 0.f;
	CurrentRoll = 0.f;
	CurrentSpeedLines = 0.f;
	CurrentWind = 0.f;
	CurrentShakeDrop = 0.f;
	CurrentShakePitch = 0.f;
	ShakeTimeLeft = 0.f;
	CurrentCameraPullBack = CameraExtraDistance;
	CurrentCameraLift = CameraExtraHeight;
	CurrentCameraPitchDown = 0.f;
	PreviousSpeed2D = 0.f;
	if (IsValid(SpeedLinesMID))
	{
		AppliedSpeedLines = 0.f;
		SpeedLinesMID->SetScalarParameterValue(FRMovementFeedback::SpeedLinesIntensityParam, 0.f);
	}
	if (IsValid(WindAudio))
	{
		AppliedWind = 0.f;
		WindAudio->SetVolumeMultiplier(WindVolumeRange.Min);
		WindAudio->SetPitchMultiplier(WindPitchRange.Min);
	}
	BroadcastMovementEvent(EFRMovementEvent::Reset, FFRMovementEventContext(), false);
}

void UFRMovementFeedbackComponent::NotifyFallStarted()
{
	BroadcastMovementEvent(EFRMovementEvent::Reset, FFRMovementEventContext(), false);
}

void UFRMovementFeedbackComponent::BroadcastMovementEvent(
	EFRMovementEvent Event, const FFRMovementEventContext& Context, bool bSuppressible) const
{
	if (bSuppressible && IsFallPresentationActive())
	{
		return;
	}
	OnMovementEvent.Broadcast(Event, Context);
}

FVector UFRMovementFeedbackComponent::GetFeetLocation() const
{
	const AFRRunnerCharacter* Owner = Runner.Get();
	if (!IsValid(Owner))
	{
		return FVector::ZeroVector;
	}
	const UCapsuleComponent* Capsule = Owner->GetCapsuleComponent();
	const float HalfHeight = IsValid(Capsule) ? Capsule->GetScaledCapsuleHalfHeight() : 0.f;
	return Owner->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
}

void UFRMovementFeedbackComponent::HandleLanded(const FHitResult& Hit)
{
	const AFRRunnerCharacter* Owner = Runner.Get();
	if (!IsValid(Owner) || IsFallPresentationActive())
	{
		return;
	}
	// 엔진은 Landed를 부른 뒤에 낙하 속도를 지우므로 여기서는 아직 착지 직전 속도다.
	const float FallSpeed = FMath::Max(-Owner->GetVelocity().Z, 0.f);
	FFRMovementEventContext Context;
	Context.Location = Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : GetFeetLocation();
	Context.Normal = Hit.bBlockingHit ? FVector(Hit.ImpactNormal) : FVector::UpVector;
	Context.Strength = FallSpeed;
	BroadcastMovementEvent(EFRMovementEvent::Landed, Context, true);
	if (FallSpeed < HardLandingSpeed)
	{
		return;
	}
	ShakeStrength = FMath::Max(FRMovementFeedback::RangeAlpha(HardLandingSpeed, MaxLandingSpeed, FallSpeed),
		FRMovementFeedback::MinShakeStrength);
	ShakeTimeLeft = LandingShakeDuration;
}

void UFRMovementFeedbackComponent::HandleWindFinished()
{
	if (IsValid(WindAudio) && Runner.IsValid())
	{
		WindAudio->Play();
	}
}

void UFRMovementFeedbackComponent::PlayMovementSound(const FFRSoundCue& Cue) const
{
	if (IsValid(Sounds) && !IsFallPresentationActive())
	{
		FRSound::Play2D(this, Cue, false);
	}
}

void UFRMovementFeedbackComponent::HandleWallRunStarted(EFRWallSide Side)
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallRunStart);
	}
	BroadcastMovementEvent(EFRMovementEvent::WallRunStarted, FFRMovementEventContext(), true);
	if (const UFRCharacterMovementComponent* Movement = BoundMovement.Get())
	{
		ScoreAction(EFRParkourAction::WallRun, Movement->GetLastWallActor(), GetFeetLocation());
	}
}

void UFRMovementFeedbackComponent::HandleWallRunEnded(EFRWallRunEndReason Reason)
{
	BroadcastMovementEvent(EFRMovementEvent::WallRunEnded, FFRMovementEventContext(), false);
}

void UFRMovementFeedbackComponent::HandleSlideChanged(bool bIsSliding)
{
	FFRMovementEventContext Context;
	Context.Location = GetFeetLocation();
	BroadcastMovementEvent(
		bIsSliding ? EFRMovementEvent::SlideStarted : EFRMovementEvent::SlideEnded, Context, bIsSliding);
}

FFRMovementEventContext UFRMovementFeedbackComponent::MakeWallContext(float Height) const
{
	// 벽 오르기 중 캐릭터는 벽을 본다: 벽면 = 캡슐 앞, 법선 = 캐릭터 뒤쪽.
	FFRMovementEventContext Context;
	const AFRRunnerCharacter* Owner = Runner.Get();
	if (!IsValid(Owner))
	{
		return Context;
	}
	const UCapsuleComponent* Capsule = Owner->GetCapsuleComponent();
	const float Radius = IsValid(Capsule) ? Capsule->GetScaledCapsuleRadius() : 0.f;
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	Context.Location = GetFeetLocation() + Forward * Radius + FVector(0.f, 0.f, Height);
	Context.Normal = Forward.IsNearlyZero() ? FVector::UpVector : -Forward;
	return Context;
}

void UFRMovementFeedbackComponent::HandleWallRunUpStarted()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallClimbStart);
	}
	BroadcastMovementEvent(EFRMovementEvent::ClimbStarted, MakeWallContext(FRMovementFeedback::ClimbFXHeight), true);
}

void UFRMovementFeedbackComponent::HandleWallRunUpBoosted()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallClimbBoost);
	}
	const FFRMovementEventContext Context = MakeWallContext(FRMovementFeedback::BoostFXHeight);
	BroadcastMovementEvent(EFRMovementEvent::ClimbBoosted, Context, true);
	if (const UFRCharacterMovementComponent* Movement = BoundMovement.Get())
	{
		ScoreAction(EFRParkourAction::ClimbBoost, Movement->GetLastWallActor(), Context.Location);
	}
}

void UFRMovementFeedbackComponent::NotifyFallImpact(const FVector& Location, const FVector& Normal)
{
	if (IsValid(Sounds))
	{
		FRSound::Play2D(this, Sounds->FallImpact, false);
	}
	FFRMovementEventContext Context;
	Context.Location = Location;
	Context.Normal = Normal.IsNearlyZero() ? FVector::UpVector : Normal;
	BroadcastMovementEvent(EFRMovementEvent::FallImpact, Context, false);
}

void UFRMovementFeedbackComponent::NotifyRespawned()
{
	FFRMovementEventContext Context;
	Context.Location = GetFeetLocation();
	BroadcastMovementEvent(EFRMovementEvent::Respawned, Context, true);
}

void UFRMovementFeedbackComponent::HandleBonusCollected(float Seconds)
{
	// 점수 오브젝트는 몸에 닿아 먹으므로 허리 높이에서 터뜨린다.
	FFRMovementEventContext Context;
	Context.Location = GetFeetLocation() + FVector(0.f, 0.f, FRMovementFeedback::BonusFXHeight);
	Context.Strength = FMath::Abs(Seconds);
	BroadcastMovementEvent(EFRMovementEvent::BonusCollected, Context, true);
}

void UFRMovementFeedbackComponent::NotifyJumped()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->Jump);
	}
	FFRMovementEventContext Context;
	Context.Location = GetFeetLocation();
	BroadcastMovementEvent(EFRMovementEvent::Jumped, Context, true);
}

void UFRMovementFeedbackComponent::HandleWallJumped()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallJump);
	}
	// 찬 벽면 (캡슐 옆, 허리 높이)에서 벽 바깥을 향해 터진다.
	const AFRRunnerCharacter* Owner = Runner.Get();
	const UFRCharacterMovementComponent* Movement = BoundMovement.Get();
	if (IsValid(Owner) && Movement)
	{
		const FVector WallNormal = Movement->GetWallRunNormal();
		const UCapsuleComponent* Capsule = Owner->GetCapsuleComponent();
		const float Radius = IsValid(Capsule) ? Capsule->GetScaledCapsuleRadius() : 0.f;
		FFRMovementEventContext Context;
		Context.Location = Owner->GetActorLocation() - WallNormal * Radius;
		Context.Normal = WallNormal.IsNearlyZero() ? FVector::UpVector : WallNormal;
		BroadcastMovementEvent(EFRMovementEvent::WallJumped, Context, true);
		ScoreAction(EFRParkourAction::WallJump, Movement->GetLastWallActor(), Context.Location);
	}
}

void UFRMovementFeedbackComponent::HandleParapetJumped()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->ParapetJump);
	}
	FFRMovementEventContext Context;
	Context.Location = GetFeetLocation() + FVector(0.f, 0.f, FRMovementFeedback::ParapetJumpFXHeight);
	BroadcastMovementEvent(EFRMovementEvent::ParapetJumped, Context, true);
	// 난간 박차기는 직전 Traversal(Vault)과 같은 난간이라 장애물 대신 위치로 구분한다.
	ScoreAction(EFRParkourAction::ParapetJump, nullptr, Context.Location);
}

void UFRMovementFeedbackComponent::HandleSlideUnderCover(const UPrimitiveComponent* Cover)
{
	// 슬라이딩 글자(SKRRT!)는 시작할 때 이미 떴으므로 여기서는 점수만.
	ScoreAction(EFRParkourAction::Slide, IsValid(Cover) ? Cover->GetOwner() : nullptr, GetFeetLocation());
}

void UFRMovementFeedbackComponent::NotifyTraversed(
	EFRParkourAction Action, const UObject* Obstacle, const FVector& Location)
{
	FFRMovementEventContext Context;
	Context.Action = Action;
	Context.Location = Location;
	BroadcastMovementEvent(EFRMovementEvent::Traversed, Context, true);
	ScoreAction(Action, Obstacle, Location);
}

void UFRMovementFeedbackComponent::ScoreAction(
	EFRParkourAction Action, const UObject* Obstacle, const FVector& Location) const
{
	if (IsFallPresentationActive())
	{
		return;
	}
	if (UFRRunSubsystem* Run = RunSubsystem.Get())
	{
		Run->NotifyParkourAction(Action, Obstacle, Location);
	}
}
