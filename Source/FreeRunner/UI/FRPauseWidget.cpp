// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRPauseWidget.h"
#include "Components/Button.h"

void UFRPauseWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ResumeButton->OnClicked.AddDynamic(this, &UFRPauseWidget::HandleResume);
	RestartButton->OnClicked.AddDynamic(this, &UFRPauseWidget::HandleRestart);
	RecordsButton->OnClicked.AddDynamic(this, &UFRPauseWidget::HandleRecords);
	TitleButton->OnClicked.AddDynamic(this, &UFRPauseWidget::HandleTitle);
}

void UFRPauseWidget::HandleResume()
{
	BroadcastAction(EFRMenuAction::Resume);
}

void UFRPauseWidget::HandleRestart()
{
	BroadcastAction(EFRMenuAction::Restart);
}

void UFRPauseWidget::HandleRecords()
{
	BroadcastAction(EFRMenuAction::Records);
}

void UFRPauseWidget::HandleTitle()
{
	BroadcastAction(EFRMenuAction::Title);
}
