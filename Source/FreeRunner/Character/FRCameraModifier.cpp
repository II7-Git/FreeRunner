// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRCameraModifier.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

UFRMovementFeedbackComponent* UFRCameraModifier::GetFeedback()
{
	APawn* Pawn = CameraOwner ? CameraOwner->GetViewTargetPawn() : nullptr;
	if (Pawn != CachedPawn.Get())
	{
		CachedPawn = Pawn;
		CachedFeedback = IsValid(Pawn) ? Pawn->FindComponentByClass<UFRMovementFeedbackComponent>() : nullptr;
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

	NewFOV += Feedback->GetFOVBonus();
	NewViewRotation.Roll += Feedback->GetRoll();
	NewViewRotation.Pitch -= Feedback->GetShakePitch();
	NewViewLocation.Z -= Feedback->GetShakeDrop();
}

void UFRCameraModifier::ModifyPostProcess(
	float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	Super::ModifyPostProcess(DeltaTime, PostProcessBlendWeight, PostProcessSettings);

	const UFRMovementFeedbackComponent* Feedback = CachedFeedback.Get();
	UMaterialInstanceDynamic* Lines = Feedback ? Feedback->GetSpeedLinesMaterial() : nullptr;
	if (!IsValid(Lines) || Feedback->GetSpeedLinesAlpha() <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	// 세기는 머티리얼 파라미터로 주고, 블렌더블은 그릴 때만 넣는다.
	PostProcessBlendWeight = 1.f;
	PostProcessSettings.WeightedBlendables.Array.Add(FWeightedBlendable(1.f, Lines));
}
