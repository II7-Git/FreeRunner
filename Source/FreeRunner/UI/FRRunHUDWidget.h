// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/FRTypes.h"
#include "FRRunHUDWidget.generated.h"

class UTextBlock;
class UWidgetAnimation;
class UFRRunSubsystem;

/**
 * 주행 중 화면 (WBP_RunHUD의 부모).
 * 오른쪽 아래 기록 시간·횟수, 대기 안내, 낙하 배너, 보너스 감탄사 팝업을 보여 준다.
 * UFRRunSubsystem 델리게이트를 스스로 구독하고, 시간 글자만 화면 값이 바뀔 때 Tick에서 갱신한다.
 * 생김새와 애니메이션은 WBP가, 언제 무엇을 띄울지는 이 클래스가 정한다.
 */
UCLASS(Abstract)
class FREERUNNER_API UFRRunHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFRRunHUDWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/**
	 * 기록 시간 (주행 + 패널티 - 보너스) "MM:SS.cc"의 글자 칸. WBP에 TimeChar_0 ~ TimeChar_7 이름으로 둔다.
	 * Bangers는 숫자 폭이 제각각이라 한 줄 글자로 쓰면 1/100초가 바뀔 때마다 시간 전체가 좌우로 흔들렸다.
	 * 칸마다 폭이 고정된 상자(SizeBox) 안에 글자 하나를 가운데 맞춤으로 두어 자리를 고정한다.
	 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> TimeChars;

	/** 시간 아래 작은 줄: 낙하·보너스 횟수. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatsText;

	/** 출발 옥상 대기 안내. Ready에서만 보인다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReadyText;

	/** 낙하 연출 중 가운데 배너 ("FALL +10s"). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FallText;

	/** 보너스 팝업 묶음 (감탄사 + 초). 애니메이션이 이 위젯의 변형·투명도를 움직인다. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> BonusPopup;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BonusWordText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BonusSecondsText;

	/** 타이머 옆에 잠깐 붙는 "-3s". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BonusTagText;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> BonusPopupAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> BonusTagAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> FallAnim;

	/** 보너스를 먹을 때마다 차례로 돌려 쓰는 감탄사. 연달아 같은 말이 나오지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TArray<FText> BonusExclamations;

	/** 대기 중 안내 문구. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	FText ReadyMessage;

private:
	UFUNCTION()
	void HandleRunStateChanged(EFRRunState NewState);

	UFUNCTION()
	void HandleBonusCollected(float Seconds);

	UFUNCTION()
	void HandlePenaltyAdded(float Seconds);

	UFUNCTION()
	void HandleFallPresentationChanged(bool bActive);

	void RefreshStats();
	void RefreshTime(bool bForce);
	void SetTimeChar(int32 Index, TCHAR Char);

	TWeakObjectPtr<UFRRunSubsystem> RunSubsystem;
	FDelegateHandle DebugRunChangedHandle;
	EFRRunState CachedRunState = EFRRunState::Ready;
	/** 마지막으로 표시한 시간 (1/100초). 같으면 글자를 다시 만들지 않는다. */
	int32 ShownCentiseconds = INDEX_NONE;
	/** 칸마다 지금 보이는 글자. 바뀐 칸만 SetText한다. */
	TArray<TCHAR, TInlineAllocator<8>> ShownChars;
	/** '0'~'9', ':', '.' 글자 FText를 미리 만들어 두고 매 프레임 재사용한다. */
	TArray<FText, TInlineAllocator<12>> GlyphTexts;
	int32 NextExclamation = 0;
};
