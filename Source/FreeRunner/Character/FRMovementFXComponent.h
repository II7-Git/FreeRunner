// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Character/FRMovementFeedbackComponent.h"
#include "FRMovementFXComponent.generated.h"

class AFRRunnerCharacter;
class UFRFXSet;
class UNiagaraComponent;
struct FFRFXCue;

/**
 * 파쿠르 동작 이펙트 (2026-12-08, 만화·네온풍, 사용자 승인 설계).
 * 이동 이벤트는 UFRMovementFeedbackComponent가 OnMovementEvent 하나로 알린다 (낙하 연출 중 억제도 거기서 한다).
 * 한 번 터지는 이펙트는 엔진 풀(AutoRelease)로 띄우고, 계속 도는 이펙트(벽 달리기 리본·슬라이딩 불꽃)는
 * 처음 쓸 때 컴포넌트를 한 번 만들어 켜고 끄기만 한다. Tick하지 않는다.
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

	/** 이벤트별 마지막으로 띄운 월드 시각 (이벤트 수가 작아 고정 배열). */
	double LastSpawnTime[static_cast<int32>(EFRMovementEvent::Count)] = {};
};
