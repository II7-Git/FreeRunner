// Copyright Epic Games, Inc. All Rights Reserved.

#include "Movement/FRCharacterMovementComponent.h"

EFRCustomMovementMode UFRCharacterMovementComponent::GetFRCustomMovementMode() const
{
	if (MovementMode != MOVE_Custom)
	{
		return EFRCustomMovementMode::None;
	}
	return static_cast<EFRCustomMovementMode>(CustomMovementMode);
}

bool UFRCharacterMovementComponent::IsInFRCustomMovementMode(EFRCustomMovementMode Mode) const
{
	return Mode != EFRCustomMovementMode::None && GetFRCustomMovementMode() == Mode;
}
