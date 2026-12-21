// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRRecordsWidget.h"
#include "UI/FRUIFormat.h"
#include "Core/FRLogChannels.h"
#include "Core/FRTypes.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

namespace FRRecordsLayout
{
	/** 기록 저장 상위 개수와 같다 (기획서 5장). */
	constexpr int32 MaxRows = 10;
}

void UFRRecordsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BackButton->OnClicked.AddDynamic(this, &UFRRecordsWidget::HandleBack);

	Rows.Reset(FRRecordsLayout::MaxRows);
	for (int32 Index = 0; Index < FRRecordsLayout::MaxRows; ++Index)
	{
		FFRRecordRowWidgets Row;
		Row.Row = GetWidgetFromName(*FString::Printf(TEXT("RecRow_%d"), Index));
		Row.Score = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("Rec%d_Score"), Index)));
		Row.Total = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("Rec%d_Total"), Index)));
		Row.Parkour = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("Rec%d_Parkour"), Index)));
		Row.Falls = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("Rec%d_Falls"), Index)));
		Row.Bonus = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("Rec%d_Bonus"), Index)));
		Row.Date = Cast<UTextBlock>(GetWidgetFromName(*FString::Printf(TEXT("Rec%d_Date"), Index)));
		if (!Row.Row || !Row.Score || !Row.Total || !Row.Parkour || !Row.Falls || !Row.Bonus || !Row.Date)
		{
			UE_LOG(LogFR, Warning,
				TEXT("UFRRecordsWidget: %d번 줄 위젯이 없어 기록 표를 쓰지 않습니다. (Tools/UI/build_run_ui.py로 다시 "
					 "생성)"),
				Index);
			Rows.Reset();
			return;
		}
		Rows.Add(MoveTemp(Row));
	}
}

void UFRRecordsWidget::SetRecords(const TArray<FFRRunRecord>& Runs)
{
	const bool bAny = Runs.Num() > 0 && Rows.Num() > 0;
	RecordTable->SetVisibility(bAny ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	EmptyText->SetVisibility(bAny ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FFRRecordRowWidgets& Row = Rows[Index];
		if (!Runs.IsValidIndex(Index))
		{
			Row.Row->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const FFRRunRecord& Record = Runs[Index];
		Row.Row->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Row.Score->SetText(FText::FromString(FRUIFormat::Score(Record.TotalScore)));
		Row.Total->SetText(FRUIFormat::RaceTime(Record.TotalTime));
		Row.Parkour->SetText(
			Record.bScored ? FText::FromString(FRUIFormat::Score(Record.ActionScore)) : FText::FromString(TEXT("-")));
		Row.Falls->SetText(FText::AsNumber(Record.FallCount));
		Row.Bonus->SetText(FText::AsNumber(Record.BonusCount));
		Row.Date->SetText(FText::FromString(Record.Date.ToString(TEXT("%Y.%m.%d"))));
	}
}

void UFRRecordsWidget::HandleBack()
{
	BroadcastAction(EFRMenuAction::Back);
}
