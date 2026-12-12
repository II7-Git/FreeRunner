// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRCameraModifier.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "Character/FRMovementFXComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace FRCameraModifier
{
	/** 카메라를 물릴 때 벽을 확인하는 구의 반지름 (cm). 샘플 리그의 카메라 충돌 탐침과 비슷한 크기. */
	constexpr float PullBackProbeRadius = 12.f;
	/** 막힌 곳에서 이만큼 앞에 멈춘다 (cm). */
	constexpr float PullBackWallMargin = 8.f;
	/** 막혔다가 풀릴 때 다시 뒤로 가는 빠르기 (FInterpTo 속도). 막힐 때는 바로 당긴다. */
	constexpr float PullBackRecoverSpeed = 4.f;
}

UFRMovementFeedbackComponent* UFRCameraModifier::GetFeedback()
{
	APawn* Pawn = CameraOwner ? CameraOwner->GetViewTargetPawn() : nullptr;
	if (Pawn != CachedPawn.Get())
	{
		CachedPawn = Pawn;
		CachedFeedback = IsValid(Pawn) ? Pawn->FindComponentByClass<UFRMovementFeedbackComponent>() : nullptr;
		CachedFX = IsValid(Pawn) ? Pawn->FindComponentByClass<UFRMovementFXComponent>() : nullptr;
	}
	return CachedFeedback.Get();
}

void UFRCameraModifier::ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation, float FOV,
	FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV)
{
	Super::ModifyCamera(DeltaTime, ViewLocation, ViewRotation, FOV, NewViewLocation, NewViewRotation, NewFOV);

	UFRMovementFeedbackComponent* Feedback = GetFeedback();
	if (!Feedback)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const bool bPaused = World && World->IsPaused();
	Feedback->SetPaused(bPaused);
	if (!bPaused)
	{
		// 낙하 슬로우 모션 중에도 연출이 느려지지 않게 실제 프레임 시간으로 갱신한다.
		Feedback->UpdateFeedback(static_cast<float>(FApp::GetDeltaTime()));
	}
	UFRMovementFXComponent* FX = CachedFX.Get();
	if (FX && !bPaused)
	{
		FX->UpdateComicCut();
	}

	// 내려다보는 각도를 먼저 넣고 그 시선 반대쪽으로 물려야 카메라가 위로 올라가며 캐릭터를 계속 비춘다.
	NewViewRotation.Pitch -= Feedback->GetCameraPitchDown();
	ApplyPullBack(*Feedback, NewViewLocation, NewViewRotation);

	NewFOV += Feedback->GetFOVBonus() - (FX ? FX->GetFOVPunch() : 0.f);
	NewViewRotation.Roll += Feedback->GetRoll();
	NewViewRotation.Pitch -= Feedback->GetShakePitch();
	NewViewLocation.Z -= Feedback->GetShakeDrop();
}

void UFRCameraModifier::ApplyPullBack(
	const UFRMovementFeedbackComponent& Feedback, FVector& ViewLocation, const FRotator& ViewRotation)
{
	using namespace FRCameraModifier;
	const float Desired = Feedback.GetCameraPullBack();
	const UWorld* World = GetWorld();
	if (Desired <= KINDA_SMALL_NUMBER || !World)
	{
		AppliedPullBack = 0.f;
		return;
	}
	// 샘플 리그가 이미 벽을 피한 위치에서 시선 반대쪽(+ 조금 위)으로 물린다. 벽에 막히면 그 앞까지만.
	const FVector Offset = -ViewRotation.Vector() * Desired + FVector(0.f, 0.f, Feedback.GetCameraLift());
	const FVector Target = ViewLocation + Offset;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRCameraPullBack), false, CachedPawn.Get());
	FHitResult Hit;
	float Allowed = 1.f;
	bool bBlocked = World->SweepSingleByChannel(Hit, ViewLocation, Target, FQuat::Identity, ECC_Camera,
		FCollisionShape::MakeSphere(PullBackProbeRadius), Params);
	if (bBlocked && Hit.bStartPenetrating)
	{
		// 벽 달리기처럼 샘플 리그가 카메라를 벽에 바짝 붙여 둔 경우, 구가 시작부터 벽에 겹쳐 거리 0으로 막혔다
		// (카메라가 캐릭터 몸 위치까지 붙음, 2026-12-08 PIE). 그때는 선으로 다시 재서 벽을 따라 물린다.
		bBlocked = World->LineTraceSingleByChannel(Hit, ViewLocation, Target, ECC_Camera, Params);
	}
	if (bBlocked)
	{
		const float Length = Offset.Size();
		Allowed = Length > KINDA_SMALL_NUMBER ? FMath::Max(Hit.Distance - PullBackWallMargin, 0.f) / Length : 0.f;
	}
	// 벽에 막히면 바로 당기고, 풀리면 천천히 돌아간다 (모퉁이를 돌 때 카메라가 튀지 않게).
	AppliedPullBack = Allowed < AppliedPullBack
		? Allowed
		: FMath::FInterpTo(AppliedPullBack, Allowed, static_cast<float>(FApp::GetDeltaTime()), PullBackRecoverSpeed);
	ViewLocation += Offset * AppliedPullBack;
}

void UFRCameraModifier::ModifyPostProcess(
	float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	Super::ModifyPostProcess(DeltaTime, PostProcessBlendWeight, PostProcessSettings);

	// 세기는 머티리얼 파라미터로 주고, 블렌더블은 그릴 때만 넣는다 (평소 비용 0).
	const UFRMovementFXComponent* FX = CachedFX.Get();
	UMaterialInstanceDynamic* Comic = FX ? FX->GetComicCutMaterial() : nullptr;
	if (IsValid(Comic) && FX->GetComicCutAlpha() > KINDA_SMALL_NUMBER)
	{
		PostProcessBlendWeight = 1.f;
		PostProcessSettings.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, Comic));
	}
	const UFRMovementFeedbackComponent* Feedback = CachedFeedback.Get();
	UMaterialInstanceDynamic* Lines = Feedback ? Feedback->GetSpeedLinesMaterial() : nullptr;
	if (IsValid(Lines) && Feedback->GetSpeedLinesAlpha() > KINDA_SMALL_NUMBER)
	{
		PostProcessBlendWeight = 1.f;
		PostProcessSettings.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, Lines));
	}
}
