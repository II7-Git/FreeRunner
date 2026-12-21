// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/FRTypes.h"
#include "FRFinishWidget.generated.h"

class UButton;
class UTextBlock;
class UWidgetAnimation;

/**
 * 도착 화면 (WBP_Finish의 부모).
 * ShowIntro로 "FINISH!"와 기록을 먼저 띄우고, ShowChoice로 결과 창과 "BACK TO START?" 선택을 띄운다.
 * 선택 결과는 OnRestartChosen / OnStayChosen으로 AFRHUD에 알린다 (입력 모드는 HUD가 맡는다).
 */
UCLASS(Abstract)
class FREERUNNER_API UFRFinishWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 결과를 채우고 "FINISH!" 연출을 시작한다. 선택 창은 아직 숨긴다. */
	void ShowIntro(const FFRRunResult& Result, const FFRRunRecord* BestRecord);

	/** 결과 창과 선택 버튼을 보이고 YES에 포커스를 준다. */
	void ShowChoice();

	/** 선택 버튼 위젯 (입력 모드의 포커스 대상). */
	UButton* GetDefaultFocusButton() const { return YesButton; }

	FSimpleMulticastDelegate OnRestartChosen;
	FSimpleMulticastDelegate OnStayChosen;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	/** 최종 기록 시간. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TotalTimeText;

	/** 최종 점수 (크게, 2026-12-21). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TotalScoreText;

	/** 점수 내역 "TIME 7,200 + PARKOUR 5,140 (32 MOVES)". */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ScoreBreakdownText;

	/** 주행 시간·낙하 패널티·보너스 내역. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BreakdownText;

	/** 순위·최고 기록·디버그 판 안내. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RankText;

	/** 결과 창 + "BACK TO START?" + 버튼 묶음. ShowChoice 전에는 숨긴다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ChoicePanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> YesButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NoButton;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> IntroAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ChoiceAnim;

private:
	UFUNCTION()
	void HandleYesClicked();

	UFUNCTION()
	void HandleNoClicked();
};
