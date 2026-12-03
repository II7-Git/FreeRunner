// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRRunHUDWidget.h"
#include "UI/FRUIFormat.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Animation/WidgetAnimation.h"
#include "Components/TextBlock.h"

namespace FRRunHUD
{
	constexpr float CentisecondsPerSecond = 100.f;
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
	}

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
	}
	RunSubsystem.Reset();
	Super::NativeDestruct();
}

void UFRRunHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshTime(false);
}

void UFRRunHUDWidget::RefreshTime(bool bForce)
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	const float Seconds = IsValid(Run) ? Run->GetTotalTime() : 0.f;
	const int32 Centiseconds = FMath::FloorToInt(Seconds * FRRunHUD::CentisecondsPerSecond);
	if (!bForce && Centiseconds == ShownCentiseconds)
	{
		return;
	}
	ShownCentiseconds = Centiseconds;
	TimeText->SetText(FRUIFormat::RaceTime(Seconds));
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
