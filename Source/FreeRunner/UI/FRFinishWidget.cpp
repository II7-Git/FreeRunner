// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRFinishWidget.h"
#include "UI/FRUIFormat.h"
#include "Animation/WidgetAnimation.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UFRFinishWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	YesButton->OnClicked.AddDynamic(this, &UFRFinishWidget::HandleYesClicked);
	NoButton->OnClicked.AddDynamic(this, &UFRFinishWidget::HandleNoClicked);
	ChoicePanel->SetVisibility(ESlateVisibility::Collapsed);
}

void UFRFinishWidget::NativeDestruct()
{
	OnRestartChosen.Clear();
	OnStayChosen.Clear();
	Super::NativeDestruct();
}

void UFRFinishWidget::ShowIntro(const FFRRunResult& Result, const FFRRunRecord* BestRecord)
{
	const FFRRunRecord& Record = Result.Record;
	TotalTimeText->SetText(FRUIFormat::RaceTime(Record.TotalTime));
	if (TotalScoreText)
	{
		TotalScoreText->SetText(FText::FromString(FRUIFormat::Score(Record.TotalScore) + TEXT(" PTS")));
	}
	if (ScoreBreakdownText)
	{
		ScoreBreakdownText->SetText(FText::FromString(FString::Printf(TEXT("TIME %s  +  PARKOUR %s  (%d %s)"),
			*FRUIFormat::Score(Record.TimeScore), *FRUIFormat::Score(Record.ActionScore), Record.ActionCount,
			Record.ActionCount == 1 ? TEXT("MOVE") : TEXT("MOVES"))));
	}
	BreakdownText->SetText(FText::FromString(FString::Printf(TEXT("RUN %s    FALLS %d (%s)    BONUS %d (%s)"),
		*FRUIFormat::RaceTime(Record.RunTime).ToString(), Record.FallCount,
		*FRUIFormat::SignedSeconds(Record.PenaltyTime).ToString(), Record.BonusCount,
		*FRUIFormat::SignedSeconds(-Record.BonusTime).ToString())));

	FString Rank;
	if (Result.bDebugRun)
	{
		Rank = TEXT("DEBUG RUN - NOT SAVED");
	}
	else if (Result.Rank == 1)
	{
		Rank = TEXT("NEW BEST!");
	}
	else
	{
		Rank = Result.Rank > 0 ? FString::Printf(TEXT("RANK #%d"), Result.Rank) : FString(TEXT("NOT IN TOP 10"));
		if (BestRecord)
		{
			Rank += FString::Printf(TEXT("    BEST %s"), *FRUIFormat::Score(BestRecord->TotalScore));
		}
	}
	RankText->SetText(FText::FromString(Rank));

	ChoicePanel->SetVisibility(ESlateVisibility::Collapsed);
	StopAllAnimations();
	if (IntroAnim)
	{
		PlayAnimation(IntroAnim);
	}
}

void UFRFinishWidget::ShowChoice()
{
	ChoicePanel->SetVisibility(ESlateVisibility::Visible);
	if (ChoiceAnim)
	{
		PlayAnimation(ChoiceAnim);
	}
	YesButton->SetKeyboardFocus();
}

void UFRFinishWidget::HandleYesClicked()
{
	OnRestartChosen.Broadcast();
}

void UFRFinishWidget::HandleNoClicked()
{
	OnStayChosen.Broadcast();
}
