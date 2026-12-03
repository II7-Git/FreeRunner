// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/FRMenuWidget.h"
#include "FRTitleWidget.generated.h"

class UButton;
class UTextBlock;
struct FFRRunRecord;

/**
 * 타이틀 화면 (WBP_Title의 부모). 코스 맵 위에 겹쳐 띄우고, 캐릭터는 출발 옥상에서 입력만 막힌 채 서 있다.
 * START / RECORDS / QUIT.
 */
UCLASS(Abstract)
class FREERUNNER_API UFRTitleWidget : public UFRMenuWidget
{
	GENERATED_BODY()

public:
	virtual UButton* GetDefaultFocusButton() const override { return StartButton; }

	/** 이 코스 최고 기록 표시. 기록이 없으면 nullptr. */
	void SetBestRecord(const FFRRunRecord* Best);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RecordsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

	/** "BEST 03:58.12" (기록이 없으면 숨김). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BestText;

private:
	UFUNCTION()
	void HandleStart();

	UFUNCTION()
	void HandleRecords();

	UFUNCTION()
	void HandleQuit();
};
