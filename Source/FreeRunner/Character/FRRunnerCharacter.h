// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FRRunnerCharacter.generated.h"

class UFRCharacterMovementComponent;

/**
 * FreeRunner 플레이어 캐릭터의 C++ 기반 클래스.
 * GASP의 SandboxCharacter_CMC 복제본(BP_FRRunner)이 이 클래스를 부모로 쓴다.
 * 이동 컴포넌트를 UFRCharacterMovementComponent로 교체하는 것 외에는 ACharacter와 동작이 같다.
 * 입력·속도 계산 등 샘플 로직은 BP에 그대로 두고, 새 기능만 C++로 추가한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRRunnerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFRRunnerCharacter(const FObjectInitializer& ObjectInitializer);

	/** FreeRunner 이동 컴포넌트. 생성자에서 교체하므로 항상 유효하다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Character")
	UFRCharacterMovementComponent* GetFRMovementComponent() const;
};
