// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRMovementFXComponent.h"
#include "Character/FRRunnerCharacter.h"
#include "Core/FRFXSet.h"
#include "Core/FRLogChannels.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace FRMovementFX
{
	/** 나이아가라 시스템 사용자 파라미터 이름 (build_fx.py가 시스템마다 만든다). */
	const FName ColorParam(TEXT("User.Color"));
	const FName ScaleParam(TEXT("User.Scale"));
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
