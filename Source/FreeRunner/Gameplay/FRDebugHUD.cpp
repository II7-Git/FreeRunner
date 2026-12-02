// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRDebugHUD.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

namespace FRDebugHUD
{
	constexpr float MarginX = 40.f;
	constexpr float MarginY = 40.f;
	constexpr float LineHeight = 34.f;
	constexpr float TextScale = 1.6f;
	constexpr float FallTextScale = 5.f;
	const FLinearColor FallTextColor(0.95f, 0.15f, 0.1f);

	FString FormatTime(float Seconds)
	{
		const int32 Minutes = FMath::FloorToInt(Seconds / 60.f);
		const float Rest = Seconds - Minutes * 60.f;
		return FString::Printf(TEXT("%02d:%05.2f"), Minutes, Rest);
	}
}

void AFRDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	const UFRRunSubsystem* Run = GetWorld() ? GetWorld()->GetSubsystem<UFRRunSubsystem>() : nullptr;
	if (!Run || !Canvas || !GEngine)
	{
		return;
	}

	UFont* Font = GEngine->GetLargeFont();
	float Y = FRDebugHUD::MarginY;
	auto Line = [this, Font, &Y](const FString& Text, const FLinearColor& Color)
	{
		DrawText(Text, Color, FRDebugHUD::MarginX, Y, Font, FRDebugHUD::TextScale);
		Y += FRDebugHUD::LineHeight;
	};

	switch (Run->GetRunState())
	{
	case EFRRunState::Ready:
		Line(TEXT("READY - leave the start roof to begin   [R] restart"), FLinearColor::Yellow);
		break;
	case EFRRunState::Running:
		Line(FString::Printf(TEXT("TIME  %s"), *FRDebugHUD::FormatTime(Run->GetTotalTime())), FLinearColor::White);
		Line(FString::Printf(TEXT("run %s   fall +%.0fs (x%d)   bonus -%.0fs (x%d)"),
				 *FRDebugHUD::FormatTime(Run->GetElapsedRunTime()), Run->GetPenaltyTime(), Run->GetFallCount(),
				 Run->GetBonusTime(), Run->GetBonusCount()),
			FLinearColor(0.8f, 0.8f, 0.8f));
		break;
	case EFRRunState::Finished:
	{
		const FFRRunResult Result = Run->GetLastResult();
		Line(
			FString::Printf(TEXT("FINISH  %s"), *FRDebugHUD::FormatTime(Result.Record.TotalTime)), FLinearColor::Green);
		Line(FString::Printf(TEXT("run %s   fall +%.0fs (x%d)   bonus -%.0fs (x%d)"),
				 *FRDebugHUD::FormatTime(Result.Record.RunTime), Result.Record.PenaltyTime, Result.Record.FallCount,
				 Result.Record.BonusTime, Result.Record.BonusCount),
			FLinearColor(0.8f, 0.8f, 0.8f));
		Line(Result.bDebugRun
				? FString(TEXT("DEBUG RUN - not saved"))
				: (Result.Rank > 0 ? FString::Printf(TEXT("RANK #%d"), Result.Rank) : FString(TEXT("not in top 10"))),
			FLinearColor::Yellow);
		Line(TEXT("[R] restart"), FLinearColor::White);
		break;
	}
	}

	if (Run->IsDebugRun() && Run->GetRunState() == EFRRunState::Running)
	{
		Line(TEXT("DEBUG"), FLinearColor::Red);
	}

	// 낙하 탈락 연출: 화면 가운데에 크게 표시한다.
	if (Run->IsFallPresentationActive())
	{
		const FString Text = Run->GetLastFallPenalty() > 0.f
			? FString::Printf(TEXT("FALL  +%.0fs"), Run->GetLastFallPenalty())
			: FString(TEXT("FALL"));
		float Width = 0.f, Height = 0.f;
		GetTextSize(Text, Width, Height, Font, FRDebugHUD::FallTextScale);
		DrawText(Text, FRDebugHUD::FallTextColor, (Canvas->SizeX - Width) * 0.5f, (Canvas->SizeY - Height) * 0.4f, Font,
			FRDebugHUD::FallTextScale);
	}
}
