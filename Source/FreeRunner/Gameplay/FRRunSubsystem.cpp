// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRRunSubsystem.h"
#include "Gameplay/FRRooftopZone.h"
#include "Gameplay/FRTimeBonusPickup.h"
#include "Gameplay/FRGameMode.h"
#include "Gameplay/FRRecordSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Core/FRLogChannels.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace FRRunDefaults
{
	constexpr float FallPenaltySeconds = 10.f;
	constexpr float RespawnDelaySeconds = 0.5f;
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
	}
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
		return GetNow() - RunStartTime;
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
	if (IsValid(Zone))
	{
		Zones.AddUnique(Zone);
	}
}

void UFRRunSubsystem::UnregisterZone(AFRRooftopZone* Zone)
{
	Zones.RemoveAll([Zone](const TWeakObjectPtr<AFRRooftopZone>& Entry) { return !Entry.IsValid() || Entry.Get() == Zone; });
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
	Pickups.RemoveAll([Pickup](const TWeakObjectPtr<AFRTimeBonusPickup>& Entry) { return !Entry.IsValid() || Entry.Get() == Pickup; });
}

AFRRooftopZone* UFRRunSubsystem::FindZoneAt(const FVector& Location) const
{
	for (const TWeakObjectPtr<AFRRooftopZone>& Entry : Zones)
	{
		AFRRooftopZone* Zone = Entry.Get();
		if (IsValid(Zone) && Zone->ContainsLocation(Location))
		{
			return Zone;
		}
	}
	return nullptr;
}

AFRRooftopZone* UFRRunSubsystem::FindStartZone() const
{
	for (const TWeakObjectPtr<AFRRooftopZone>& Entry : Zones)
	{
		AFRRooftopZone* Zone = Entry.Get();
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

void UFRRunSubsystem::NotifyLeftStartZone(AFRRunnerCharacter* Runner)
{
	// 리스폰으로 출발 옥상에 돌아왔다가 다시 나가는 경우에도 진행 중이면 아무것도 하지 않는다.
	if (RunState != EFRRunState::Ready || bRespawnPending || !IsValid(Runner))
	{
		return;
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
		if (RunState == EFRRunState::Running)
		{
			FinishRun();
		}
		return;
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

	if (RunState == EFRRunState::Running)
	{
		const float Penalty = GetFallPenaltySeconds();
		PenaltyTime += Penalty;
		++FallCount;
		UE_LOG(LogFRGameplay, Log, TEXT("낙하: +%.1f초 (누적 %d회)"), Penalty, FallCount);
		OnPenaltyAdded.Broadcast(Penalty);
	}

	bRespawnPending = true;
	PendingRespawnRunner = Runner;
	GetWorld()->GetTimerManager().SetTimer(RespawnTimer, this, &UFRRunSubsystem::ExecuteRespawn, FMath::Max(GetRespawnDelaySeconds(), KINDA_SMALL_NUMBER), false);
}

void UFRRunSubsystem::ExecuteRespawn()
{
	bRespawnPending = false;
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
		UE_LOG(LogFRGameplay, Warning, TEXT("리스폰할 옥상이 없습니다. 레벨에 Start 역할의 AFRRooftopZone을 배치하세요."));
		return;
	}
	Runner->ResetForRespawn(Target->GetRespawnTransform());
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
	if (RunState == EFRRunState::Running)
	{
		bDebugRun = true;
	}
}

void UFRRunSubsystem::FinishRun()
{
	FrozenRunTime = GetNow() - RunStartTime;
	SetRunState(EFRRunState::Finished);

	FFRRunResult Result;
	Result.Record.RunTime = FrozenRunTime;
	Result.Record.PenaltyTime = PenaltyTime;
	Result.Record.FallCount = FallCount;
	Result.Record.BonusTime = BonusTime;
	Result.Record.BonusCount = BonusCount;
	Result.Record.TotalTime = GetTotalTime();
	Result.Record.Date = FDateTime::Now();
	Result.bDebugRun = bDebugRun;

	if (!bDebugRun)
	{
		if (UFRRecordSubsystem* Records = GetWorld()->GetGameInstance()->GetSubsystem<UFRRecordSubsystem>())
		{
			const FName CourseId(*UGameplayStatics::GetCurrentLevelName(this, true));
			Result.Rank = Records->SubmitRecord(CourseId, Result.Record);
		}
	}

	UE_LOG(LogFRGameplay, Log, TEXT("완료: 기록 %.2f초 (주행 %.2f + 패널티 %.1f - 보너스 %.1f), 순위 %d%s"),
		Result.Record.TotalTime, FrozenRunTime, PenaltyTime, BonusTime, Result.Rank, bDebugRun ? TEXT(" [디버그, 미저장]") : TEXT(""));
	LastResult = Result;
	OnRunFinished.Broadcast(Result);
}

void UFRRunSubsystem::RestartRun()
{
	GetWorld()->GetTimerManager().ClearTimer(RespawnTimer);
	bRespawnPending = false;
	PendingRespawnRunner.Reset();

	RunStartTime = 0.f;
	FrozenRunTime = 0.f;
	PenaltyTime = 0.f;
	BonusTime = 0.f;
	FallCount = 0;
	BonusCount = 0;
	bDebugRun = false;
	CheckpointZone.Reset();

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
		Runner->ResetForRespawn(Start->GetRespawnTransform());
	}
	UE_LOG(LogFRGameplay, Log, TEXT("재시작"));
}
