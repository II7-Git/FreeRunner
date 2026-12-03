// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/FRTypes.h"
#include "FRRooftopZone.generated.h"

class UArrowComponent;
class UBoxComponent;

/**
 * 옥상 하나를 덮는 영역. 플레이어가 이 영역 안에서 땅에 서면 그 옥상이 리스폰 지점이 된다.
 * 역할이 Start면 영역을 벗어날 때 타이머가 시작되고, Goal이면 그 안에 섰을 때 판이 끝난다.
 * 시작할 때 UFRRunSubsystem에 스스로 등록한다.
 */
UCLASS()
class FREERUNNER_API AFRRooftopZone : public AActor
{
	GENERATED_BODY()

public:
	AFRRooftopZone();

	/** 옥상 역할 (일반 / 출발 / 도착). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "FreeRunner|Run")
	EFRRooftopRole RooftopRole = EFRRooftopRole::Normal;

	/** 월드 위치가 이 영역 안에 있는지. 박스 회전·스케일을 반영한다. */
	bool ContainsLocation(const FVector& WorldLocation) const;

	/** 리스폰할 때 캐릭터 발이 놓일 위치와 바라볼 방향. */
	FTransform GetRespawnTransform() const;

	/**
	 * 캐릭터가 끼지 않는 리스폰 위치 (발 위치 + 바라볼 방향).
	 * 리스폰 지점부터 보고, 막혀 있으면 둘레를 고리 모양으로 넓혀 가며 영역 안에서 찾는다.
	 * 후보는 지붕 높이의 걸을 수 있는 바닥이 있고(오브젝트 위·틈 제외) 캡슐이 아무것도 겹치지 않아야 한다.
	 * 리스폰할 때만 부른다 (트레이스 수십 번). 찾지 못하면 리스폰 지점을 그대로 돌려준다.
	 * @param CapsuleRadius 캐릭터 캡슐 반지름
	 * @param CapsuleHalfHeight 캐릭터 캡슐 반 높이
	 * @param IgnoreActor 검사에서 뺄 액터 (리스폰할 캐릭터 자신)
	 */
	FTransform FindSafeRespawnTransform(float CapsuleRadius, float CapsuleHalfHeight, const AActor* IgnoreActor) const;

	UBoxComponent* GetArea() const { return Area; }

	/**
	 * 영역 크기와 리스폰 지점을 코드로 맞춘다 (AFRBuilding이 지붕 크기에 맞춰 부른다).
	 * @param HalfExtent 영역 반 크기 (스케일 없이)
	 * @param RespawnLocal 영역 중심 기준 리스폰 지점 위치
	 * @param RespawnYaw 리스폰할 때 바라볼 방향 (영역 기준, 도)
	 */
	void ConfigureArea(const FVector& HalfExtent, const FVector& RespawnLocal, float RespawnYaw);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleAreaEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** 옥상 위 공간. 바닥 면이 옥상 높이에 오도록 놓는다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Run")
	TObjectPtr<UBoxComponent> Area;

	/** 리스폰 지점과 방향. 레벨에서 위치를 옮겨 안전한 곳에 둔다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Run")
	TObjectPtr<UArrowComponent> RespawnPoint;
};
