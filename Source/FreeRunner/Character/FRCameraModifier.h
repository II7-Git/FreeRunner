// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "FRCameraModifier.generated.h"

class APawn;
class UFRMovementFeedbackComponent;
class UFRMovementFXComponent;

/**
 * 플레이어 카메라 결과에 속도감 연출을 덧입힌다 (카메라 거리, 시야각, 벽 달리기 기울임, 착지 흔들림, 속도선 후처리,
 * 큰 동작의 만화 컷 후처리·시야각 펀치).
 * 샘플 Gameplay Camera 리그는 고치지 않고, 리그가 만든 시점 위에 마지막으로 적용한다.
 * 값은 바라보는 폰의 UFRMovementFeedbackComponent가 계산하며, 이 수정자가 카메라 갱신마다 그 갱신을 부른다.
 * AFRPlayerController::BeginPlay가 카메라 매니저에 추가한다.
 */
UCLASS()
class FREERUNNER_API UFRCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	virtual void ModifyCamera(float DeltaTime, FVector ViewLocation, FRotator ViewRotation, float FOV,
		FVector& NewViewLocation, FRotator& NewViewRotation, float& NewFOV) override;
	virtual void ModifyPostProcess(
		float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;

private:
	/** 카메라를 연출 컴포넌트가 정한 거리만큼 뒤로 물린다. 벽에 막히면 그 앞에서 멈춘다. */
	void ApplyPullBack(
		const UFRMovementFeedbackComponent& Feedback, FVector& ViewLocation, const FRotator& ViewRotation);

	/** 지금 바라보는 폰의 연출 컴포넌트. 폰이 바뀔 때만 다시 찾는다. */
	UFRMovementFeedbackComponent* GetFeedback();

	TWeakObjectPtr<APawn> CachedPawn;
	TWeakObjectPtr<UFRMovementFeedbackComponent> CachedFeedback;
	TWeakObjectPtr<UFRMovementFXComponent> CachedFX;
	/** 지금 적용 중인 물림 비율 (0~1, 벽에 막힌 만큼 줄어든다). */
	float AppliedPullBack = 0.f;
};
