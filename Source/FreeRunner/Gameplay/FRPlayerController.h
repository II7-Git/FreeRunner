// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FRPlayerController.generated.h"

struct FInputActionValue;

/**
 * FreeRunner 플레이어 컨트롤러의 C++ 기반 클래스. PC_FR(PC_Sandbox 복제본)이 부모로 쓴다.
 * 개발 빌드에서는 숫자 키 1~9로 AFRDebugTeleportPoint 지점에 순간이동한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void SetupInputComponent() override;

private:
	/** 디버그 키 입력을 슬롯 번호로 바꿔 순간이동을 요청한다. */
	void HandleDebugTeleportKey(FKey Key, FInputActionValue Value);
};
