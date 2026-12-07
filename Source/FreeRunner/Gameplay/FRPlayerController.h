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
 * 게임 루프 입력(재시작·일시정지)을 FreeRunner 전용 입력 매핑으로 추가하고,
 * 개발 빌드에서는 숫자 키 1~9로 AFRDebugTeleportPoint 지점에 순간이동한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFRPlayerController();

	/** 일시정지 키(Esc·P·패드 Start)를 눌렀다. 화면 처리는 구독한 HUD가 맡는다 (게임플레이 코드는 UI를 모른다). */
	FSimpleMulticastDelegate OnPauseRequested;

	/** 메뉴가 열린 동안 재시작·디버그 순간이동 키를 막는다. 일시정지 키는 막지 않는다. */
	void SetRunInputBlocked(bool bBlocked) { bRunInputBlocked = bBlocked; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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

	/** 일시정지 입력. 일시정지 중에도 들어오도록 입력 에셋의 bTriggerWhenPaused를 켠다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Input")
	TSoftObjectPtr<UInputAction> PauseAction;

	/**
	 * 시작·엔딩 연출 건너뛰기 입력 (기본: 샘플 점프 IA_Jump). 연출 중에는 캐릭터 입력이 꺼져 있어 컨트롤러가 받는다.
	 * 일시정지 키도 연출 중에는 건너뛰기로 쓴다 (AFRHUD).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Input")
	TSoftObjectPtr<UInputAction> SkipPresentationAction;

private:
	void HandleSkipPresentation(const FInputActionValue& Value);

	void HandleRestart(const FInputActionValue& Value);
	void HandlePause(const FInputActionValue& Value);

	/** 디버그 키 입력을 슬롯 번호로 바꿔 순간이동을 요청한다. */
	void HandleDebugTeleportKey(FKey Key, FInputActionValue Value);

	bool bRunInputBlocked = false;
};
