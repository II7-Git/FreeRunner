// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRGameMode.h"
#include "Gameplay/FRDebugHUD.h"

AFRGameMode::AFRGameMode()
{
	// 카툰 UI(위젯)를 만들기 전까지 임시 HUD를 쓴다.
	HUDClass = AFRDebugHUD::StaticClass();
}
