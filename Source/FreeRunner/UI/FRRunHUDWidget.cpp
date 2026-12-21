// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRRunHUDWidget.h"
#include "UI/FRUIFormat.h"
#include "Core/FRLogChannels.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CapsuleComponent.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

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
	/** 효과음 글자를 캐릭터 가슴 높이 (캡슐 가운데에서 이만큼 위, cm) 기준으로 놓는다. */
	constexpr float ActionWordAnchorHeight = 30.f;
	/** 효과음 글자를 화면 가장자리에서 이만큼 안쪽에 둔다 (화면 단위). */
	constexpr float ActionWordScreenMargin = 160.f;
	/** 폭발 말풍선 머티리얼 파라미터 (build_comic.py). Seed가 바뀌면 가시 모양이 바뀐다. */
	const FName BurstColorParam(TEXT("Color"));
	const FName BurstSeedParam(TEXT("Seed"));
	/** 말풍선 가시 모양 난수 범위. */
	constexpr float BurstSeedRange = 100.f;

	FFRActionWordSet MakeWords(std::initializer_list<FText> Words, const FLinearColor& Color)
	{
		FFRActionWordSet Set;
		Set.Words = Words;
		Set.Color = Color;
		return Set;
	}
}

UFRRunHUDWidget::UFRRunHUDWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	BonusExclamations = {
		INVTEXT("FUNKY!"), INVTEXT("SWEET!"), INVTEXT("GROOVY!"), INVTEXT("SMOOTH!"), INVTEXT("NICE!")};
	ReadyMessage = INVTEXT("LEAVE THE ROOF TO START!");

	// 미국 카툰 팔레트 (build_run_ui.py COL과 같은 색).
	const FLinearColor Yellow(1.f, 0.78f, 0.05f);
	const FLinearColor Magenta(1.f, 0.08f, 0.55f);
	const FLinearColor Cyan(0.05f, 0.75f, 1.f);
	const FLinearColor Lime(0.2f, 1.f, 0.25f);
	const FLinearColor Orange(1.f, 0.35f, 0.03f);
	using FRRunHUD::MakeWords;
	WallJumpWords = MakeWords({INVTEXT("BOING!"), INVTEXT("BOUNCE!"), INVTEXT("KAPOW!")}, Yellow);
	WallRunWords = MakeWords({INVTEXT("ZOOM!"), INVTEXT("WHEEE!"), INVTEXT("VROOM!")}, Magenta);
	HeavyLandWords = MakeWords({INVTEXT("WHAM!"), INVTEXT("THUD!"), INVTEXT("BAM!")}, Orange);
	SlideWords = MakeWords({INVTEXT("SKRRT!"), INVTEXT("SWOOSH!")}, Cyan);
	ClimbBoostWords = MakeWords({INVTEXT("HUP!"), INVTEXT("HYAH!")}, Lime);
	ParapetJumpWords = MakeWords({INVTEXT("WHOOSH!"), INVTEXT("YEEHAW!")}, Cyan);
	HurdleWords = MakeWords({INVTEXT("HOP!"), INVTEXT("LEAP!")}, Lime);
	VaultWords = MakeWords({INVTEXT("VAULT!"), INVTEXT("FLIP!")}, Yellow);
	MantleWords = MakeWords({INVTEXT("UP!"), INVTEXT("CLIMB!")}, Orange);
	LedgeGrabWords = MakeWords({INVTEXT("GRAB!"), INVTEXT("GOTCHA!")}, Magenta);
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
		Run->OnScoreAdded.AddDynamic(this, &UFRRunHUDWidget::HandleScoreAdded);
		ComboEndedHandle = Run->OnComboEnded.AddUObject(this, &UFRRunHUDWidget::HandleComboEnded);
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
	if (ActionWordBox)
	{
		ActionWordBox->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ComboText)
	{
		ComboText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ScorePopText)
	{
		ScorePopText->SetVisibility(ESlateVisibility::Collapsed);
	}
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
		Run->OnScoreAdded.RemoveAll(this);
		Run->OnComboEnded.Remove(ComboEndedHandle);
	}
	DebugRunChangedHandle.Reset();
	ComboEndedHandle.Reset();
	RunSubsystem.Reset();
	ClearRunner();
	Super::NativeDestruct();
}

void UFRRunHUDWidget::SetRunner(APawn* Pawn)
{
	if (Pawn == BoundPawn.Get() && BoundFeedback.IsValid())
	{
		return;
	}
	ClearRunner();
	const AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(Pawn);
	UFRMovementFeedbackComponent* Feedback = IsValid(Runner) ? Runner->GetMovementFeedback() : nullptr;
	if (!IsValid(Feedback))
	{
		return;
	}
	BoundPawn = Pawn;
	BoundFeedback = Feedback;
	MovementEventHandle = Feedback->OnMovementEvent.AddUObject(this, &UFRRunHUDWidget::HandleMovementEvent);
}

void UFRRunHUDWidget::ClearRunner()
{
	if (UFRMovementFeedbackComponent* Feedback = BoundFeedback.Get())
	{
		Feedback->OnMovementEvent.Remove(MovementEventHandle);
	}
	MovementEventHandle.Reset();
	BoundFeedback.Reset();
	BoundPawn.Reset();
}

void UFRRunHUDWidget::HandleMovementEvent(EFRMovementEvent Event, const FFRMovementEventContext& Context)
{
	switch (Event)
	{
	case EFRMovementEvent::WallJumped:
		ShowActionWord(WallJumpWords, EFRParkourAction::WallJump);
		break;
	case EFRMovementEvent::WallRunStarted:
		ShowActionWord(WallRunWords, EFRParkourAction::WallRun);
		break;
	case EFRMovementEvent::Landed:
		if (Context.Strength >= HeavyLandWordSpeed)
		{
			ShowActionWord(HeavyLandWords);
		}
		break;
	case EFRMovementEvent::SlideStarted:
		ShowActionWord(SlideWords, EFRParkourAction::Slide);
		break;
	case EFRMovementEvent::ClimbBoosted:
		ShowActionWord(ClimbBoostWords, EFRParkourAction::ClimbBoost);
		break;
	case EFRMovementEvent::ParapetJumped:
		ShowActionWord(ParapetJumpWords, EFRParkourAction::ParapetJump);
		break;
	case EFRMovementEvent::Traversed:
		switch (Context.Action)
		{
		case EFRParkourAction::Hurdle:
			ShowActionWord(HurdleWords, EFRParkourAction::Hurdle);
			break;
		case EFRParkourAction::Vault:
			ShowActionWord(VaultWords, EFRParkourAction::Vault);
			break;
		case EFRParkourAction::Mantle:
			ShowActionWord(MantleWords, EFRParkourAction::Mantle);
			break;
		case EFRParkourAction::LedgeGrab:
			ShowActionWord(LedgeGrabWords, EFRParkourAction::LedgeGrab);
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
}

void UFRRunHUDWidget::ShowActionWord(FFRActionWordSet& Set, EFRParkourAction Action)
{
	const UWorld* World = GetWorld();
	if (!ActionWordBox || !ActionWordText || Set.Words.Num() == 0 || !World || !IsVisible())
	{
		return;
	}
	const double Now = World->GetRealTimeSeconds();
	if (Now - LastActionWordTime < ActionWordCooldown)
	{
		return;
	}
	const AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(BoundPawn.Get());
	APlayerController* PC = GetOwningPlayer();
	if (!IsValid(Runner) || !IsValid(PC))
	{
		return;
	}
	// 캐릭터 가슴의 화면 위치 옆에 둔다. 화면 밖(뒤)이면 띄우지 않는다.
	FVector2D Anchor;
	const FVector Chest = Runner->GetActorLocation() + FVector(0.f, 0.f, FRRunHUD::ActionWordAnchorHeight);
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Chest, Anchor, false))
	{
		return;
	}
	LastActionWordTime = Now;
	ActionWordAction = Action;
	bActionWordRight = !bActionWordRight;
	const float Side = bActionWordRight ? 1.f : -1.f;
	const FVector2D ViewSize =
		UWidgetLayoutLibrary::GetViewportSize(this) / UWidgetLayoutLibrary::GetViewportScale(this);
	const float Margin = FRRunHUD::ActionWordScreenMargin;
	FVector2D Position = Anchor + FVector2D(ActionWordOffset.X * Side, ActionWordOffset.Y);
	Position.X = FMath::Clamp(Position.X, Margin, FMath::Max(Margin, ViewSize.X - Margin));
	Position.Y = FMath::Clamp(Position.Y, Margin, FMath::Max(Margin, ViewSize.Y - Margin));
	if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(ActionWordBox->Slot))
	{
		CanvasSlot->SetPosition(Position);
	}
	ActionWordBox->SetRenderTransformAngle(Side * FMath::FRandRange(ActionWordAngle.Min, ActionWordAngle.Max));

	ActionWordText->SetText(Set.Words[Set.Next % Set.Words.Num()]);
	Set.Next = (Set.Next + 1) % Set.Words.Num();
	if (ActionPointsText)
	{
		// 점수는 이 글자를 띄운 동작이 점수를 받으면 바로 뒤(HandleScoreAdded)에 채운다.
		ActionPointsText->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (ActionWordBurst)
	{
		// 새 글자의 폭을 바로 재서 말풍선을 맞춘다 (이벤트마다 한 번이라 레이아웃 계산 비용은 작다).
		ActionWordText->ForceLayoutPrepass();
		const float TextWidth = static_cast<float>(ActionWordText->GetDesiredSize().X);
		const float Width = FMath::Clamp(TextWidth * ActionBurstWidthScale + ActionBurstPadding,
			ActionBurstWidthRange.Min, ActionBurstWidthRange.Max);
		ActionWordBurst->SetDesiredSizeOverride(FVector2D(Width, ActionBurstHeight));
	}
	if (ActionWordBurst)
	{
		// 팝아트: 말풍선이 동작 색, 글자는 흰색 + 잉크 외곽선 (WBP 기본값). 첫 호출에 만든 MID를 계속 쓴다.
		if (UMaterialInstanceDynamic* Burst = ActionWordBurst->GetDynamicMaterial())
		{
			Burst->SetVectorParameterValue(FRRunHUD::BurstColorParam, Set.Color);
			Burst->SetScalarParameterValue(FRRunHUD::BurstSeedParam, FMath::FRandRange(0.f, FRRunHUD::BurstSeedRange));
		}
	}
	else
	{
		ActionWordText->SetColorAndOpacity(FSlateColor(Set.Color));
	}
	ActionWordBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (ActionWordAnim)
	{
		PlayAnimation(ActionWordAnim);
	}
}

void UFRRunHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 주행 중일 때만 시간이 흐른다 (Ready·Finished·보너스·패널티 전환은 이벤트에서 강제 갱신한다).
	if (CachedRunState == EFRRunState::Running)
	{
		RefreshTime(false);
	}
	// 효과음 글자는 애니메이션 길이가 지나면 숨긴다. 프레임이 크게 튀면 마지막 키(투명도 0)가 적용되지 않고
	// 반투명한 글자가 남는 경우가 있었다 (2026-12-08 PIE).
	if (ActionWordBox && ActionWordBox->GetVisibility() != ESlateVisibility::Collapsed)
	{
		const UWorld* World = GetWorld();
		const float WordLength = ActionWordAnim ? ActionWordAnim->GetEndTime() : 0.f;
		if (World && World->GetRealTimeSeconds() - LastActionWordTime > WordLength)
		{
			ActionWordBox->SetVisibility(ESlateVisibility::Collapsed);
		}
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
		if (ActionWordBox)
		{
			ActionWordBox->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (ComboText)
		{
			ComboText->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (ScorePopText)
		{
			ScorePopText->SetVisibility(ESlateVisibility::Collapsed);
		}
		NextExclamation = 0;
	}
	RefreshStats();
	RefreshTime(true);
	RefreshScore();
}

void UFRRunHUDWidget::RefreshScore()
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	if (ScoreText && IsValid(Run))
	{
		ScoreText->SetText(FText::FromString(TEXT("SCORE ") + FRUIFormat::Score(Run->GetActionScore())));
	}
}

void UFRRunHUDWidget::HandleScoreAdded(const FFRScoreEvent& ScoreEvent)
{
	RefreshScore();
	const bool bCombo = ScoreEvent.Multiplier > 1.f + KINDA_SMALL_NUMBER;
	const FString Points = TEXT("+") + FRUIFormat::Score(ScoreEvent.Points);

	if (ScorePopText)
	{
		ScorePopText->SetText(FText::FromString(Points));
		ScorePopText->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (ScorePopAnim)
		{
			PlayAnimation(ScorePopAnim);
		}
	}
	if (ComboText && bCombo)
	{
		ComboText->SetText(FText::FromString(FRUIFormat::Multiplier(ScoreEvent.Multiplier)));
		ComboText->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (ComboPopAnim)
		{
			PlayAnimation(ComboPopAnim);
		}
	}

	// 떠 있는 효과 글자가 이 동작의 글자면 그 밑에 점수를 붙인다. 시각이 아니라 동작으로 맞춰서,
	// 슬라이딩(글자는 시작할 때, 점수는 덮인 곳에 들어갈 때)처럼 늦게 온 점수도 붙고 다른 동작 글자에는 붙지 않는다.
	if (ActionPointsText && ActionWordBox && ActionWordBox->GetVisibility() != ESlateVisibility::Collapsed &&
		ActionWordAction == ScoreEvent.Action)
	{
		ActionPointsText->SetText(FText::FromString(
			bCombo ? FString::Printf(TEXT("%s %s"), *Points, *FRUIFormat::Multiplier(ScoreEvent.Multiplier)) : Points));
		ActionPointsText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UFRRunHUDWidget::HandleComboEnded()
{
	if (ComboText)
	{
		ComboText->SetVisibility(ESlateVisibility::Collapsed);
	}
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
