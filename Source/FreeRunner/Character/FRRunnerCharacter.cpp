// Copyright Epic Games, Inc. All Rights Reserved.

#include "Character/FRRunnerCharacter.h"
#include "Movement/FRCharacterMovementComponent.h"

AFRRunnerCharacter::AFRRunnerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFRCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// 샘플 BP가 Event Tick으로 이동·카메라를 갱신하므로 캐릭터 Tick은 엔진 기본값(켜짐)을 유지한다.
}

UFRCharacterMovementComponent* AFRRunnerCharacter::GetFRMovementComponent() const
{
	return CastChecked<UFRCharacterMovementComponent>(GetCharacterMovement());
}
