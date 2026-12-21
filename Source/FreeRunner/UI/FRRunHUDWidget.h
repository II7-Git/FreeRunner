// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/FRTypes.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "FRRunHUDWidget.generated.h"

class APawn;
class UImage;
class UTextBlock;
class UWidgetAnimation;
class UFRRunSubsystem;

/** 만화 효과음 글자 한 종류: 차례로 돌려 쓰는 말과 색. */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRActionWordSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|UI")
	TArray<FText> Words;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|UI")
	FLinearColor Color = FLinearColor::White;

	/** 다음에 쓸 말 (Words 안에서 돈다). */
	int32 Next = 0;
};

/**
 * 주행 중 화면 (WBP_RunHUD의 부모).
 * 오른쪽 아래 기록 시간·횟수, 대기 안내, 낙하 배너, 보너스 감탄사 팝업을 보여 준다.
 * UFRRunSubsystem 델리게이트를 스스로 구독하고, 시간 글자만 화면 값이 바뀔 때 Tick에서 갱신한다.
 * 생김새와 애니메이션은 WBP가, 언제 무엇을 띄울지는 이 클래스가 정한다.
 * 파쿠르 동작마다 캐릭터 옆에 만화 효과음 글자("BOING!")를 띄운다 (2026-12-08). AFRHUD가 SetRunner로 캐릭터를 넘긴다.
 */
UCLASS(Abstract)
class FREERUNNER_API UFRRunHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFRRunHUDWidget(const FObjectInitializer& ObjectInitializer);

	/** 효과음 글자를 띄울 캐릭터 (빙의한 폰이 바뀔 때마다 AFRHUD가 부른다). 러너가 아니면 구독만 푼다. */
	void SetRunner(APawn* Pawn);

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

	/** 만화 효과음 글자 묶음 (캔버스 왼쪽 위 기준, 가운데 정렬). 위치·기울기는 띄울 때 정하고 애니메이션은 안쪽 글자를 움직인다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ActionWordBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ActionWordText;

	/** 글자 뒤 팝아트 폭발 말풍선 (2026-12-13, M_FR_UI_ComicBurst: Color 벡터·Seed 스칼라). 색은 글자 묶음 색. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ActionWordBurst;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ActionWordAnim;

	/** 효과 글자 밑 얻은 점수 "+150 x1.5" (2026-12-21). 글자가 막 뜬 동작의 점수일 때만 보인다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ActionPointsText;

	// ---- 점수 (2026-12-21) ----

	/** 시간 위 "SCORE 12,340" — 주행 중 파쿠르 점수 합계 (시간 점수는 도착할 때 더한다). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ScoreText;

	/** 점수 옆 콤보 배율 "x1.5". 콤보가 이어질 때만 보인다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ComboText;

	/** 점수 옆에 잠깐 붙는 "+150". 효과 글자가 못 뜬 동작도 여기서 보인다. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ScorePopText;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ScorePopAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ComboPopAnim;

	// ---- 만화 효과음 글자 (동작별) ----

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet WallJumpWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet WallRunWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet HeavyLandWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet SlideWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet ClimbBoostWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet ParapetJumpWords;

	/** 샘플 Traversal (2026-12-21). 질주 돌입 글자(TURBO!/ZIP!)는 너무 자주 떠서 뺐다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet HurdleWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet VaultWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet MantleWords;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFRActionWordSet LedgeGrabWords;

	/** 이 낙하 속도(cm/s) 이상으로 착지해야 착지 글자를 띄운다 (자잘한 착지마다 뜨면 시끄럽다). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords", meta = (ClampMin = "0"))
	float HeavyLandWordSpeed = 1100.f;

	/** 글자 사이 최소 간격 (초, 실제 시간). 연속 동작에서 글자가 겹쳐 읽히지 않게. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords", meta = (ClampMin = "0"))
	float ActionWordCooldown = 0.35f;

	/** 캐릭터 가슴 화면 위치에서 글자를 놓는 거리 (화면 단위, 좌우는 번갈아). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FVector2D ActionWordOffset = FVector2D(230.f, -150.f);

	/** 글자 기울기 범위 (도, 좌우에 따라 부호가 바뀐다). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFloatInterval ActionWordAngle = FFloatInterval(6.f, 14.f);

	/** 말풍선 폭 = 글자 폭 × 이 배수 + ActionBurstPadding (2026-12-13: 짧은 말·긴 말이 같은 크기라 어색했다). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords", meta = (ClampMin = "1"))
	float ActionBurstWidthScale = 1.3f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords", meta = (ClampMin = "0"))
	float ActionBurstPadding = 110.f;

	/** 말풍선 폭 범위와 높이 (화면 단위). 높이는 글자 크기가 같아 고정. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords")
	FFloatInterval ActionBurstWidthRange = FFloatInterval(300.f, 640.f);

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|ActionWords", meta = (ClampMin = "0"))
	float ActionBurstHeight = 270.f;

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

	UFUNCTION()
	void HandleScoreAdded(const FFRScoreEvent& ScoreEvent);

	void HandleComboEnded();
	void RefreshScore();

	void HandleMovementEvent(EFRMovementEvent Event, const FFRMovementEventContext& Context);
	/** Action = 이 글자를 띄운 점수 동작 (점수가 없는 글자는 Count). 그 동작의 점수가 오면 글자 밑에 붙인다. */
	void ShowActionWord(FFRActionWordSet& Set, EFRParkourAction Action = EFRParkourAction::Count);
	void ClearRunner();

	void RefreshStats();
	void RefreshTime(bool bForce);
	void SetTimeChar(int32 Index, TCHAR Char);

	TWeakObjectPtr<UFRRunSubsystem> RunSubsystem;
	FDelegateHandle DebugRunChangedHandle;
	FDelegateHandle ComboEndedHandle;
	EFRRunState CachedRunState = EFRRunState::Ready;
	/** 마지막으로 표시한 시간 (1/100초). 같으면 글자를 다시 만들지 않는다. */
	int32 ShownCentiseconds = INDEX_NONE;
	/** 칸마다 지금 보이는 글자. 바뀐 칸만 SetText한다. */
	TArray<TCHAR, TInlineAllocator<8>> ShownChars;
	/** '0'~'9', ':', '.' 글자 FText를 미리 만들어 두고 매 프레임 재사용한다. */
	TArray<FText, TInlineAllocator<12>> GlyphTexts;
	int32 NextExclamation = 0;

	TWeakObjectPtr<UFRMovementFeedbackComponent> BoundFeedback;
	TWeakObjectPtr<APawn> BoundPawn;
	FDelegateHandle MovementEventHandle;
	/** 마지막 글자를 띄운 실제 시각과 좌우 (번갈아 놓는다). */
	double LastActionWordTime = -1000.0;
	/** 지금 떠 있는 효과 글자의 점수 동작. 슬라이딩처럼 점수가 글자보다 늦게 와도 같은 동작이면 그 글자 밑에 붙인다. */
	EFRParkourAction ActionWordAction = EFRParkourAction::Count;
	bool bActionWordRight = true;
};
