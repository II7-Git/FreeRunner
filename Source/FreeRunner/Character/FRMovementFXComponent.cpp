// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRMovementFXComponent.h"
#include "Character/FRRunnerCharacter.h"
#include "Core/FRFXSet.h"
#include "Core/FRLogChannels.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace FRMovementFX
{
	/** 나이아가라 시스템 사용자 파라미터 이름 (build_fx.py가 시스템마다 만든다). */
	const FName ColorParam(TEXT("User.Color"));
	const FName ScaleParam(TEXT("User.Scale"));
	/** 만화 컷 머티리얼 파라미터 (build_comic.py가 만든다). */
	const FName ComicAmountParam(TEXT("Amount"));
	const FName ComicAgeParam(TEXT("Age"));
	const FName ComicTintParam(TEXT("Tint"));
	/** 시야각 펀치가 최대까지 들어가는 구간 (펀치 길이 대비). */
	constexpr float PunchAttackRatio = 0.15f;
	/** 이 배율에서 벗어나 있으면 다른 연출(낙하 슬로우 등)이 시간을 쥐고 있는 것으로 보고 히트스톱을 걸지 않는다. */
	constexpr float NormalTimeDilationTolerance = 0.01f;
}

UFRMovementFXComponent::UFRMovementFXComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	FXSet = TSoftObjectPtr<UFRFXSet>(FSoftObjectPath(FRFX::DefaultFXSetPath));
}

void UFRMovementFXComponent::BeginPlay()
{
	Super::BeginPlay();
	AFRRunnerCharacter* Owner = Cast<AFRRunnerCharacter>(GetOwner());
	Runner = Owner;
	if (!IsValid(Owner))
	{
		return;
	}
	// 이펙트 목록은 작은 데이터 에셋이라 시작할 때 한 번 동기 로드한다 (시스템도 함께 로드된다).
	Effects = FXSet.IsNull() ? nullptr : FXSet.LoadSynchronous();
	if (!IsValid(Effects))
	{
		UE_LOG(LogFR, Warning, TEXT("이펙트 목록을 찾지 못함: %s"), *FXSet.ToString());
		return;
	}
	if (IsValid(Effects->ComicCutMaterial))
	{
		ComicCutMID = UMaterialInstanceDynamic::Create(Effects->ComicCutMaterial, this);
		ComicCutMID->SetScalarParameterValue(FRMovementFX::ComicAmountParam, 0.f);
	}
	if (UFRMovementFeedbackComponent* Feedback = Owner->GetMovementFeedback())
	{
		BoundFeedback = Feedback;
		MovementEventHandle = Feedback->OnMovementEvent.AddUObject(this, &UFRMovementFXComponent::HandleMovementEvent);
	}
}

void UFRMovementFXComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UFRMovementFeedbackComponent* Feedback = BoundFeedback.Get())
	{
		Feedback->OnMovementEvent.Remove(MovementEventHandle);
	}
	MovementEventHandle.Reset();
	CancelComicCut();
	StopLoops(true);
	for (TObjectPtr<UNiagaraComponent>* Slot : {&WallRunTrailLeft, &WallRunTrailRight, &SlideSparks})
	{
		if (IsValid(*Slot))
		{
			(*Slot)->DestroyComponent();
		}
		*Slot = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool UFRMovementFXComponent::PassCooldown(EFRMovementEvent Event)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const int32 Index = static_cast<int32>(Event);
	const double Now = World->GetTimeSeconds();
	if (LastSpawnTime[Index] > 0.0 && Now - LastSpawnTime[Index] < RepeatCooldown)
	{
		return false;
	}
	LastSpawnTime[Index] = Now;
	return true;
}

void UFRMovementFXComponent::HandleMovementEvent(EFRMovementEvent Event, const FFRMovementEventContext& Context)
{
	if (!IsValid(Effects))
	{
		return;
	}
	switch (Event)
	{
	case EFRMovementEvent::Jumped:
		if (PassCooldown(Event))
		{
			SpawnBurst(Effects->Jump, Context.Location, Context.Normal, 1.f);
		}
		break;
	case EFRMovementEvent::Landed:
	{
		const float Speed = Context.Strength;
		if (Speed < Effects->LandMinSpeed || !PassCooldown(Event))
		{
			break;
		}
		const float Alpha = Effects->LandMaxSpeed > Effects->LandMinSpeed
			? FMath::Clamp((Speed - Effects->LandMinSpeed) / (Effects->LandMaxSpeed - Effects->LandMinSpeed), 0.f, 1.f)
			: 1.f;
		const float Scale = FMath::Lerp(1.f, Effects->LandMaxScale, Alpha);
		SpawnBurst(Effects->Land, Context.Location, Context.Normal, Scale);
		if (Speed >= Effects->LandHeavySpeed)
		{
			SpawnBurst(Effects->LandHeavy, Context.Location, Context.Normal, Scale);
		}
		break;
	}
	case EFRMovementEvent::WallJumped:
		if (PassCooldown(Event))
		{
			SpawnBurst(Effects->WallJump, Context.Location, Context.Normal, 1.f);
		}
		break;
	case EFRMovementEvent::WallRunStarted:
		SetLoopActive(WallRunTrailLeft, Effects->WallRunTrail, FootBoneLeft, true);
		SetLoopActive(WallRunTrailRight, Effects->WallRunTrail, FootBoneRight, true);
		break;
	case EFRMovementEvent::WallRunEnded:
		SetLoopActive(WallRunTrailLeft, Effects->WallRunTrail, FootBoneLeft, false);
		SetLoopActive(WallRunTrailRight, Effects->WallRunTrail, FootBoneRight, false);
		break;
	case EFRMovementEvent::SlideStarted:
		SetLoopActive(SlideSparks, Effects->Slide, NAME_None, true);
		break;
	case EFRMovementEvent::SlideEnded:
		SetLoopActive(SlideSparks, Effects->Slide, NAME_None, false);
		break;
	case EFRMovementEvent::ClimbStarted:
		SpawnBurstOnce(Event, Effects->ClimbStart, Context);
		break;
	case EFRMovementEvent::ClimbBoosted:
		SpawnBurstOnce(Event, Effects->ClimbBoost, Context);
		break;
	case EFRMovementEvent::ParapetJumped:
		SpawnBurstOnce(Event, Effects->ParapetJump, Context);
		break;
	case EFRMovementEvent::SpeedBurst:
		SpawnBurstOnce(Event, Effects->SpeedBurst, Context);
		break;
	case EFRMovementEvent::FallImpact:
		SpawnBurstOnce(Event, Effects->FallImpact, Context);
		break;
	case EFRMovementEvent::Respawned:
		SpawnBurstOnce(Event, Effects->Respawn, Context);
		break;
	case EFRMovementEvent::BonusCollected:
		SpawnBurstOnce(Event, Effects->Bonus, Context);
		break;
	case EFRMovementEvent::Reset:
		StopLoops(true);
		CancelComicCut();
		break;
	case EFRMovementEvent::Traversed:
		// 샘플 Traversal은 효과 글자·점수만 (이펙트 목록 DA_FX에 항목이 없다).
		break;
	case EFRMovementEvent::Count:
		break;
	}
}

void UFRMovementFXComponent::SpawnBurstOnce(
	EFRMovementEvent Event, const FFRFXCue& Cue, const FFRMovementEventContext& Context)
{
	if (PassCooldown(Event))
	{
		SpawnBurst(Cue, Context.Location, Context.Normal, 1.f);
	}
}

void UFRMovementFXComponent::SpawnBurst(
	const FFRFXCue& Cue, const FVector& Location, const FVector& Normal, float ScaleMultiplier)
{
	StartComicCut(Cue);
	if (!Cue.IsSet())
	{
		return;
	}
	const FVector Up = Normal.IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
	const FRotator Rotation = FRotationMatrix::MakeFromZ(Up).Rotator();
	// 엔진 풀에서 컴포넌트를 재사용한다. 색·크기를 넣은 뒤 켜야 첫 프레임부터 반영된다.
	UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		this, Cue.System, Location, Rotation, FVector::OneVector, true, false, ENCPoolMethod::AutoRelease, true);
	if (!IsValid(Component))
	{
		return;
	}
	Component->SetVariableLinearColor(FRMovementFX::ColorParam, Cue.Color);
	Component->SetVariableFloat(FRMovementFX::ScaleParam, Cue.Scale * ScaleMultiplier);
	Component->Activate(true);
	UE_LOG(LogFRMovement, Verbose, TEXT("FX: %s (크기 %.2f)"), *Cue.System->GetName(), Cue.Scale * ScaleMultiplier);
}

void UFRMovementFXComponent::SetLoopActive(
	TObjectPtr<UNiagaraComponent>& Slot, const FFRFXCue& Cue, FName Bone, bool bActive)
{
	if (!bActive)
	{
		// 꼬리는 남은 입자 수명 동안 자연스럽게 사라진다.
		if (IsValid(Slot) && Slot->IsActive())
		{
			Slot->Deactivate();
		}
		return;
	}
	if (!Cue.IsSet())
	{
		return;
	}
	AFRRunnerCharacter* Owner = Runner.Get();
	USkeletalMeshComponent* Mesh = IsValid(Owner) ? Owner->GetMesh() : nullptr;
	if (!IsValid(Mesh))
	{
		return;
	}
	if (!IsValid(Slot))
	{
		// 숨긴 마네킹 메시도 애니메이션이 계속 돌아 본 위치가 맞다 (외형은 VisualOverride가 그린다).
		Slot = UNiagaraFunctionLibrary::SpawnSystemAttached(Cue.System, Mesh, Bone, FVector::ZeroVector,
			FRotator::ZeroRotator, EAttachLocation::SnapToTarget, false, false, ENCPoolMethod::None, true);
		if (!IsValid(Slot))
		{
			return;
		}
	}
	Slot->SetVariableLinearColor(FRMovementFX::ColorParam, Cue.Color);
	Slot->SetVariableFloat(FRMovementFX::ScaleParam, Cue.Scale);
	Slot->Activate(true);
	UE_LOG(LogFRMovement, Verbose, TEXT("FX 켬: %s"), *Cue.System->GetName());
}

void UFRMovementFXComponent::StopLoops(bool bImmediate)
{
	for (TObjectPtr<UNiagaraComponent>* Slot : {&WallRunTrailLeft, &WallRunTrailRight, &SlideSparks})
	{
		if (IsValid(*Slot))
		{
			if (bImmediate)
			{
				(*Slot)->DeactivateImmediate();
			}
			else
			{
				(*Slot)->Deactivate();
			}
		}
	}
}

void UFRMovementFXComponent::StartComicCut(const FFRFXCue& Cue)
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Effects))
	{
		return;
	}
	const double Now = World->GetRealTimeSeconds();
	// 연속으로 오는 만화 컷은 사이사이를 약하게 해 리듬을 만든다 (펀치만 있는 항목은 연속으로 치지 않는다).
	float ChainScale = 1.f;
	if (Cue.ComicCut > KINDA_SMALL_NUMBER)
	{
		ComicChainIndex = Now - LastComicEventTime <= Effects->ComicChainWindow ? ComicChainIndex + 1 : 0;
		LastComicEventTime = Now;
		const int32 PeakEvery = FMath::Max(Effects->ComicChainPeakEvery, 1);
		// 처음 한 번과 PeakEvery번째마다(1·3·6·9번째…) 그대로 건다. 번호가 0부터라 % 만 쓰면 1·4·7번째가 됐다.
		const bool bPeak = ComicChainIndex == 0 || (ComicChainIndex + 1) % PeakEvery == 0;
		ChainScale = bPeak ? 1.f : Effects->ComicChainScale;
		UE_LOG(LogFRMovement, Verbose, TEXT("만화 컷: 연속 %d번째, 배수 %.2f"), ComicChainIndex + 1, ChainScale);
	}
	const float Strength = Cue.ComicCut * ChainScale;
	if (Strength > KINDA_SMALL_NUMBER && Strength >= CurrentComicAlpha)
	{
		ComicStartTime = Now;
		ComicStrength = Strength;
		ComicTint = Cue.Color;
		if (IsValid(ComicCutMID))
		{
			ComicCutMID->SetVectorParameterValue(FRMovementFX::ComicTintParam, ComicTint);
		}
	}
	const float Punch = Cue.FOVPunch * ChainScale;
	if (!FMath::IsNearlyZero(Punch) && FMath::Abs(Punch) >= FMath::Abs(CurrentFOVPunch))
	{
		PunchStartTime = Now;
		PunchAmount = Punch;
	}
	if (Cue.HitStop * ChainScale > KINDA_SMALL_NUMBER)
	{
		StartHitStop(Cue.HitStop * ChainScale);
	}
	UpdateComicCut();
}

void UFRMovementFXComponent::StartHitStop(float RealSeconds)
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(Effects))
	{
		return;
	}
	const float Current = UGameplayStatics::GetGlobalTimeDilation(this);
	const bool bOurs = AppliedHitStopDilation > 0.f && FMath::IsNearlyEqual(Current, AppliedHitStopDilation);
	if (!bOurs && !FMath::IsNearlyEqual(Current, 1.f, FRMovementFX::NormalTimeDilationTolerance))
	{
		return;
	}
	const float Dilation = Effects->HitStopTimeDilation;
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
	AppliedHitStopDilation = UGameplayStatics::GetGlobalTimeDilation(this);
	// 타이머도 늦춰진 시간으로 흐르므로 배율을 곱해 실제 시간 RealSeconds 뒤에 풀리게 한다 (연달아 오면 다시 잰다).
	World->GetTimerManager().SetTimer(HitStopTimer, this, &UFRMovementFXComponent::EndHitStop,
		FMath::Max(RealSeconds * AppliedHitStopDilation, KINDA_SMALL_NUMBER), false);
	UE_LOG(LogFRMovement, Verbose, TEXT("히트스톱 %.3f초 (배율 %.2f)"), RealSeconds, AppliedHitStopDilation);
}

void UFRMovementFXComponent::EndHitStop()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitStopTimer);
	}
	if (AppliedHitStopDilation > 0.f &&
		FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), AppliedHitStopDilation))
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	AppliedHitStopDilation = 0.f;
}

void UFRMovementFXComponent::CancelComicCut()
{
	EndHitStop();
	ComicStartTime = -1.0;
	PunchStartTime = -1.0;
	ComicStrength = 0.f;
	PunchAmount = 0.f;
	ComicChainIndex = 0;
	LastComicEventTime = -1000.0;
	CurrentComicAlpha = 0.f;
	CurrentFOVPunch = 0.f;
	if (IsValid(ComicCutMID))
	{
		ComicCutMID->SetScalarParameterValue(FRMovementFX::ComicAmountParam, 0.f);
	}
}

void UFRMovementFXComponent::UpdateComicCut()
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Effects) || (ComicStartTime < 0.0 && PunchStartTime < 0.0))
	{
		return;
	}
	const double Now = World->GetRealTimeSeconds();
	if (ComicStartTime >= 0.0)
	{
		const float Age = static_cast<float>(Now - ComicStartTime) / Effects->ComicCutDuration;
		if (Age >= 1.f)
		{
			ComicStartTime = -1.0;
			CurrentComicAlpha = 0.f;
		}
		else
		{
			// 앞쪽은 그대로 두고(한 컷으로 읽히는 시간) 뒤쪽에서 걷힌다. 걷히는 모양은 머티리얼이 Age로 그린다.
			const float Fade = FMath::SmoothStep(Effects->ComicCutHoldRatio, 1.f, Age);
			CurrentComicAlpha = ComicStrength * (1.f - Fade);
			if (IsValid(ComicCutMID))
			{
				ComicCutMID->SetScalarParameterValue(FRMovementFX::ComicAgeParam, Age);
			}
		}
		if (IsValid(ComicCutMID))
		{
			ComicCutMID->SetScalarParameterValue(FRMovementFX::ComicAmountParam, CurrentComicAlpha);
		}
	}
	if (PunchStartTime >= 0.0)
	{
		const float Age = static_cast<float>(Now - PunchStartTime) / Effects->FOVPunchDuration;
		if (Age >= 1.f)
		{
			PunchStartTime = -1.0;
			CurrentFOVPunch = 0.f;
		}
		else
		{
			const float Attack = FRMovementFX::PunchAttackRatio;
			const float Envelope =
				Age < Attack ? FMath::Sin(HALF_PI * Age / Attack) : 1.f - FMath::SmoothStep(Attack, 1.f, Age);
			CurrentFOVPunch = PunchAmount * Envelope;
		}
	}
}
