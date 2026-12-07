// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRPlayerController.h"
#include "Gameplay/FRDebugTeleportSubsystem.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Gameplay/FRPresentationSubsystem.h"
#include "Character/FRCameraModifier.h"
#include "Core/FRLogChannels.h"
#include "Camera/PlayerCameraManager.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"

namespace FRDebugTeleportKeys
{
	/** 슬롯 1~10에 대응하는 키 (0 키 = 10번). 인덱스 + 1 = 슬롯 번호. */
	const FKey& GetKey(int32 Index)
	{
		static const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six,
			EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero};
		return Keys[Index];
	}
	constexpr int32 NumKeys = 10;
}

namespace FRPlayerControllerDefaults
{
	/** 샘플 점프 입력. 연출 건너뛰기 기본값. */
	const TCHAR* SkipActionPath = TEXT("/Game/Input/IA_Jump.IA_Jump");
}

AFRPlayerController::AFRPlayerController()
{
	SkipPresentationAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(FRPlayerControllerDefaults::SkipActionPath));
}

void AFRPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}
	// 속도감 연출: 샘플 카메라 리그 결과 위에 덧입힌다.
	if (IsValid(PlayerCameraManager) &&
		!PlayerCameraManager->FindCameraModifierByClass(UFRCameraModifier::StaticClass()))
	{
		PlayerCameraManager->AddNewCameraModifier(UFRCameraModifier::StaticClass());
	}
	// 작은 입력 에셋이라 시작 시점에 동기 로드한다.
	if (UInputMappingContext* Context = RunMappingContext.LoadSynchronous())
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			InputSubsystem->AddMappingContext(Context, RunMappingPriority);
		}
	}
	else
	{
		UE_LOG(LogFRGameplay, Warning,
			TEXT("RunMappingContext가 지정되지 않아 재시작 키가 동작하지 않습니다. (PC_FR 기본값 확인)"));
	}
}

void AFRPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	OnPauseRequested.Clear();
	Super::EndPlay(EndPlayReason);
}

void AFRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		return;
	}

	if (UInputAction* Restart = RestartAction.LoadSynchronous())
	{
		EnhancedInput->BindAction(Restart, ETriggerEvent::Started, this, &AFRPlayerController::HandleRestart);
	}
	if (UInputAction* Pause = PauseAction.LoadSynchronous())
	{
		EnhancedInput->BindAction(Pause, ETriggerEvent::Started, this, &AFRPlayerController::HandlePause);
	}
	else
	{
		UE_LOG(LogFRGameplay, Warning,
			TEXT("PauseAction이 지정되지 않아 일시정지 키가 동작하지 않습니다. (PC_FR 기본값 확인)"));
	}
	if (UInputAction* Skip = SkipPresentationAction.LoadSynchronous())
	{
		EnhancedInput->BindAction(Skip, ETriggerEvent::Started, this, &AFRPlayerController::HandleSkipPresentation);
	}

	// Enhanced Input의 디버그 키 바인딩은 Shipping 빌드에서 자동으로 빠진다.
	for (int32 Index = 0; Index < FRDebugTeleportKeys::NumKeys; ++Index)
	{
		EnhancedInput->BindDebugKey(
			FRDebugTeleportKeys::GetKey(Index), IE_Pressed, this, &AFRPlayerController::HandleDebugTeleportKey);
	}
}

void AFRPlayerController::HandleRestart(const FInputActionValue& Value)
{
	if (bRunInputBlocked)
	{
		return;
	}
	if (UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Run->RestartRun();
	}
}

void AFRPlayerController::HandleSkipPresentation(const FInputActionValue& Value)
{
	UFRPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UFRPresentationSubsystem>();
	if (IsValid(Presentation) && Presentation->IsPlaying() && !IsPaused())
	{
		Presentation->Skip();
	}
}

void AFRPlayerController::HandlePause(const FInputActionValue& Value)
{
	OnPauseRequested.Broadcast();
}

void AFRPlayerController::HandleDebugTeleportKey(FKey Key, FInputActionValue Value)
{
	if (bRunInputBlocked)
	{
		return;
	}
	for (int32 Index = 0; Index < FRDebugTeleportKeys::NumKeys; ++Index)
	{
		if (Key == FRDebugTeleportKeys::GetKey(Index))
		{
			if (UFRDebugTeleportSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRDebugTeleportSubsystem>())
			{
				Subsystem->TeleportToSlot(this, Index + 1);
			}
			return;
		}
	}
}
