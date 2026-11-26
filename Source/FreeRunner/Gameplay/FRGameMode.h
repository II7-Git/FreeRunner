// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FRGameMode.generated.h"

/**
 * FreeRunner 게임 모드의 C++ 기반 클래스. GM_FR(GM_Sandbox 복제본)이 부모로 쓴다.
 * 게임 루프(체크포인트, 리스폰)는 4단계에서 UFRRunSubsystem과 함께 추가한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRGameMode : public AGameModeBase
{
	GENERATED_BODY()
};
