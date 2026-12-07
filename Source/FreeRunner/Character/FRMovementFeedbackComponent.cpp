// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRMovementFeedbackComponent.h"
#include "Character/FRRunnerCharacter.h"
#include "Movement/FRCharacterMovementComponent.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Core/FRSoundSet.h"
#include "Components/AudioComponent.h"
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
		RunSubsystem = World->GetSubsystem<UFRRunSubsystem>();
	}

	// 효과음 목록은 작은 데이터 에셋이라 시작할 때 한 번 동기 로드한다.
	Sounds = SoundSet.IsNull() ? nullptr : SoundSet.LoadSynchronous();
	if (UFRCharacterMovementComponent* Movement = Owner->GetFRMovementComponent())
	{
		BoundMovement = Movement;
		Movement->OnWallRunStarted.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunStarted);
		Movement->OnWallRunUpStarted.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunUpStarted);
		Movement->OnWallRunUpBoosted.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallRunUpBoosted);
		Movement->OnWallJumped.AddUObject(this, &UFRMovementFeedbackComponent::HandleWallJumped);
		Movement->OnParapetJumped.AddUObject(this, &UFRMovementFeedbackComponent::HandleParapetJumped);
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
	if (UFRCharacterMovementComponent* Movement = BoundMovement.Get())
	{
		Movement->OnWallRunStarted.RemoveAll(this);
		Movement->OnWallRunUpStarted.RemoveAll(this);
		Movement->OnWallRunUpBoosted.RemoveAll(this);
		Movement->OnWallJumped.RemoveAll(this);
		Movement->OnParapetJumped.RemoveAll(this);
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
}

void UFRMovementFeedbackComponent::HandleWallRunUpStarted()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallClimbStart);
	}
}

void UFRMovementFeedbackComponent::HandleWallRunUpBoosted()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallClimbBoost);
	}
}

void UFRMovementFeedbackComponent::NotifyFallImpact()
{
	if (IsValid(Sounds))
	{
		FRSound::Play2D(this, Sounds->FallImpact, false);
	}
}

void UFRMovementFeedbackComponent::NotifyJumped()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->Jump);
	}
}

void UFRMovementFeedbackComponent::HandleWallJumped()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->WallJump);
	}
}

void UFRMovementFeedbackComponent::HandleParapetJumped()
{
	if (IsValid(Sounds))
	{
		PlayMovementSound(Sounds->ParapetJump);
	}
}
