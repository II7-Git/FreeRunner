// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "FRTypes.generated.h"

/**
 * FreeRunner 커스텀 이동 모드. CMC의 MOVE_Custom과 함께 CustomMovementMode 값으로 쓴다.
 * 새 파쿠르 동작(슬라이딩, 벽 달리기 등)은 단계별로 여기에 추가한다.
 */
UENUM(BlueprintType)
enum class EFRCustomMovementMode : uint8
{
	None	UMETA(DisplayName = "None"),
	Slide	UMETA(DisplayName = "Slide"),
};
