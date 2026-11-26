// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FRPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * FreeRunner 플레이어 컨트롤러의 C++ 기반 클래스. PC_FR(PC_Sandbox 복제본)이 부모로 쓴다.
 * 게임 루프 입력(재시작)을 FreeRunner 전용 입력 매핑으로 추가하고,
 * 개발 빌드에서는 숫자 키 1~9로 AFRDebugTeleportPoint 지점에 순간이동한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	/** 샘플 입력(IMC_Sandbox)에 더해 추가하는 FreeRunner 입력 매핑. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Input")
	TSoftObjectPtr<UInputMappingContext> RunMappingContext;

	/** 샘플 매핑보다 우선하도록 높은 값을 준다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Input")
	int32 RunMappingPriority = 1;

	/** 판 재시작 입력. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Input")
	TSoftObjectPtr<UInputAction> RestartAction;

private:
	void HandleRestart(const FInputActionValue& Value);

	/** 디버그 키 입력을 슬롯 번호로 바꿔 순간이동을 요청한다. */
	void HandleDebugTeleportKey(FKey Key, FInputActionValue Value);
};
