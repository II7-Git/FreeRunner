// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FRHUD.h"
#include "UI/FRFinishWidget.h"
#include "UI/FRPauseWidget.h"
#include "UI/FRRecordsWidget.h"
#include "UI/FRRunHUDWidget.h"
#include "UI/FRTitleWidget.h"
#include "Gameplay/FRPlayerController.h"
#include "Gameplay/FRRecordSubsystem.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Gameplay/FRPresentationSubsystem.h"
#include "Core/FRLogChannels.h"
#include "Core/FRMusicSubsystem.h"
#include "Core/FRSoundSet.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"

AFRHUD::AFRHUD()
{
	PrimaryActorTick.bCanEverTick = false;
	SoundSet = TSoftObjectPtr<UFRSoundSet>(FSoftObjectPath(FRSound::DefaultSoundSetPath));
}

template <typename TWidget> TWidget* AFRHUD::CreateMenu(TSubclassOf<TWidget> Class, const TCHAR* ClassPropertyName)
{
	if (!Class)
	{
		UE_LOG(LogFR, Warning, TEXT("AFRHUD: %s가 비어 있어 이 메뉴를 띄우지 않습니다. (BP_FRHUD 기본값 확인)"),
			ClassPropertyName);
		return nullptr;
	}
	TWidget* Widget = CreateWidget<TWidget>(GetOwningPlayerController(), Class);
	if (!IsValid(Widget))
	{
		return nullptr;
	}
	Widget->AddToViewport(MenuZOrder);
	Widget->SetVisibility(ESlateVisibility::Collapsed);
	Widget->OnMenuAction.AddUObject(this, &AFRHUD::HandleMenuAction);
	return Widget;
}

void AFRHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	if (!IsValid(PC))
	{
		return;
	}
	PC->OnPossessedPawnChanged.AddDynamic(this, &AFRHUD::HandlePossessedPawnChanged);

	if (AFRPlayerController* FRPC = Cast<AFRPlayerController>(PC))
	{
		FRController = FRPC;
		FRPC->OnPauseRequested.AddUObject(this, &AFRHUD::HandlePauseRequested);
	}

	UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>();
	RunSubsystem = Run;
	if (IsValid(Run))
	{
		Run->OnRunStateChanged.AddDynamic(this, &AFRHUD::HandleRunStateChanged);
		Run->OnRunFinished.AddDynamic(this, &AFRHUD::HandleRunFinished);
		Run->OnBonusCollected.AddDynamic(this, &AFRHUD::HandleBonusCollected);
		Run->OnFallPresentationChanged.AddDynamic(this, &AFRHUD::HandleFallPresentationChanged);
		LastRunState = Run->GetRunState();
	}
	if (UFRPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UFRPresentationSubsystem>())
	{
		PresentationSubsystem = Presentation;
		Presentation->OnPhaseChanged.AddUObject(this, &AFRHUD::HandlePresentationPhaseChanged);
	}
	// 효과음 목록은 작은 데이터 에셋이라 시작할 때 한 번 동기 로드한다.
	Sounds = SoundSet.IsNull() ? nullptr : SoundSet.LoadSynchronous();
	if (UFRMusicSubsystem* Music = GetWorld()->GetSubsystem<UFRMusicSubsystem>())
	{
		MusicSubsystem = Music;
		Music->SetSoundSet(Sounds);
	}

	if (RunHUDClass)
	{
		RunHUD = CreateWidget<UFRRunHUDWidget>(PC, RunHUDClass);
		if (IsValid(RunHUD))
		{
			RunHUD->AddToViewport();
			RunHUD->SetRunner(PC->GetPawn());
		}
	}
	else
	{
		UE_LOG(LogFR, Warning,
			TEXT("AFRHUD: RunHUDClass가 비어 있어 주행 화면을 띄우지 않습니다. (BP_FRHUD 기본값 확인)"));
	}

	if (FinishClass)
	{
		Finish = CreateWidget<UFRFinishWidget>(PC, FinishClass);
		if (IsValid(Finish))
		{
			Finish->AddToViewport(FinishZOrder);
			Finish->SetVisibility(ESlateVisibility::Collapsed);
			Finish->OnRestartChosen.AddUObject(this, &AFRHUD::HandleRestartChosen);
			Finish->OnStayChosen.AddUObject(this, &AFRHUD::HandleStayChosen);
		}
	}
	else
	{
		UE_LOG(LogFR, Warning,
			TEXT("AFRHUD: FinishClass가 비어 있어 도착 화면을 띄우지 않습니다. (BP_FRHUD 기본값 확인)"));
	}

	Title = CreateMenu<UFRTitleWidget>(TitleClass, TEXT("TitleClass"));
	Pause = CreateMenu<UFRPauseWidget>(PauseClass, TEXT("PauseClass"));
	Records = CreateMenu<UFRRecordsWidget>(RecordsClass, TEXT("RecordsClass"));

	if (bShowTitleOnStart && IsValid(Title))
	{
		SetScreen(EFRMenuScreen::Title);
	}
	else if (IsValid(Run))
	{
		// 타이틀 없이 시작: GameMode가 캐릭터 스폰을 미뤄 두었으면 여기서 스폰한다.
		Run->StartRunFromTitle();
	}
	RefreshMusic();
}

void AFRHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FinishChoiceTimer);
	if (UFRRunSubsystem* Run = RunSubsystem.Get())
	{
		Run->OnRunStateChanged.RemoveAll(this);
		Run->OnRunFinished.RemoveAll(this);
		Run->OnBonusCollected.RemoveAll(this);
		Run->OnFallPresentationChanged.RemoveAll(this);
	}
	if (UFRPresentationSubsystem* Presentation = PresentationSubsystem.Get())
	{
		Presentation->OnPhaseChanged.RemoveAll(this);
	}
	if (AFRPlayerController* FRPC = FRController.Get())
	{
		FRPC->OnPauseRequested.RemoveAll(this);
	}
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->OnPossessedPawnChanged.RemoveAll(this);
	}
	if (IsValid(Finish))
	{
		Finish->OnRestartChosen.RemoveAll(this);
		Finish->OnStayChosen.RemoveAll(this);
	}
	UFRMenuWidget* const Menus[] = {Title.Get(), Pause.Get(), Records.Get()};
	for (UFRMenuWidget* Menu : Menus)
	{
		if (IsValid(Menu))
		{
			Menu->OnMenuAction.RemoveAll(this);
		}
	}
	// 일시정지·입력 막힘을 남기지 않는다 (레벨 이동·PIE 종료).
	Screen = EFRMenuScreen::None;
	bFinishChoiceOpen = false;
	if (UGameplayStatics::IsGamePaused(this))
	{
		UGameplayStatics::SetGamePaused(this, false);
	}
	RefreshInputMode();
	Super::EndPlay(EndPlayReason);
}

void AFRHUD::HandleRunStateChanged(EFRRunState NewState)
{
	// 출발 옥상을 벗어난 순간만 (재시작으로 Ready가 되는 것은 소리 없음).
	if (LastRunState == EFRRunState::Ready && NewState == EFRRunState::Running && IsValid(Sounds))
	{
		FRSound::Play2D(this, Sounds->RunStart, true);
	}
	LastRunState = NewState;
	RefreshMusic();
	// 재시작(R 키 포함)이나 다른 상태로 바뀌면 도착 화면을 닫는다.
	if (NewState != EFRRunState::Finished)
	{
		HideFinish();
	}
}

void AFRHUD::HandleRunFinished(const FFRRunResult& Result)
{
	if (IsValid(Sounds))
	{
		const bool bNewBest = !Result.bDebugRun && Result.Rank == 1 && Sounds->NewBest.IsSet();
		FRSound::Play2D(this, bNewBest ? Sounds->NewBest : Sounds->Finish, true);
	}
	RefreshMusic();
	// 엔딩 연출 중이면 원경에 닿을 때까지 기록 창을 미룬다 (소리는 기둥에 닿은 순간 낸다).
	const UFRPresentationSubsystem* Presentation = PresentationSubsystem.Get();
	if (IsValid(Presentation) && Presentation->IsPlaying())
	{
		PendingFinishResult = Result;
		bFinishPending = true;
		return;
	}
	ShowFinishResult(Result);
}

void AFRHUD::ShowFinishResult(const FFRRunResult& Result)
{
	bFinishPending = false;
	if (!IsValid(Finish))
	{
		return;
	}

	FFRRunRecord BestRecord;
	const bool bHasBest = GetBestCourseRecord(BestRecord);
	Finish->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Finish->ShowIntro(Result, bHasBest ? &BestRecord : nullptr);

	GetWorldTimerManager().SetTimer(FinishChoiceTimer, this, &AFRHUD::ShowFinishChoice, FinishChoiceDelay, false);
}

void AFRHUD::HandleBonusCollected(float Seconds)
{
	const UWorld* World = GetWorld();
	if (!IsValid(Sounds) || !World)
	{
		return;
	}
	const double Now = World->GetRealTimeSeconds();
	if (LastBonusSoundTime >= 0.0 && Now - LastBonusSoundTime < BonusSoundCooldown)
	{
		return;
	}
	LastBonusSoundTime = Now;
	FRSound::Play2D(this, Sounds->Bonus, true);
}

void AFRHUD::HandleFallPresentationChanged(bool bActive)
{
	if (bActive && IsValid(Sounds))
	{
		FRSound::Play2D(this, Sounds->Fall, true);
	}
	RefreshMusic();
}

void AFRHUD::HandlePresentationPhaseChanged(EFRPresentationPhase Phase)
{
	RefreshRunHUDVisibility();
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	const bool bFinished = IsValid(Run) && Run->GetRunState() == EFRRunState::Finished;
	// 원경에 닿았거나, 엔딩이 중간에 끊겼는데 판은 끝난 상태면 미뤄 둔 기록 창을 띄운다.
	if (bFinishPending && bFinished &&
		(Phase == EFRPresentationPhase::OutroHold || Phase == EFRPresentationPhase::None))
	{
		ShowFinishResult(PendingFinishResult);
	}
}

void AFRHUD::RefreshRunHUDVisibility()
{
	if (!IsValid(RunHUD))
	{
		return;
	}
	const bool bFromTitle = Screen == EFRMenuScreen::Title ||
		(Screen == EFRMenuScreen::Records && RecordsReturnScreen == EFRMenuScreen::Title);
	const UFRPresentationSubsystem* Presentation = PresentationSubsystem.Get();
	const bool bPresenting = IsValid(Presentation) && Presentation->IsPlaying();
	RunHUD->SetVisibility(
		(bFromTitle || bPresenting) ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void AFRHUD::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (IsValid(RunHUD))
	{
		RunHUD->SetRunner(NewPawn);
	}
	APlayerController* PC = GetOwningPlayerController();
	if (bUIInputActive && IsValid(NewPawn) && IsValid(PC))
	{
		NewPawn->DisableInput(PC);
	}
}

void AFRHUD::ShowFinishChoice()
{
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	if (!IsValid(Finish) || !IsValid(Run) || Run->GetRunState() != EFRRunState::Finished)
	{
		return;
	}
	Finish->ShowChoice();
	bFinishChoiceOpen = true;
	RefreshInputMode();
}

void AFRHUD::HideFinish()
{
	bFinishPending = false;
	GetWorldTimerManager().ClearTimer(FinishChoiceTimer);
	if (IsValid(Finish))
	{
		Finish->SetVisibility(ESlateVisibility::Collapsed);
	}
	bFinishChoiceOpen = false;
	RefreshInputMode();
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
	// 원경 연출을 끝내고 도착 옥상의 캐릭터 시점으로 돌아온다.
	if (UFRPresentationSubsystem* Presentation = PresentationSubsystem.Get())
	{
		Presentation->Cancel();
	}
}

void AFRHUD::HandlePauseRequested()
{
	// 시작·엔딩 연출 중에는 일시정지 키가 건너뛰기다 (원경 유지 중에는 기록 창이 떠 있어 무시된다).
	if (Screen == EFRMenuScreen::None)
	{
		UFRPresentationSubsystem* Presentation = PresentationSubsystem.Get();
		if (IsValid(Presentation) && Presentation->IsPlaying() &&
			Presentation->GetPhase() != EFRPresentationPhase::OutroHold)
		{
			Presentation->Skip();
			return;
		}
	}
	switch (Screen)
	{
	case EFRMenuScreen::None:
		// 도착 화면(연출·선택 창)이 떠 있으면 겹치지 않게 무시한다.
		if (IsValid(Pause) && !(IsValid(Finish) && Finish->IsVisible()))
		{
			SetScreen(EFRMenuScreen::Pause);
		}
		break;
	case EFRMenuScreen::Pause:
		SetScreen(EFRMenuScreen::None);
		break;
	case EFRMenuScreen::Records:
		SetScreen(RecordsReturnScreen);
		break;
	case EFRMenuScreen::Title:
		break;
	}
}

void AFRHUD::HandleMenuAction(EFRMenuAction Action)
{
	switch (Action)
	{
	case EFRMenuAction::Start:
		// 메뉴를 먼저 닫아 입력 모드를 게임으로 돌린 뒤 캐릭터를 스폰한다 (새 폰 입력이 막히지 않게).
		SetScreen(EFRMenuScreen::None);
		if (UFRRunSubsystem* Run = RunSubsystem.Get())
		{
			Run->StartRunFromTitle();
		}
		break;
	case EFRMenuAction::Resume:
		SetScreen(EFRMenuScreen::None);
		break;
	case EFRMenuAction::Restart:
		// 일시정지를 먼저 풀어야 재시작 직후 상태가 바로 반영된다.
		SetScreen(EFRMenuScreen::None);
		if (UFRRunSubsystem* Run = RunSubsystem.Get())
		{
			Run->RestartRun();
		}
		break;
	case EFRMenuAction::Records:
		if (IsValid(Records))
		{
			RecordsReturnScreen = Screen;
			Records->SetRecords(GetCourseRecords());
			SetScreen(EFRMenuScreen::Records);
		}
		break;
	case EFRMenuAction::Back:
		SetScreen(RecordsReturnScreen);
		break;
	case EFRMenuAction::Title:
		// 중간에 None을 거치면 커서·입력 모드가 한 프레임 풀렸다 다시 잠기므로, 정지만 풀고 바로 캐릭터를 없앤 뒤 타이틀로 간다.
		if (UGameplayStatics::IsGamePaused(this))
		{
			UGameplayStatics::SetGamePaused(this, false);
		}
		if (UFRRunSubsystem* Run = RunSubsystem.Get())
		{
			Run->ReturnToTitle();
		}
		SetScreen(EFRMenuScreen::Title);
		break;
	case EFRMenuAction::Quit:
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
		break;
	}
}

void AFRHUD::SetScreen(EFRMenuScreen NewScreen)
{
	Screen = NewScreen;

	const auto Show = [](UFRMenuWidget* Menu, bool bShow)
	{
		if (!IsValid(Menu))
		{
			return;
		}
		const bool bWasVisible = Menu->IsVisible();
		Menu->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bShow && !bWasVisible)
		{
			Menu->OpenMenu();
		}
	};
	Show(Title, Screen == EFRMenuScreen::Title);
	Show(Pause, Screen == EFRMenuScreen::Pause);
	Show(Records, Screen == EFRMenuScreen::Records);

	if (Screen == EFRMenuScreen::Title && IsValid(Title))
	{
		FFRRunRecord BestRecord;
		const bool bHasBest = GetBestCourseRecord(BestRecord);
		Title->SetBestRecord(bHasBest ? &BestRecord : nullptr);
	}

	// 일시정지 메뉴와 거기서 연 기록 화면 동안만 게임을 멈춘다. 타이틀은 출발 옥상 대기라 멈추지 않는다.
	const bool bPaused = Screen == EFRMenuScreen::Pause ||
		(Screen == EFRMenuScreen::Records && RecordsReturnScreen == EFRMenuScreen::Pause);
	UGameplayStatics::SetGamePaused(this, bPaused);

	RefreshRunHUDVisibility();
	RefreshMusic();

	RefreshInputMode();
}

void AFRHUD::RefreshMusic()
{
	UFRMusicSubsystem* Music = MusicSubsystem.Get();
	if (!IsValid(Music))
	{
		return;
	}
	const UFRRunSubsystem* Run = RunSubsystem.Get();
	const bool bFromTitle = Screen == EFRMenuScreen::Title ||
		(Screen == EFRMenuScreen::Records && RecordsReturnScreen == EFRMenuScreen::Title);
	const bool bFinished = IsValid(Run) && Run->GetRunState() == EFRRunState::Finished;
	// 시작 연출(타이틀 START 직후)부터 주행 곡으로 넘어가, 비행 동안 교차 전환된다.
	Music->PlayTrack(bFromTitle ? EFRMusicTrack::Title : (bFinished ? EFRMusicTrack::Finish : EFRMusicTrack::Run));

	const bool bPaused = Screen == EFRMenuScreen::Pause ||
		(Screen == EFRMenuScreen::Records && RecordsReturnScreen == EFRMenuScreen::Pause);
	const bool bFalling = IsValid(Run) && Run->IsFallPresentationActive();
	Music->SetMood(bPaused ? EFRMusicMood::Paused : (bFalling ? EFRMusicMood::Falling : EFRMusicMood::Normal));
}

TArray<FFRRunRecord> AFRHUD::GetCourseRecords() const
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UFRRecordSubsystem* RecordSubsystem = GameInstance->GetSubsystem<UFRRecordSubsystem>())
		{
			const FName CourseId(*UGameplayStatics::GetCurrentLevelName(this, true));
			return RecordSubsystem->GetCourseRecords(CourseId);
		}
	}
	return {};
}

bool AFRHUD::GetBestCourseRecord(FFRRunRecord& OutRecord) const
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UFRRecordSubsystem* RecordSubsystem = GameInstance->GetSubsystem<UFRRecordSubsystem>())
		{
			const FName CourseId(*UGameplayStatics::GetCurrentLevelName(this, true));
			return RecordSubsystem->GetBestRecord(CourseId, OutRecord);
		}
	}
	return false;
}

void AFRHUD::RefreshInputMode()
{
	if (AFRPlayerController* FRPC = FRController.Get())
	{
		FRPC->SetRunInputBlocked(Screen != EFRMenuScreen::None);
	}

	APlayerController* PC = GetOwningPlayerController();
	const bool bWantUI = Screen != EFRMenuScreen::None || bFinishChoiceOpen;
	if (!IsValid(PC))
	{
		bUIInputActive = false;
		return;
	}

	// 포커스는 화면이 바뀔 때마다 다시 준다 (메뉴 → 기록 → 메뉴).
	UButton* Focus = nullptr;
	switch (Screen)
	{
	case EFRMenuScreen::Title:
		Focus = IsValid(Title) ? Title->GetDefaultFocusButton() : nullptr;
		break;
	case EFRMenuScreen::Pause:
		Focus = IsValid(Pause) ? Pause->GetDefaultFocusButton() : nullptr;
		break;
	case EFRMenuScreen::Records:
		Focus = IsValid(Records) ? Records->GetDefaultFocusButton() : nullptr;
		break;
	case EFRMenuScreen::None:
		Focus = (bFinishChoiceOpen && IsValid(Finish)) ? Finish->GetDefaultFocusButton() : nullptr;
		break;
	}

	APawn* Pawn = PC->GetPawn();
	if (bWantUI)
	{
		// GameAndUI: 버튼이 처리하지 않은 키(일시정지 키)는 플레이어 입력으로 넘어간다.
		FInputModeGameAndUI Mode;
		if (IsValid(Focus))
		{
			Mode.SetWidgetToFocus(Focus->TakeWidget());
		}
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
		if (!bUIInputActive && IsValid(Pawn))
		{
			Pawn->DisableInput(PC);
		}
	}
	else if (bUIInputActive)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		// 낙하 연출 중에는 캐릭터가 스스로 입력을 끈 상태라 되살리지 않는다 (리스폰 때 캐릭터가 켠다).
		const UFRRunSubsystem* Run = RunSubsystem.Get();
		const bool bFallActive = IsValid(Run) && Run->IsFallPresentationActive();
		if (IsValid(Pawn) && !bFallActive)
		{
			Pawn->EnableInput(PC);
		}
	}
	bUIInputActive = bWantUI;
}
