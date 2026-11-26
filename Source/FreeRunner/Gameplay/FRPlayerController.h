// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FRPlayerController.generated.h"

/**
 * FreeRunner 플레이어 컨트롤러의 C++ 기반 클래스. PC_FR(PC_Sandbox 복제본)이 부모로 쓴다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRPlayerController : public APlayerController
{
	GENERATED_BODY()
};
