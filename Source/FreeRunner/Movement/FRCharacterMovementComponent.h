// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Core/FRTypes.h"
#include "FRCharacterMovementComponent.generated.h"

/**
 * FreeRunner 이동 컴포넌트. 파쿠르 동작을 CMC 커스텀 이동 모드(MOVE_Custom)로 확장하는 자리다.
 * 1단계에서는 엔진 기본 CMC와 동작이 같고, 이후 단계에서 PhysCustom에 모드별 처리를 추가한다.
 */
UCLASS(ClassGroup = (FreeRunner), meta = (BlueprintSpawnableComponent))
class FREERUNNER_API UFRCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	/** 현재 FreeRunner 커스텀 이동 모드. 커스텀 모드가 아니면 None. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	EFRCustomMovementMode GetFRCustomMovementMode() const;

	/** 지정한 FreeRunner 커스텀 이동 모드인지 확인한다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Movement")
	bool IsInFRCustomMovementMode(EFRCustomMovementMode Mode) const;
};
