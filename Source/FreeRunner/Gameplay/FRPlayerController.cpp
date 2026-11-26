// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRPlayerController.h"
#include "Gameplay/FRDebugTeleportSubsystem.h"
#include "EnhancedInputComponent.h"
#include "InputCoreTypes.h"

namespace FRDebugTeleportKeys
{
	/** 슬롯 1~9에 대응하는 키. 인덱스 + 1 = 슬롯 번호. */
	const FKey& GetKey(int32 Index)
	{
		static const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		return Keys[Index];
	}
	constexpr int32 NumKeys = 9;
}

void AFRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Enhanced Input의 디버그 키 바인딩은 Shipping 빌드에서 자동으로 빠진다.
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		for (int32 Index = 0; Index < FRDebugTeleportKeys::NumKeys; ++Index)
		{
			EnhancedInput->BindDebugKey(FRDebugTeleportKeys::GetKey(Index), IE_Pressed, this, &AFRPlayerController::HandleDebugTeleportKey);
		}
	}
}

void AFRPlayerController::HandleDebugTeleportKey(FKey Key, FInputActionValue Value)
{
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
