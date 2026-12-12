// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "FRMovementFXComponent.generated.h"

class AFRRunnerCharacter;
class UFRFXSet;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
struct FFRFXCue;

/**
 * 파쿠르 동작 이펙트 (2026-12-08, 만화·네온풍, 사용자 승인 설계).
 * 이동 이벤트는 UFRMovementFeedbackComponent가 OnMovementEvent 하나로 알린다 (낙하 연출 중 억제도 거기서 한다).
 * 한 번 터지는 이펙트는 엔진 풀(AutoRelease)로 띄우고, 계속 도는 이펙트(벽 달리기 리본·슬라이딩 불꽃)는
 * 처음 쓸 때 컴포넌트를 한 번 만들어 켜고 끄기만 한다. Tick하지 않는다.
 * 큰 동작은 "만화 컷"도 건다 (2026-12-13, 사용자 승인 A안): 화면이 잠깐 인쇄 만화로 바뀌고(후처리), 히트스톱(전체 시간
 * 배율), 시야각 펀치. 화면·펀치 상태는 카메라 수정자가 카메라 갱신마다 UpdateComicCut으로 실제 시간 기준 갱신한다.
 */
UCLASS(ClassGroup = (FreeRunner), meta = (BlueprintSpawnableComponent))
class FREERUNNER_API UFRMovementFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFRMovementFXComponent();

	/** 이펙트 목록. 비어 있으면 이펙트를 띄우지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|FX")
	TSoftObjectPtr<UFRFXSet> FXSet;

	/** 벽 달리기 리본·슬라이딩 불꽃을 붙일 발 본 (캐릭터 메시). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|FX")
	FName FootBoneLeft = TEXT("foot_l");

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|FX")
	FName FootBoneRight = TEXT("foot_r");

	/** 같은 이벤트 이펙트를 이 시간(초) 안에 다시 띄우지 않는다 (연타·한 프레임 중복 방지). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|FX", meta = (ClampMin = "0"))
	float RepeatCooldown = 0.1f;

	/** 만화 컷·시야각 펀치를 실제 시간으로 갱신한다. 카메라 수정자가 카메라 갱신마다 부른다. */
	void UpdateComicCut();

	/** 만화 컷 후처리 머티리얼과 지금 세기 (0이면 그리지 않는다). */
	UMaterialInstanceDynamic* GetComicCutMaterial() const { return ComicCutMID; }
	float GetComicCutAlpha() const { return CurrentComicAlpha; }
	/** 지금 시야각 펀치 (도, 양수 = 좁힘). */
	float GetFOVPunch() const { return CurrentFOVPunch; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleMovementEvent(EFRMovementEvent Event, const FFRMovementEventContext& Context);
	/** 쿨다운을 지나면 이벤트 위치에 한 번 터지는 이펙트를 띄운다. */
	void SpawnBurstOnce(EFRMovementEvent Event, const FFRFXCue& Cue, const FFRMovementEventContext& Context);
	/** 한 번 터지는 이펙트를 Location에 Normal(+Z)을 향하게 띄운다. */
	void SpawnBurst(const FFRFXCue& Cue, const FVector& Location, const FVector& Normal, float ScaleMultiplier);
	/** 계속 도는 이펙트를 켜거나 끈다. 컴포넌트는 처음 켤 때 만든다. */
	void SetLoopActive(TObjectPtr<UNiagaraComponent>& Slot, const FFRFXCue& Cue, FName Bone, bool bActive);
	/** 계속 도는 이펙트를 모두 끈다 (리스폰·낙하·종료). */
	void StopLoops(bool bImmediate);
	bool PassCooldown(EFRMovementEvent Event);
	/** 이펙트 항목에 만화 컷·히트스톱·펀치가 있으면 건다. 진행 중이면 더 센 쪽으로 다시 시작한다. */
	void StartComicCut(const FFRFXCue& Cue);
	void StartHitStop(float RealSeconds);
	/** 히트스톱을 푼다. 그 사이 다른 곳(낙하 슬로우 등)이 시간 배율을 바꿨으면 건드리지 않는다. */
	void EndHitStop();
	/** 리스폰·낙하·종료: 만화 컷·펀치·히트스톱을 즉시 끈다. */
	void CancelComicCut();

	TWeakObjectPtr<AFRRunnerCharacter> Runner;
	TWeakObjectPtr<UFRMovementFeedbackComponent> BoundFeedback;
	FDelegateHandle MovementEventHandle;

	UPROPERTY(Transient)
	TObjectPtr<UFRFXSet> Effects;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WallRunTrailLeft;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WallRunTrailRight;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SlideSparks;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ComicCutMID;

	FTimerHandle HitStopTimer;
	/** 히트스톱이 건 시간 배율 (0 = 걸려 있지 않음). */
	float AppliedHitStopDilation = 0.f;
	/** 만화 컷·펀치 시작 실제 시각 (음수 = 없음)과 세기·색. */
	double ComicStartTime = -1.0;
	float ComicStrength = 0.f;
	FLinearColor ComicTint = FLinearColor::White;
	/** 연속 만화 컷: 마지막 컷 실제 시각과 연속 번호 (0 = 첫 컷). */
	double LastComicEventTime = -1000.0;
	int32 ComicChainIndex = 0;
	double PunchStartTime = -1.0;
	float PunchAmount = 0.f;
	float CurrentComicAlpha = 0.f;
	float CurrentFOVPunch = 0.f;

	/** 이벤트별 마지막으로 띄운 월드 시각 (이벤트 수가 작아 고정 배열). */
	double LastSpawnTime[static_cast<int32>(EFRMovementEvent::Count)] = {};
};
