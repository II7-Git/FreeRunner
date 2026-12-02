// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRTimeBonusPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;

/**
 * 점수 오브젝트. 진행 중인 판에서 닿으면 기록에서 BonusSeconds만큼 빼 준다.
 * 한 판에 한 번만 얻을 수 있고, 재시작하면 다시 나타난다.
 */
UCLASS()
class FREERUNNER_API AFRTimeBonusPickup : public AActor
{
	GENERATED_BODY()

public:
	AFRTimeBonusPickup();

	/** 얻었을 때 기록에서 빼는 시간 (초). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0"))
	float BonusSeconds = 3.f;

	bool IsCollected() const { return bCollected; }

	/** 서브시스템이 획득을 확정할 때 호출한다. 숨기고 겹침을 끈다. */
	void MarkCollected();

	/** 재시작할 때 다시 나타나게 한다. */
	void ResetPickup();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void SetActive(bool bActive);

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Run")
	TObjectPtr<USphereComponent> Trigger;

	/** 임시 외형. 아트 단계에서 교체한다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Run")
	TObjectPtr<UStaticMeshComponent> Visual;

	bool bCollected = false;
};
