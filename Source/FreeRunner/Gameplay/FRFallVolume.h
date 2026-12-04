// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRFallVolume.generated.h"

class UBoxComponent;

/**
 * 낙하 판정 영역. 거리 높이(옥상 아래)에 넓게 깔아 두면, 플레이어가 닿는 순간 낙하로 처리해
 * 마지막 옥상 리스폰 지점으로 돌려보낸다. 월드 KillZ는 따로 안전망으로 동작한다.
 */
UCLASS()
class FREERUNNER_API AFRFallVolume : public AActor
{
	GENERATED_BODY()

public:
	AFRFallVolume();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Run")
	TObjectPtr<UBoxComponent> Volume;
};
