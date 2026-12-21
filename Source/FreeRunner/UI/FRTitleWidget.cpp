// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRTitleWidget.h"
#include "UI/FRUIFormat.h"
#include "Core/FRTypes.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UFRTitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	StartButton->OnClicked.AddDynamic(this, &UFRTitleWidget::HandleStart);
	RecordsButton->OnClicked.AddDynamic(this, &UFRTitleWidget::HandleRecords);
	QuitButton->OnClicked.AddDynamic(this, &UFRTitleWidget::HandleQuit);
}

void UFRTitleWidget::SetBestRecord(const FFRRunRecord* Best)
{
	if (!IsValid(BestText))
	{
		return;
	}
	if (Best)
	{
		BestText->SetText(FText::FromString(FString::Printf(TEXT("BEST %s PTS  /  %s"),
			*FRUIFormat::Score(Best->TotalScore), *FRUIFormat::RaceTime(Best->TotalTime).ToString())));
		BestText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		BestText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UFRTitleWidget::HandleStart()
{
	BroadcastAction(EFRMenuAction::Start);
}

void UFRTitleWidget::HandleRecords()
{
	BroadcastAction(EFRMenuAction::Records);
}

void UFRTitleWidget::HandleQuit()
{
	BroadcastAction(EFRMenuAction::Quit);
}
