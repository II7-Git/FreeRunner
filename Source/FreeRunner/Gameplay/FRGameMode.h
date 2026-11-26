// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FRGameMode.generated.h"

/**
 * FreeRunner 게임 모드의 C++ 기반 클래스. GM_FR(GM_Sandbox 복제본)이 부모로 쓴다.
 * 게임 루프의 튜닝 값을 들고 있고, 판의 진행은 UFRRunSubsystem이 맡는다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFRGameMode();

	/** 옥상에서 떨어질 때마다 기록에 더하는 시간 (초). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0"))
	float FallPenaltySeconds = 10.f;

	/** 낙하 후 리스폰까지 기다리는 시간 (초). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0"))
	float RespawnDelaySeconds = 0.5f;
};
