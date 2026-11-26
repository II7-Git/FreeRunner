// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** 일반 / 게임 흐름 로그 */
FREERUNNER_API DECLARE_LOG_CATEGORY_EXTERN(LogFR, Log, All);

/** 이동·파쿠르(Traversal, 점프, 벽 달리기 등) 로그 */
FREERUNNER_API DECLARE_LOG_CATEGORY_EXTERN(LogFRMovement, Log, All);

/** 게임 루프(체크포인트, 타이머, 리스폰) 로그 */
FREERUNNER_API DECLARE_LOG_CATEGORY_EXTERN(LogFRGameplay, Log, All);
