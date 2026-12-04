// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRRunHUDWidget.h"
#include "UI/FRUIFormat.h"
#include "Core/FRLogChannels.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Animation/WidgetAnimation.h"
#include "Components/TextBlock.h"

namespace FRRunHUD
{
	constexpr int32 CentisecondsPerSecond = 100;
	constexpr int32 CentisecondsPerMinute = 6000;
	/** "MM:SS.cc" 글자 수. */
	constexpr int32 TimeCharCount = 8;
	/** 두 자리 분으로 보일 수 있는 최대 시간 (99:59.99). */
	constexpr int32 MaxShownCentiseconds = 99 * CentisecondsPerMinute + 59 * CentisecondsPerSecond + 99;
	const TCHAR Glyphs[] = TEXT("0123456789:.");
	constexpr int32 GlyphCount = UE_ARRAY_COUNT(Glyphs) - 1;
}

UFRRunHUDWidget::UFRRunHUDWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	BonusExclamations = {
		INVTEXT("FUNKY!"), INVTEXT("SWEET!"), INVTEXT("GROOVY!"), INVTEXT("SMOOTH!"), INVTEXT("NICE!")};
	ReadyMessage = INVTEXT("LEAVE THE ROOF TO START!");
}

void UFRRunHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UFRRunSubsystem* Run = GetWorld() ? GetWorld()->GetSubsystem<UFRRunSubsystem>() : nullptr;
	RunSubsystem = Run;
	if (IsValid(Run))
	{
		Run->OnRunStateChanged.AddDynamic(this, &UFRRunHUDWidget::HandleRunStateChanged);
		Run->OnBonusCollected.AddDynamic(this, &UFRRunHUDWidget::HandleBonusCollected);
		Run->OnPenaltyAdded.AddDynamic(this, &UFRRunHUDWidget::HandlePenaltyAdded);
		Run->OnFallPresentationChanged.AddDynamic(this, &UFRRunHUDWidget::HandleFallPresentationChanged);
		DebugRunChangedHandle = Run->OnDebugRunChanged.AddUObject(this, &UFRRunHUDWidget::RefreshStats);
	}

	GlyphTexts.Reset();
	for (int32 i = 0; i < FRRunHUD::GlyphCount; ++i)
	{
		GlyphTexts.Add(FText::FromString(FString::Chr(FRRunHUD::Glyphs[i])));
	}
	TimeChars.Reset();
	for (int32 i = 0; i < FRRunHUD::TimeCharCount; ++i)
	{
		UTextBlock* Cell = Cast<UTextBlock>(GetWidgetFromName(FName(*FString::Printf(TEXT("TimeChar_%d"), i))));
		if (!IsValid(Cell))
		{
			UE_LOG(LogFR, Warning, TEXT("%s: 시간 글자 칸 TimeChar_%d가 없습니다."), *GetName(), i);
			TimeChars.Reset();
			break;
		}
		TimeChars.Add(Cell);
	}
	ShownChars.Init(TEXT('\0'), TimeChars.Num());

	ReadyText->SetText(ReadyMessage);
	BonusPopup->SetVisibility(ESlateVisibility::Collapsed);
	BonusTagText->SetVisibility(ESlateVisibility::Collapsed);
	FallText->SetVisibility(ESlateVisibility::Collapsed);
	HandleRunStateChanged(IsValid(Run) ? Run->GetRunState() : EFRRunState::Ready);
}

void UFRRunHUDWidget::NativeDestruct()
{
	if (UFRRunSubsystem* Run = RunSubsystem.Get())
	{
		Run->OnRunStateChanged.RemoveAll(this);
		Run->OnBonusCollected.RemoveAll(this);
		Run->OnPenaltyAdded.RemoveAll(this);
		Run->OnFallPresentationChanged.RemoveAll(this);
		Run->OnDebugRunChanged.Remove(DebugRunChangedHandle);
	}
	DebugRunChangedHandle.Reset();
	RunSubsystem.Reset();
	Super::NativeDestruct();
}

void UFRRunHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 주행 중일 때만 시간이 흐른다 (Ready·Finished·보너스·패널티 전환은 이벤트에서 강제 갱신한다).
	if (CachedRunState == EFRRunState::Running)
	{
		RefreshTime(false);
	}
}

void UFRRunHUDWidget::RefreshTime(bool bForce)
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	const float Seconds = IsValid(Run) ? Run->GetTotalTime() : 0.f;
	const int32 Centiseconds =
		FMath::Clamp(FMath::FloorToInt(Seconds * FRRunHUD::CentisecondsPerSecond), 0, FRRunHUD::MaxShownCentiseconds);
	if (!bForce && Centiseconds == ShownCentiseconds)
	{
		return;
	}
	ShownCentiseconds = Centiseconds;
	if (TimeChars.Num() != FRRunHUD::TimeCharCount)
	{
		return;
	}

	// 문자열을 만들지 않고 자리마다 숫자를 뽑아 바뀐 칸만 갱신한다 (매 프레임 호출).
	const int32 Minutes = Centiseconds / FRRunHUD::CentisecondsPerMinute;
	const int32 Secs = (Centiseconds / FRRunHUD::CentisecondsPerSecond) % 60;
	const int32 Cents = Centiseconds % FRRunHUD::CentisecondsPerSecond;
	const TCHAR Chars[FRRunHUD::TimeCharCount] = {TCHAR('0' + Minutes / 10), TCHAR('0' + Minutes % 10), TEXT(':'),
		TCHAR('0' + Secs / 10), TCHAR('0' + Secs % 10), TEXT('.'), TCHAR('0' + Cents / 10), TCHAR('0' + Cents % 10)};
	for (int32 i = 0; i < FRRunHUD::TimeCharCount; ++i)
	{
		if (bForce || ShownChars[i] != Chars[i])
		{
			SetTimeChar(i, Chars[i]);
		}
	}
}

void UFRRunHUDWidget::SetTimeChar(int32 Index, TCHAR Char)
{
	ShownChars[Index] = Char;
	int32 GlyphIndex = INDEX_NONE;
	if (Char >= TEXT('0') && Char <= TEXT('9'))
	{
		GlyphIndex = Char - TEXT('0');
	}
	else if (Char == TEXT(':'))
	{
		GlyphIndex = 10;
	}
	else if (Char == TEXT('.'))
	{
		GlyphIndex = 11;
	}
	if (GlyphTexts.IsValidIndex(GlyphIndex))
	{
		TimeChars[Index]->SetText(GlyphTexts[GlyphIndex]);
	}
}

void UFRRunHUDWidget::RefreshStats()
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	if (!IsValid(Run))
	{
		return;
	}
	FString Stats = FString::Printf(TEXT("FALLS %d    BONUS %d"), Run->GetFallCount(), Run->GetBonusCount());
	if (Run->IsDebugRun())
	{
		Stats += TEXT("    DEBUG");
	}
	StatsText->SetText(FText::FromString(Stats));
}

void UFRRunHUDWidget::HandleRunStateChanged(EFRRunState NewState)
{
	CachedRunState = NewState;
	ReadyText->SetVisibility(
		NewState == EFRRunState::Ready ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (NewState == EFRRunState::Ready)
	{
		// 재시작: 진행 중인 팝업을 지운다.
		StopAllAnimations();
		BonusPopup->SetVisibility(ESlateVisibility::Collapsed);
		BonusTagText->SetVisibility(ESlateVisibility::Collapsed);
		FallText->SetVisibility(ESlateVisibility::Collapsed);
		NextExclamation = 0;
	}
	RefreshStats();
	RefreshTime(true);
}

void UFRRunHUDWidget::HandleBonusCollected(float Seconds)
{
	if (BonusExclamations.Num() > 0)
	{
		BonusWordText->SetText(BonusExclamations[NextExclamation % BonusExclamations.Num()]);
		NextExclamation = (NextExclamation + 1) % BonusExclamations.Num();
	}
	const FText SecondsText = FRUIFormat::SignedSeconds(Seconds);
	BonusSecondsText->SetText(SecondsText);
	BonusTagText->SetText(SecondsText);

	// 연달아 먹으면 처음부터 다시 튀어 오른다.
	BonusPopup->SetVisibility(ESlateVisibility::HitTestInvisible);
	BonusTagText->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (BonusPopupAnim)
	{
		PlayAnimation(BonusPopupAnim);
	}
	if (BonusTagAnim)
	{
		PlayAnimation(BonusTagAnim);
	}
	RefreshStats();
	RefreshTime(true);
}

void UFRRunHUDWidget::HandlePenaltyAdded(float Seconds)
{
	RefreshStats();
	RefreshTime(true);
}

void UFRRunHUDWidget::HandleFallPresentationChanged(bool bActive)
{
	if (!bActive)
	{
		FallText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	const float Penalty = IsValid(Run) ? Run->GetLastFallPenalty() : 0.f;
	FallText->SetText(Penalty > 0.f
			? FText::FromString(FString::Printf(TEXT("FALL  %s"), *FRUIFormat::SignedSeconds(Penalty).ToString()))
			: INVTEXT("FALL"));
	FallText->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (FallAnim)
	{
		PlayAnimation(FallAnim);
	}
}
