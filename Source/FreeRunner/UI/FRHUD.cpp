// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRHUD.h"
#include "UI/FRFinishWidget.h"
#include "UI/FRRunHUDWidget.h"
#include "Gameplay/FRRecordSubsystem.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Core/FRLogChannels.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AFRHUD::AFRHUD()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AFRHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	if (!IsValid(PC))
	{
		return;
	}

	UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>();
	RunSubsystem = Run;
	if (IsValid(Run))
	{
		Run->OnRunStateChanged.AddDynamic(this, &AFRHUD::HandleRunStateChanged);
		Run->OnRunFinished.AddDynamic(this, &AFRHUD::HandleRunFinished);
	}

	if (RunHUDClass)
	{
		RunHUD = CreateWidget<UFRRunHUDWidget>(PC, RunHUDClass);
		RunHUD->AddToViewport();
	}
	else
	{
		UE_LOG(LogFR, Warning,
			TEXT("AFRHUD: RunHUDClass가 비어 있어 주행 화면을 띄우지 않습니다. (BP_FRHUD 기본값 확인)"));
	}

	if (FinishClass)
	{
		Finish = CreateWidget<UFRFinishWidget>(PC, FinishClass);
		Finish->AddToViewport(FinishZOrder);
		Finish->SetVisibility(ESlateVisibility::Collapsed);
		Finish->OnRestartChosen.AddUObject(this, &AFRHUD::HandleRestartChosen);
		Finish->OnStayChosen.AddUObject(this, &AFRHUD::HandleStayChosen);
	}
	else
	{
		UE_LOG(LogFR, Warning,
			TEXT("AFRHUD: FinishClass가 비어 있어 도착 화면을 띄우지 않습니다. (BP_FRHUD 기본값 확인)"));
	}
}

void AFRHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FinishChoiceTimer);
	if (UFRRunSubsystem* Run = RunSubsystem.Get())
	{
		Run->OnRunStateChanged.RemoveAll(this);
		Run->OnRunFinished.RemoveAll(this);
	}
	if (IsValid(Finish))
	{
		Finish->OnRestartChosen.RemoveAll(this);
		Finish->OnStayChosen.RemoveAll(this);
	}
	SetChoiceInputMode(false);
	Super::EndPlay(EndPlayReason);
}

void AFRHUD::HandleRunStateChanged(EFRRunState NewState)
{
	// 재시작(R 키 포함)이나 다른 상태로 바뀌면 도착 화면을 닫는다.
	if (NewState != EFRRunState::Finished)
	{
		HideFinish();
	}
}

void AFRHUD::HandleRunFinished(const FFRRunResult& Result)
{
	if (!IsValid(Finish))
	{
		return;
	}

	FFRRunRecord Best;
	bool bHasBest = false;
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UFRRecordSubsystem* Records = GameInstance->GetSubsystem<UFRRecordSubsystem>())
		{
			// 기록 저장과 같은 코스 이름 규칙 (UFRRunSubsystem::FinishRun).
			const FName CourseId(*UGameplayStatics::GetCurrentLevelName(this, true));
			bHasBest = Records->GetBestRecord(CourseId, Best);
		}
	}

	Finish->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Finish->ShowIntro(Result, bHasBest ? &Best : nullptr);

	GetWorldTimerManager().SetTimer(FinishChoiceTimer, this, &AFRHUD::ShowFinishChoice, FinishChoiceDelay, false);
}

void AFRHUD::ShowFinishChoice()
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	if (!IsValid(Finish) || !IsValid(Run) || Run->GetRunState() != EFRRunState::Finished)
	{
		return;
	}
	Finish->ShowChoice();
	SetChoiceInputMode(true);
}

void AFRHUD::HideFinish()
{
	GetWorldTimerManager().ClearTimer(FinishChoiceTimer);
	if (IsValid(Finish))
	{
		Finish->SetVisibility(ESlateVisibility::Collapsed);
	}
	SetChoiceInputMode(false);
}

void AFRHUD::HandleRestartChosen()
{
	if (UFRRunSubsystem* Run = RunSubsystem.Get())
	{
		// 상태가 Ready로 바뀌며 HandleRunStateChanged가 창을 닫는다.
		Run->RestartRun();
	}
}

void AFRHUD::HandleStayChosen()
{
	HideFinish();
}

void AFRHUD::SetChoiceInputMode(bool bChoiceOpen)
{
	if (bChoiceInputActive == bChoiceOpen)
	{
		return;
	}
	APlayerController* PC = GetOwningPlayerController();
	if (!IsValid(PC))
	{
		bChoiceInputActive = false;
		return;
	}
	bChoiceInputActive = bChoiceOpen;

	APawn* Pawn = PC->GetPawn();
	if (bChoiceOpen)
	{
		FInputModeGameAndUI Mode;
		if (IsValid(Finish) && IsValid(Finish->GetDefaultFocusButton()))
		{
			Mode.SetWidgetToFocus(Finish->GetDefaultFocusButton()->TakeWidget());
		}
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
		if (IsValid(Pawn))
		{
			Pawn->DisableInput(PC);
		}
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		if (IsValid(Pawn))
		{
			Pawn->EnableInput(PC);
		}
	}
}
