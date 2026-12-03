// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRMenuWidget.h"
#include "Animation/WidgetAnimation.h"
#include "Components/Button.h"

void UFRMenuWidget::OpenMenu()
{
	StopAllAnimations();
	if (OpenAnim)
	{
		PlayAnimation(OpenAnim);
	}
	if (UButton* Focus = GetDefaultFocusButton())
	{
		Focus->SetKeyboardFocus();
	}
}

void UFRMenuWidget::NativeDestruct()
{
	OnMenuAction.Clear();
	Super::NativeDestruct();
}
