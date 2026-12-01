// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FRDebugHUD.generated.h"

/**
 * 임시 HUD. 타이머·패널티·보너스·결과를 캔버스 글자로 보여 준다.
 * 아트 단계에서 카툰풍 위젯 HUD로 교체한다. (UFRRunSubsystem 델리게이트를 같이 쓰면 된다)
 */
UCLASS()
class FREERUNNER_API AFRDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
