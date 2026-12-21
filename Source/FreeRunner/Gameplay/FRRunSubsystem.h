// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/FRTypes.h"
#include "UObject/ObjectKey.h"
#include "FRRunSubsystem.generated.h"

class AFRGoalBeacon;
class AFRRooftopZone;
class AFRRunnerCharacter;
class AFRTimeBonusPickup;
class UFRScoreSet;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFROnRunStateChangedSignature, EFRRunState, NewState);
/** 기록 시간이 바뀌었을 때 (초, 패널티는 +, 보너스는 - 방향 값). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFROnRunTimeAdjustedSignature, float, Seconds);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFROnRunFinishedSignature, const FFRRunResult&, Result);
/** 낙하 탈락 연출(슬로우 모션·랙돌)이 시작되거나 끝났을 때. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFROnFallPresentationChangedSignature, bool, bActive);
/** 파쿠르 점수를 더했을 때 (2026-12-21). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFROnScoreAddedSignature, const FFRScoreEvent&, ScoreEvent);

/**
 * 한 판(런)의 상태·시간·리스폰을 관리한다.
 * 옥상 영역과 점수 오브젝트는 스스로 등록하고, 캐릭터·낙하 영역·오브젝트가 Notify 함수로 사건을 알린다.
 * 시간은 Tick 없이 시작 시각과 현재 월드 시간의 차이로 계산한다.
 */
UCLASS()
class FREERUNNER_API UFRRunSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	EFRRunState GetRunState() const { return RunState; }

	/** 주행 시간 (패널티·보너스 제외). 완료 후에는 멈춘 값을 돌려준다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	float GetElapsedRunTime() const;

	/** 현재 기록 = 주행 시간 + 패널티 - 보너스 (0 미만으로 내려가지 않는다). */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	float GetTotalTime() const;

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	float GetPenaltyTime() const { return PenaltyTime; }

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	float GetBonusTime() const { return BonusTime; }

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	int32 GetFallCount() const { return FallCount; }

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	int32 GetBonusCount() const { return BonusCount; }

	/** 이번 판 파쿠르 점수 합계 (콤보 배율 포함). */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	int32 GetActionScore() const { return ActionScore; }

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	int32 GetActionCount() const { return ActionCount; }

	/** 콤보가 이어지는 중인지 (마지막 동작 뒤 ComboWindow 안). */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	bool IsComboActive() const;

	/** 마지막 동작에 적용한 콤보 배율. 콤보가 끊겼으면 1. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	float GetComboMultiplier() const { return IsComboActive() ? LastComboMultiplier : 1.f; }

	/** 점수 규칙. 비어 있으면 점수 없이 시간만 잰다. */
	const UFRScoreSet* GetScoreSet();

	/**
	 * 파쿠르 동작을 했다 (이동 연출 컴포넌트가 부른다). 주행 중이고 이번 판에 이 (장애물, 동작) 짝이 처음이면
	 * 콤보 배율을 곱한 점수를 더하고 OnScoreAdded를 알린다.
	 * @param Obstacle 넘은 장애물·벽. nullptr이면 Location을 격자로 나눠 같은 자리 반복을 막는다.
	 */
	void NotifyParkourAction(EFRParkourAction Action, const UObject* Obstacle, const FVector& Location);

	/** 디버그 순간이동을 써서 이번 판을 기록에 남기지 않는지. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	bool IsDebugRun() const { return bDebugRun; }

	/** 낙하 탈락 연출 중인지 (낙하부터 리스폰까지). */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	bool IsFallPresentationActive() const { return bFallPresentationActive; }

	/** 마지막 낙하에 더한 패널티 (초). 대기 중 낙하처럼 패널티가 없었으면 0. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	float GetLastFallPenalty() const { return LastFallPenalty; }

	/** 마지막으로 끝난 판의 결과. 끝난 판이 없으면 기본값. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	FFRRunResult GetLastResult() const { return LastResult; }

	/** 기록과 오브젝트를 초기화하고 출발 지점으로 돌아간다. */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Run")
	void RestartRun();

	/** 타이틀의 START: 캐릭터가 없으면 스폰하고 판을 처음부터 시작한다 (출발 옥상의 빈 자리로 옮김). */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Run")
	void StartRunFromTitle();

	/** 타이틀로 돌아가기: 판을 초기화하고 캐릭터를 없앤 뒤 타이틀 카메라로 돌아간다. */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Run")
	void ReturnToTitle();

	void RegisterZone(AFRRooftopZone* Zone);
	void UnregisterZone(AFRRooftopZone* Zone);
	/** 옥상 영역의 역할이나 크기가 바뀐 뒤 캐시된 경계·출발 영역을 갱신한다. */
	void RefreshZone(AFRRooftopZone* Zone);
	void RegisterPickup(AFRTimeBonusPickup* Pickup);
	void UnregisterPickup(AFRTimeBonusPickup* Pickup);

	/** 목표 빛 기둥 (2026-12-07). 하나라도 등록돼 있으면 Goal 옥상에 내려서는 것만으로는 도착하지 않는다. */
	void RegisterGoalBeacon(AFRGoalBeacon* Beacon);
	void UnregisterGoalBeacon(AFRGoalBeacon* Beacon);
	/** 목표 빛 기둥에 닿았다. 주행 중이면 엔딩 연출을 시작하고 도착 처리한다. */
	void NotifyReachedGoal(AFRRunnerCharacter* Runner, AFRGoalBeacon* Beacon);

	/**
	 * 캐릭터가 땅에 섰다 (착지·맨틀 종료 포함). 서 있는 옥상을 리스폰 지점으로 갱신한다.
	 * 목표 빛 기둥이 없는 맵에서만 Goal 옥상에 내려서면 도착 처리한다.
	 */
	void NotifyPawnGrounded(AFRRunnerCharacter* Runner);
	/** 출발 영역을 벗어났다. 대기 중이면 타이머를 시작한다. */
	void NotifyLeftStartZone(AFRRunnerCharacter* Runner);
	/** 낙하 영역에 닿았거나 월드 밖으로 떨어졌다. */
	void NotifyFell(AFRRunnerCharacter* Runner);
	/** 갈 수 없는 배경 건물(PCG) 옥상에 내려섰다. 패널티·연출 없이 직전 옥상으로 되돌린다 (기획서 3-1). */
	void NotifyLandedOnBackground(AFRRunnerCharacter* Runner);

	/** 배경 건물 표시. PCG가 만든 메시 컴포넌트나 그 액터에 붙인다. 이 바닥에 착지하면 NotifyLandedOnBackground. */
	static const FName BackgroundTag;
	void NotifyBonusCollected(AFRTimeBonusPickup* Pickup);
	/** 진행 중에 디버그 순간이동을 쓰면 이번 판은 기록하지 않는다. */
	void NotifyDebugTeleportUsed();

	UPROPERTY(BlueprintAssignable, Category = "FreeRunner|Run")
	FFROnRunStateChangedSignature OnRunStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "FreeRunner|Run")
	FFROnRunTimeAdjustedSignature OnPenaltyAdded;

	UPROPERTY(BlueprintAssignable, Category = "FreeRunner|Run")
	FFROnRunTimeAdjustedSignature OnBonusCollected;

	UPROPERTY(BlueprintAssignable, Category = "FreeRunner|Run")
	FFROnRunFinishedSignature OnRunFinished;

	UPROPERTY(BlueprintAssignable, Category = "FreeRunner|Run")
	FFROnFallPresentationChangedSignature OnFallPresentationChanged;

	UPROPERTY(BlueprintAssignable, Category = "FreeRunner|Run")
	FFROnScoreAddedSignature OnScoreAdded;

	/** 콤보가 끊겼을 때 (시간 초과·낙하·재시작). HUD가 배율 표시를 숨긴다. */
	FSimpleMulticastDelegate OnComboEnded;

	/** 디버그 순간이동으로 이번 판이 디버그 런으로 바뀌었을 때 (HUD 통계 즉시 갱신용). */
	FSimpleMulticastDelegate OnDebugRunChanged;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	void SetRunState(EFRRunState NewState);
	void FinishRun();
	void ExecuteRespawn();
	/** 슬로우 모션을 끝내고 리스폰 대기를 시작한다. */
	void EndFallSlowMotion();
	/** 진행 중인 낙하 연출을 즉시 끝낸다 (재시작·디버그 순간이동). 리스폰은 호출한 쪽이 맡는다. */
	void CancelFallPresentation();
	void SetFallPresentationActive(bool bActive);
	void PauseRunClock();
	void ResumeRunClock();
	float GetFallSlowMoTimeDilation() const;
	float GetFallSlowMoSeconds() const;
	AFRRooftopZone* FindZoneAt(const FVector& Location) const;
	AFRRooftopZone* FindStartZone() const;
	/** 캐릭터 캡슐 크기로 그 옥상의 끼지 않는 리스폰 위치를 찾는다. */
	static FTransform GetSafeRespawnTransform(const AFRRooftopZone* Zone, const AFRRunnerCharacter* Runner);
	AFRRunnerCharacter* GetLocalRunner() const;
	/** 시작·엔딩 연출이 진행 중이면 끊는다 (재시작·낙하·순간이동). */
	void CancelPresentation();
	float GetFallPenaltySeconds() const;
	float GetRespawnDelaySeconds() const;
	float GetNow() const;

	EFRRunState RunState = EFRRunState::Ready;
	float RunStartTime = 0.f;
	float FrozenRunTime = 0.f;
	float PenaltyTime = 0.f;
	float BonusTime = 0.f;
	int32 FallCount = 0;
	int32 BonusCount = 0;
	bool bDebugRun = false;
	bool bRespawnPending = false;
	bool bFallPresentationActive = false;
	float LastFallPenalty = 0.f;
	/** 낙하 연출 동안 주행 시간을 멈춘다. 멈춘 시간의 합을 주행 시간에서 뺀다. */
	bool bRunClockPaused = false;
	float RunClockPausedAt = 0.f;
	float RunClockPausedTotal = 0.f;

	/** 리스폰 대상 옥상. 비어 있으면 출발 옥상을 쓴다. */
	TWeakObjectPtr<AFRRooftopZone> CheckpointZone;
	TWeakObjectPtr<AFRRunnerCharacter> PendingRespawnRunner;
	FTimerHandle RespawnTimer;
	FTimerHandle FallSlowMoTimer;
	FFRRunResult LastResult;

	// ---- 점수 (2026-12-21) ----
	/** 콤보를 끊고 알린다. */
	void EndCombo();

	/** 한 판에 한 번만 점수를 주는 (장애물 또는 자리, 동작) 열쇠. */
	struct FFRScoredKey
	{
		FObjectKey Obstacle;
		FIntVector Cell = FIntVector::ZeroValue;
		uint8 Action = 0;

		bool operator==(const FFRScoredKey& Other) const
		{
			return Obstacle == Other.Obstacle && Cell == Other.Cell && Action == Other.Action;
		}
		friend uint32 GetTypeHash(const FFRScoredKey& Key)
		{
			return HashCombine(HashCombine(GetTypeHash(Key.Obstacle), GetTypeHash(Key.Cell)), Key.Action);
		}
	};
	TSet<FFRScoredKey> ScoredKeys;

	UPROPERTY(Transient)
	TObjectPtr<const UFRScoreSet> ScoreSet;
	bool bScoreSetLoaded = false;
	int32 ActionScore = 0;
	int32 ActionCount = 0;
	/** 이어진 동작 수 (0 = 콤보 첫 동작)와 마지막 동작 시각 (게임 시간), 그때 쓴 배율. */
	int32 ComboChain = 0;
	float LastActionTime = -1.f;
	float LastComboMultiplier = 1.f;
	FTimerHandle ComboTimer;

	/** 옥상 영역과 월드 AABB 캐시. 착지 탐색 시 연속 메모리 AABB로 먼저 걸러 역변환 호출을 최소화한다. */
	struct FFRZoneEntry
	{
		TWeakObjectPtr<AFRRooftopZone> Zone;
		FBox WorldBounds = FBox(ForceInit);
	};

	/** 출발 옥상 캐시. FindStartZone의 반복 탐색을 피한다. */
	TWeakObjectPtr<AFRRooftopZone> StartZone;
	TArray<FFRZoneEntry> Zones;
	TArray<TWeakObjectPtr<AFRTimeBonusPickup>> Pickups;
	/** 보통 하나라 선형 검색한다. */
	TArray<TWeakObjectPtr<AFRGoalBeacon>> GoalBeacons;
};
