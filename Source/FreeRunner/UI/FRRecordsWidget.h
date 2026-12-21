// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/FRMenuWidget.h"
#include "FRRecordsWidget.generated.h"

class UButton;
class UTextBlock;
class UWidget;
struct FFRRunRecord;

/** 기록 표 한 줄의 위젯들 (WBP_Records의 RecRow_i / Rec{i}_*). */
USTRUCT()
struct FFRRecordRowWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Row;

	/** 최종 점수 (순위 기준, 2026-12-21). */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Score;

	/** 최종 기록 시간. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Total;

	/** 파쿠르 점수 (예전 기록은 "-"). 주행 시간 칸을 대신한다. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Parkour;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Falls;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Bonus;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Date;
};

/**
 * 코스 기록 화면 (WBP_Records의 부모). 상위 기록(최대 10개)을 빠른 순으로 보여 준다.
 * 줄 위젯은 스크립트가 만든 이름으로 찾는다. 순위 칸은 고정 글자라 채우지 않는다.
 */
UCLASS(Abstract)
class FREERUNNER_API UFRRecordsWidget : public UFRMenuWidget
{
	GENERATED_BODY()

public:
	virtual UButton* GetDefaultFocusButton() const override { return BackButton; }

	/** 기록 목록(빠른 순)으로 표를 채운다. 줄 수를 넘는 기록은 버린다. */
	void SetRecords(const TArray<FFRRunRecord>& Runs);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BackButton;

	/** 기록이 없을 때 표 대신 보이는 안내. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> EmptyText;

	/** 표 전체 (머리글 + 줄). 기록이 없으면 숨긴다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RecordTable;

private:
	UFUNCTION()
	void HandleBack();

	UPROPERTY(Transient)
	TArray<FFRRecordRowWidgets> Rows;
};
