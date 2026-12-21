// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRRunSubsystem.h"
#include "Gameplay/FRRooftopZone.h"
#include "Gameplay/FRTimeBonusPickup.h"
#include "Gameplay/FRGameMode.h"
#include "Gameplay/FRRecordSubsystem.h"
#include "Gameplay/FRPresentationSubsystem.h"
#include "World/FRGoalBeacon.h"
#include "Character/FRRunnerCharacter.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "Core/FRLogChannels.h"
#include "Core/FRScoreSet.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Components/CapsuleComponent.h"

const FName UFRRunSubsystem::BackgroundTag(TEXT("FRBackground"));

namespace FRRunDefaults
{
	constexpr float FallPenaltySeconds = 10.f;
	constexpr float RespawnDelaySeconds = 0.5f;
	constexpr float FallSlowMoTimeDilation = 0.25f;
	constexpr float FallSlowMoSeconds = 1.5f;
	/** 장애물을 못 찾은 동작은 이 크기 (cm) 격자 칸으로 같은 자리 반복을 가린다. */
	constexpr float ScoreCellSize = 300.f;
	/** 한 판에 점수를 받는 (장애물, 동작) 짝 예상 수. 재시작할 때 미리 잡아 둔다. */
	constexpr int32 ScoredKeysReserve = 256;
}

void UFRRunSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ScoredKeys.Reserve(FRRunDefaults::ScoredKeysReserve);
	// 점수가 생기기 전 기록과 기준 시간이 바뀐 기록의 점수를 지금 규칙으로 맞춘다 (타이틀 최고 기록 표시 전에).
	const UGameInstance* GameInstance = InWorld.GetGameInstance();
	if (UFRRecordSubsystem* Records = GameInstance ? GameInstance->GetSubsystem<UFRRecordSubsystem>() : nullptr)
	{
		Records->ApplyScoreRules(GetScoreSet());
	}
}

const UFRScoreSet* UFRRunSubsystem::GetScoreSet()
{
	if (!bScoreSetLoaded)
	{
		bScoreSetLoaded = true;
		// 작은 데이터 에셋이라 처음 쓸 때 동기 로드한다.
		const AFRGameMode* GameMode = GetWorld()->GetAuthGameMode<AFRGameMode>();
		ScoreSet = GameMode ? GameMode->ScoreSettings.LoadSynchronous() : nullptr;
		if (!IsValid(ScoreSet))
		{
			UE_LOG(LogFRGameplay, Warning, TEXT("점수 규칙(ScoreSettings)이 없어 파쿠르 점수를 주지 않습니다."));
		}
	}
	return ScoreSet;
}

bool UFRRunSubsystem::IsComboActive() const
{
	const UWorld* World = GetWorld();
	return World && LastActionTime >= 0.f && World->GetTimerManager().IsTimerActive(ComboTimer);
}

void UFRRunSubsystem::EndCombo()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ComboTimer);
	}
	const bool bWasActive = LastActionTime >= 0.f;
	ComboChain = 0;
	LastActionTime = -1.f;
	LastComboMultiplier = 1.f;
	if (bWasActive)
	{
		OnComboEnded.Broadcast();
	}
}

void UFRRunSubsystem::NotifyParkourAction(EFRParkourAction Action, const UObject* Obstacle, const FVector& Location)
{
	if (RunState != EFRRunState::Running || bRespawnPending)
	{
		return;
	}
	const UFRScoreSet* Rules = GetScoreSet();
	const int32 BasePoints = IsValid(Rules) ? Rules->GetActionPoints(Action) : 0;
	if (BasePoints <= 0)
	{
		return;
	}

	FFRScoredKey Key;
	Key.Action = static_cast<uint8>(Action);
	if (IsValid(Obstacle))
	{
		Key.Obstacle = FObjectKey(Obstacle);
	}
	else
	{
		Key.Cell = FIntVector(FMath::FloorToInt(Location.X / FRRunDefaults::ScoreCellSize),
			FMath::FloorToInt(Location.Y / FRRunDefaults::ScoreCellSize),
			FMath::FloorToInt(Location.Z / FRRunDefaults::ScoreCellSize));
	}
	bool bAlreadyScored = false;
	ScoredKeys.Add(Key, &bAlreadyScored);
	if (bAlreadyScored)
	{
		UE_LOG(LogFRGameplay, Verbose, TEXT("점수 없음 (이미 받은 장애물): %s %s"), *UEnum::GetValueAsString(Action),
			*GetNameSafe(Obstacle));
		return;
	}

	// 콤보: 앞 동작의 창 안이면 이어지고, 아니면 새로 시작한다.
	ComboChain = IsComboActive() ? ComboChain + 1 : 0;
	LastComboMultiplier = Rules->GetComboMultiplier(ComboChain);
	LastActionTime = GetNow();
	GetWorld()->GetTimerManager().SetTimer(
		ComboTimer, this, &UFRRunSubsystem::EndCombo, FMath::Max(Rules->ComboWindow, KINDA_SMALL_NUMBER), false);

	FFRScoreEvent Event;
	Event.Action = Action;
	Event.Multiplier = LastComboMultiplier;
	Event.Points = FMath::RoundToInt(static_cast<float>(BasePoints) * LastComboMultiplier);
	ActionScore += Event.Points;
	++ActionCount;
	Event.ActionScore = ActionScore;
	UE_LOG(LogFRGameplay, Log, TEXT("파쿠르 점수: %s +%d (x%.1f, 합계 %d) %s"), *UEnum::GetValueAsString(Action),
		Event.Points, Event.Multiplier, ActionScore, *GetNameSafe(Obstacle));
	OnScoreAdded.Broadcast(Event);
}

bool UFRRunSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFRRunSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
		World->GetTimerManager().ClearTimer(FallSlowMoTimer);
		World->GetTimerManager().ClearTimer(ComboTimer);
		if (bFallPresentationActive)
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		}
	}
	bFallPresentationActive = false;
	StartZone.Reset();
	CheckpointZone.Reset();
	PendingRespawnRunner.Reset();
	Zones.Reset();
	Pickups.Reset();
	ScoredKeys.Empty();
	OnDebugRunChanged.Clear();
	OnComboEnded.Clear();
	Super::Deinitialize();
}

float UFRRunSubsystem::GetNow() const
{
	return GetWorld()->GetTimeSeconds();
}

float UFRRunSubsystem::GetElapsedRunTime() const
{
	switch (RunState)
	{
	case EFRRunState::Running:
	{
		const float Now = GetNow();
		return Now - RunStartTime - RunClockPausedTotal - (bRunClockPaused ? Now - RunClockPausedAt : 0.f);
	}
	case EFRRunState::Finished:
		return FrozenRunTime;
	default:
		return 0.f;
	}
}

float UFRRunSubsystem::GetTotalTime() const
{
	return FMath::Max(0.f, GetElapsedRunTime() + PenaltyTime - BonusTime);
}

float UFRRunSubsystem::GetFallPenaltySeconds() const
{
	const AFRGameMode* GameMode = GetWorld()->GetAuthGameMode<AFRGameMode>();
	return GameMode ? GameMode->FallPenaltySeconds : FRRunDefaults::FallPenaltySeconds;
}

float UFRRunSubsystem::GetRespawnDelaySeconds() const
{
	const AFRGameMode* GameMode = GetWorld()->GetAuthGameMode<AFRGameMode>();
	return GameMode ? GameMode->RespawnDelaySeconds : FRRunDefaults::RespawnDelaySeconds;
}

float UFRRunSubsystem::GetFallSlowMoTimeDilation() const
{
	const AFRGameMode* GameMode = GetWorld()->GetAuthGameMode<AFRGameMode>();
	return GameMode ? GameMode->FallSlowMoTimeDilation : FRRunDefaults::FallSlowMoTimeDilation;
}

float UFRRunSubsystem::GetFallSlowMoSeconds() const
{
	const AFRGameMode* GameMode = GetWorld()->GetAuthGameMode<AFRGameMode>();
	return GameMode ? GameMode->FallSlowMoSeconds : FRRunDefaults::FallSlowMoSeconds;
}

void UFRRunSubsystem::PauseRunClock()
{
	if (!bRunClockPaused)
	{
		bRunClockPaused = true;
		RunClockPausedAt = GetNow();
	}
}

void UFRRunSubsystem::ResumeRunClock()
{
	if (bRunClockPaused)
	{
		bRunClockPaused = false;
		RunClockPausedTotal += GetNow() - RunClockPausedAt;
	}
}

void UFRRunSubsystem::SetFallPresentationActive(bool bActive)
{
	if (bFallPresentationActive != bActive)
	{
		bFallPresentationActive = bActive;
		OnFallPresentationChanged.Broadcast(bActive);
	}
}

void UFRRunSubsystem::SetRunState(EFRRunState NewState)
{
	if (RunState == NewState)
	{
		return;
	}
	RunState = NewState;
	UE_LOG(LogFRGameplay, Log, TEXT("런 상태: %s"), *UEnum::GetValueAsString(NewState));
	OnRunStateChanged.Broadcast(NewState);
}

void UFRRunSubsystem::RegisterZone(AFRRooftopZone* Zone)
{
	if (!IsValid(Zone))
	{
		return;
	}
	const FBox Bounds = Zone->GetWorldAreaBounds();
	for (FFRZoneEntry& Entry : Zones)
	{
		if (Entry.Zone.Get() == Zone)
		{
			Entry.WorldBounds = Bounds;
			if (Zone->RooftopRole == EFRRooftopRole::Start)
			{
				StartZone = Zone;
			}
			return;
		}
	}
	Zones.Add({Zone, Bounds});
	if (Zone->RooftopRole == EFRRooftopRole::Start)
	{
		StartZone = Zone;
	}
}

void UFRRunSubsystem::UnregisterZone(AFRRooftopZone* Zone)
{
	if (StartZone.Get() == Zone)
	{
		StartZone.Reset();
	}
	Zones.RemoveAll([Zone](const FFRZoneEntry& Entry) { return !Entry.Zone.IsValid() || Entry.Zone.Get() == Zone; });
}

void UFRRunSubsystem::RefreshZone(AFRRooftopZone* Zone)
{
	if (!IsValid(Zone))
	{
		return;
	}
	const FBox Bounds = Zone->GetWorldAreaBounds();
	for (FFRZoneEntry& Entry : Zones)
	{
		if (Entry.Zone.Get() == Zone)
		{
			Entry.WorldBounds = Bounds;
			break;
		}
	}
	if (Zone->RooftopRole == EFRRooftopRole::Start)
	{
		StartZone = Zone;
	}
	else if (StartZone.Get() == Zone)
	{
		StartZone.Reset();
	}
}

void UFRRunSubsystem::RegisterPickup(AFRTimeBonusPickup* Pickup)
{
	if (IsValid(Pickup))
	{
		Pickups.AddUnique(Pickup);
	}
}

void UFRRunSubsystem::UnregisterPickup(AFRTimeBonusPickup* Pickup)
{
	Pickups.RemoveAll([Pickup](const TWeakObjectPtr<AFRTimeBonusPickup>& Entry)
	{ return !Entry.IsValid() || Entry.Get() == Pickup; });
}

AFRRooftopZone* UFRRunSubsystem::FindZoneAt(const FVector& Location) const
{
	// 3구역 고층 타워는 셋백 층이 겹쳐 쌓여 아래 옥상 영역(지붕+5m)이 위 옥상(헬기장 Goal 포함)을 덮을 수 있다.
	// 겹치는 영역이 여러 개면 바닥 높이(WorldBounds.Min.Z)가 가장 높은 영역이 실제로 밟은 옥상이다.
	AFRRooftopZone* BestZone = nullptr;
	double BestFloorZ = -TNumericLimits<double>::Max();
	for (const FFRZoneEntry& Entry : Zones)
	{
		if (!Entry.WorldBounds.IsInsideOrOn(Location) || Entry.WorldBounds.Min.Z < BestFloorZ)
		{
			continue;
		}
		AFRRooftopZone* Zone = Entry.Zone.Get();
		if (IsValid(Zone) && Zone->ContainsLocation(Location))
		{
			BestZone = Zone;
			BestFloorZ = Entry.WorldBounds.Min.Z;
		}
	}
	return BestZone;
}

AFRRooftopZone* UFRRunSubsystem::FindStartZone() const
{
	if (AFRRooftopZone* Cached = StartZone.Get())
	{
		if (Cached->RooftopRole == EFRRooftopRole::Start)
		{
			return Cached;
		}
	}
	for (const FFRZoneEntry& Entry : Zones)
	{
		AFRRooftopZone* Zone = Entry.Zone.Get();
		if (IsValid(Zone) && Zone->RooftopRole == EFRRooftopRole::Start)
		{
			return Zone;
		}
	}
	return nullptr;
}

AFRRunnerCharacter* UFRRunSubsystem::GetLocalRunner() const
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	return Controller ? Cast<AFRRunnerCharacter>(Controller->GetPawn()) : nullptr;
}

void UFRRunSubsystem::RegisterGoalBeacon(AFRGoalBeacon* Beacon)
{
	if (IsValid(Beacon))
	{
		GoalBeacons.AddUnique(Beacon);
	}
}

void UFRRunSubsystem::UnregisterGoalBeacon(AFRGoalBeacon* Beacon)
{
	GoalBeacons.RemoveAll(
		[Beacon](const TWeakObjectPtr<AFRGoalBeacon>& Entry) { return !Entry.IsValid() || Entry.Get() == Beacon; });
}

void UFRRunSubsystem::NotifyReachedGoal(AFRRunnerCharacter* Runner, AFRGoalBeacon* Beacon)
{
	if (!IsValid(Runner) || bRespawnPending || RunState != EFRRunState::Running)
	{
		return;
	}
	UE_LOG(LogFRGameplay, Log, TEXT("목표 빛 기둥 도달"));
	// 판을 끝내기 전에 연출을 시작해, 도착 알림을 받는 HUD가 기록 창을 연출 뒤로 미룰 수 있게 한다.
	if (UFRPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UFRPresentationSubsystem>())
	{
		const AFRRooftopZone* Start = FindStartZone();
		const FVector CourseStart = IsValid(Start) ? Start->GetActorLocation() : Runner->GetActorLocation();
		Presentation->PlayOutro(Runner, Beacon, CourseStart);
	}
	FinishRun();
}

void UFRRunSubsystem::CancelPresentation()
{
	if (UFRPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UFRPresentationSubsystem>())
	{
		Presentation->Cancel();
	}
}

void UFRRunSubsystem::NotifyLeftStartZone(AFRRunnerCharacter* Runner)
{
	// 리스폰으로 출발 옥상에 돌아왔다가 다시 나가는 경우에도 진행 중이면 아무것도 하지 않는다.
	if (RunState != EFRRunState::Ready || bRespawnPending || !IsValid(Runner))
	{
		return;
	}
	// 시작 연출에서 걸어 들어오는 동안은 출발로 보지 않는다 (카메라 뒤 시작점이 출발 영역 밖일 수 있다).
	if (const UFRPresentationSubsystem* Presentation = GetWorld()->GetSubsystem<UFRPresentationSubsystem>())
	{
		if (Presentation->IsIntroPlaying())
		{
			return;
		}
	}
	RunStartTime = GetNow();
	SetRunState(EFRRunState::Running);
}

void UFRRunSubsystem::NotifyPawnGrounded(AFRRunnerCharacter* Runner)
{
	if (!IsValid(Runner) || bRespawnPending)
	{
		return;
	}

	AFRRooftopZone* Zone = FindZoneAt(Runner->GetActorLocation());
	if (!Zone)
	{
		return;
	}

	if (Zone->RooftopRole == EFRRooftopRole::Goal)
	{
		// 빛 기둥이 있으면 기둥에 닿아야 도착한다 (헬기장에 올라서기만 하고 기둥에 못 닿았는데 끝나는 것이 어색했다).
		// 헬기장은 일반 옥상처럼 리스폰 지점이 된다. 기둥이 없는 시험 맵은 예전처럼 내려서면 도착한다.
		GoalBeacons.RemoveAll([](const TWeakObjectPtr<AFRGoalBeacon>& Entry) { return !Entry.IsValid(); });
		if (GoalBeacons.IsEmpty())
		{
			if (RunState == EFRRunState::Running)
			{
				FinishRun();
			}
			return;
		}
	}

	if (CheckpointZone.Get() != Zone)
	{
		CheckpointZone = Zone;
		UE_LOG(LogFRGameplay, Verbose, TEXT("리스폰 옥상 갱신: %s"), *Zone->GetActorNameOrLabel());
	}
}

void UFRRunSubsystem::NotifyFell(AFRRunnerCharacter* Runner)
{
	if (!IsValid(Runner) || bRespawnPending || RunState == EFRRunState::Finished)
	{
		return;
	}

	CancelPresentation();
	EndCombo();
	LastFallPenalty = 0.f;
	if (RunState == EFRRunState::Running)
	{
		const float Penalty = GetFallPenaltySeconds();
		PenaltyTime += Penalty;
		LastFallPenalty = Penalty;
		++FallCount;
		UE_LOG(LogFRGameplay, Log, TEXT("낙하: +%.1f초 (누적 %d회)"), Penalty, FallCount);
		OnPenaltyAdded.Broadcast(Penalty);
		// 연출이 길어도 손해는 패널티만큼이도록, 리스폰까지 주행 시간을 멈춘다.
		PauseRunClock();
	}

	bRespawnPending = true;
	PendingRespawnRunner = Runner;
	SetFallPresentationActive(true);
	Runner->EnterFallRagdoll();

	// 타이머도 늦춰진 시간으로 흐르므로, 실제 시간으로 FallSlowMoSeconds가 되게 배율을 곱한다.
	const float Dilation = GetFallSlowMoTimeDilation();
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
	GetWorld()->GetTimerManager().SetTimer(FallSlowMoTimer, this, &UFRRunSubsystem::EndFallSlowMotion,
		FMath::Max(GetFallSlowMoSeconds() * Dilation, KINDA_SMALL_NUMBER), false);
}

void UFRRunSubsystem::NotifyLandedOnBackground(AFRRunnerCharacter* Runner)
{
	if (!IsValid(Runner) || bRespawnPending || RunState == EFRRunState::Finished)
	{
		return;
	}

	UE_LOG(LogFRGameplay, Log, TEXT("배경 건물에 내려섬: 패널티 없이 직전 옥상으로 되돌립니다."));
	bRespawnPending = true;
	PendingRespawnRunner = Runner;
	// 이동 모드가 바뀌는 콜백 안에서 캐릭터를 옮기지 않도록 다음 틱에 리스폰한다.
	// RespawnTimer를 써서 재시작·디버그 순간이동(CancelFallPresentation)이 함께 취소하게 한다.
	GetWorld()->GetTimerManager().SetTimer(
		RespawnTimer, this, &UFRRunSubsystem::ExecuteRespawn, KINDA_SMALL_NUMBER, false);
}

void UFRRunSubsystem::EndFallSlowMotion()
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	GetWorld()->GetTimerManager().SetTimer(RespawnTimer, this, &UFRRunSubsystem::ExecuteRespawn,
		FMath::Max(GetRespawnDelaySeconds(), KINDA_SMALL_NUMBER), false);
}

void UFRRunSubsystem::CancelFallPresentation()
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(FallSlowMoTimer);
	Timers.ClearTimer(RespawnTimer);
	if (bFallPresentationActive)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	bRespawnPending = false;
	PendingRespawnRunner.Reset();
	ResumeRunClock();
	SetFallPresentationActive(false);
}

FTransform UFRRunSubsystem::GetSafeRespawnTransform(const AFRRooftopZone* Zone, const AFRRunnerCharacter* Runner)
{
	const UCapsuleComponent* Capsule = Runner->GetCapsuleComponent();
	if (!IsValid(Capsule))
	{
		return Zone->GetRespawnTransform();
	}
	return Zone->FindSafeRespawnTransform(
		Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight(), Runner);
}

void UFRRunSubsystem::ExecuteRespawn()
{
	bRespawnPending = false;
	ResumeRunClock();
	SetFallPresentationActive(false);
	AFRRunnerCharacter* Runner = PendingRespawnRunner.Get();
	PendingRespawnRunner.Reset();
	if (!IsValid(Runner))
	{
		return;
	}

	AFRRooftopZone* Target = CheckpointZone.Get();
	if (!IsValid(Target))
	{
		Target = FindStartZone();
	}
	if (!IsValid(Target))
	{
		UE_LOG(
			LogFRGameplay, Warning, TEXT("리스폰할 옥상이 없습니다. 레벨에 Start 역할의 AFRRooftopZone을 배치하세요."));
		return;
	}
	Runner->ResetForRespawn(GetSafeRespawnTransform(Target, Runner));
	if (UFRMovementFeedbackComponent* Feedback = Runner->GetMovementFeedback())
	{
		Feedback->NotifyRespawned();
	}
}

void UFRRunSubsystem::NotifyBonusCollected(AFRTimeBonusPickup* Pickup)
{
	if (!IsValid(Pickup) || Pickup->IsCollected() || RunState != EFRRunState::Running)
	{
		return;
	}
	Pickup->MarkCollected();
	BonusTime += Pickup->BonusSeconds;
	++BonusCount;
	UE_LOG(LogFRGameplay, Log, TEXT("점수 오브젝트: -%.1f초 (누적 %d개)"), Pickup->BonusSeconds, BonusCount);
	OnBonusCollected.Broadcast(-Pickup->BonusSeconds);
}

void UFRRunSubsystem::NotifyDebugTeleportUsed()
{
	// 낙하 연출 도중 순간이동하면 연출을 끝낸다 (캐릭터 쪽 랙돌은 ResetForRespawn이 이미 풀었다).
	CancelFallPresentation();
	CancelPresentation();
	if (RunState == EFRRunState::Running && !bDebugRun)
	{
		bDebugRun = true;
		OnDebugRunChanged.Broadcast();
	}
}

void UFRRunSubsystem::FinishRun()
{
	FrozenRunTime = GetElapsedRunTime();
	SetRunState(EFRRunState::Finished);

	FFRRunResult Result;
	Result.Record.RunTime = FrozenRunTime;
	Result.Record.PenaltyTime = PenaltyTime;
	Result.Record.FallCount = FallCount;
	Result.Record.BonusTime = BonusTime;
	Result.Record.BonusCount = BonusCount;
	Result.Record.TotalTime = GetTotalTime();
	Result.Record.Date = FDateTime::Now();
	const UFRScoreSet* Rules = GetScoreSet();
	Result.Record.TimeScore = IsValid(Rules) ? Rules->ComputeTimeScore(Result.Record.TotalTime) : 0;
	Result.Record.ActionScore = ActionScore;
	Result.Record.ActionCount = ActionCount;
	Result.Record.TotalScore = Result.Record.TimeScore + ActionScore;
	Result.Record.bScored = true;
	Result.bDebugRun = bDebugRun;
	EndCombo();

	if (!bDebugRun)
	{
		if (UFRRecordSubsystem* Records = GetWorld()->GetGameInstance()->GetSubsystem<UFRRecordSubsystem>())
		{
			const FName CourseId(*UGameplayStatics::GetCurrentLevelName(this, true));
			Result.Rank = Records->SubmitRecord(CourseId, Result.Record);
		}
	}

	UE_LOG(LogFRGameplay, Log,
		TEXT("완료: 점수 %d (시간 %d + 파쿠르 %d, 동작 %d), 기록 %.2f초 (주행 %.2f + 패널티 %.1f - 보너스 %.1f), 순위 "
			 "%d%s"),
		Result.Record.TotalScore, Result.Record.TimeScore, ActionScore, ActionCount, Result.Record.TotalTime,
		FrozenRunTime, PenaltyTime, BonusTime, Result.Rank, bDebugRun ? TEXT(" [디버그, 미저장]") : TEXT(""));
	LastResult = Result;
	OnRunFinished.Broadcast(Result);
}

void UFRRunSubsystem::RestartRun()
{
	CancelFallPresentation();
	CancelPresentation();
	for (const TWeakObjectPtr<AFRGoalBeacon>& Entry : GoalBeacons)
	{
		if (AFRGoalBeacon* GoalBeacon = Entry.Get())
		{
			GoalBeacon->ResetBeam();
		}
	}

	RunStartTime = 0.f;
	bRunClockPaused = false;
	RunClockPausedTotal = 0.f;
	LastFallPenalty = 0.f;
	FrozenRunTime = 0.f;
	PenaltyTime = 0.f;
	BonusTime = 0.f;
	FallCount = 0;
	BonusCount = 0;
	bDebugRun = false;
	CheckpointZone.Reset();
	EndCombo();
	ActionScore = 0;
	ActionCount = 0;
	ScoredKeys.Reset();

	for (const TWeakObjectPtr<AFRTimeBonusPickup>& Entry : Pickups)
	{
		if (AFRTimeBonusPickup* Pickup = Entry.Get())
		{
			Pickup->ResetPickup();
		}
	}

	SetRunState(EFRRunState::Ready);

	AFRRooftopZone* Start = FindStartZone();
	AFRRunnerCharacter* Runner = GetLocalRunner();
	if (IsValid(Start) && IsValid(Runner))
	{
		Runner->ResetForRespawn(GetSafeRespawnTransform(Start, Runner));
	}
	UE_LOG(LogFRGameplay, Log, TEXT("재시작"));
}

void UFRRunSubsystem::StartRunFromTitle()
{
	UWorld* World = GetWorld();
	AFRGameMode* GameMode = World ? World->GetAuthGameMode<AFRGameMode>() : nullptr;
	if (IsValid(GameMode))
	{
		// 이미 캐릭터가 있으면(바로 스폰하는 설정) 스폰하지 않고 판만 초기화한다.
		GameMode->SpawnRunner(World->GetFirstPlayerController());
	}
	RestartRun();
	// 시작 연출은 타이틀의 START에서만 (재시작은 바로 출발 옥상에서, 2026-12-07 사용자 결정).
	if (UFRPresentationSubsystem* Presentation = World ? World->GetSubsystem<UFRPresentationSubsystem>() : nullptr)
	{
		Presentation->PlayIntro(World->GetFirstPlayerController());
	}
}

void UFRRunSubsystem::ReturnToTitle()
{
	// 낙하 연출·리스폰 타이머를 먼저 끝내야 없어진 캐릭터로 리스폰하지 않는다.
	RestartRun();
	UWorld* World = GetWorld();
	if (AFRGameMode* GameMode = World ? World->GetAuthGameMode<AFRGameMode>() : nullptr)
	{
		GameMode->DespawnRunner(World->GetFirstPlayerController());
	}
}
