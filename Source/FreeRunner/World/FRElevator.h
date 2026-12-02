// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRElevator.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

/** 엘리베이터 상태. 정류장은 아래·위 두 곳이다. */
UENUM(BlueprintType)
enum class EFRElevatorState : uint8
{
	AtBottom UMETA(DisplayName = "At Bottom"),
	MovingUp UMETA(DisplayName = "Moving Up"),
	AtTop UMETA(DisplayName = "At Top"),
	MovingDown UMETA(DisplayName = "Moving Down"),
};

DECLARE_MULTICAST_DELEGATE_OneParam(FFROnElevatorStateChangedSignature, EFRElevatorState);

/**
 * 구역 사이 큰 높이 차를 오르내리는 엘리베이터 (공사용 호이스트, 창문 청소 곤돌라 등).
 * - 발판 가운데 버튼을 밟으면 DepartDelay 뒤 반대 정류장으로 간다.
 * - 정류장마다(엘리베이터 밖 바닥) 호출 버튼이 있어, 엘리베이터가 반대쪽에 있을 때 밟으면 이쪽으로 온다.
 * 발판은 움직이는 메시라 캐릭터는 엔진의 "밟은 바닥 따라가기"로 함께 움직인다. 이동하는 동안에만 Tick한다.
 * 액터 위치 = 아래 정류장의 발판 윗면 가운데. 위 정류장·호출 버튼 위치는 에디터 손잡이(MakeEditWidget)로 맞춘다.
 */
UCLASS()
class FREERUNNER_API AFRElevator : public AActor
{
	GENERATED_BODY()

public:
	AFRElevator();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** 지정한 정류장으로 보낸다. 이미 그 정류장이거나 이동·출발 대기 중이면 아무것도 하지 않는다. @return 출발했으면 true */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Elevator")
	bool RequestMoveTo(bool bToTop);

	UFUNCTION(BlueprintPure, Category = "FreeRunner|Elevator")
	EFRElevatorState GetState() const { return State; }

	/** 상태가 바뀔 때 (소리·UI 연결용). */
	FFROnElevatorStateChangedSignature OnStateChanged;

	// 레벨에 놓인 엘리베이터마다 높이·버튼 위치를 다르게 줘야 하므로 EditAnywhere를 쓴다 (기본 최소 권한 원칙의 예외).

	/** 위 정류장 (아래 정류장 기준, cm). 발판 윗면이 이 높이의 지붕과 맞도록 둔다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (MakeEditWidget = true))
	FVector TopStopOffset = FVector(0.f, 0.f, 1500.f);

	/** 아래 정류장 호출 버튼 위치 (액터 기준, cm). 엘리베이터 밖 바닥에 둔다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (MakeEditWidget = true))
	FVector BottomCallButtonOffset = FVector(-350.f, 0.f, 0.f);

	/** 위 정류장 호출 버튼 위치 (액터 기준, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (MakeEditWidget = true))
	FVector TopCallButtonOffset = FVector(350.f, 0.f, 1500.f);

	/** 발판 크기 X·Y (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (ClampMin = "100"))
	FVector2D PlatformSize = FVector2D(400.f, 400.f);

	/** 이동 속도 (cm/s, 평균). 처음과 끝은 부드럽게 가속·감속한다. 15m에 약 5초. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (ClampMin = "10"))
	float TravelSpeed = 300.f;

	/** 가운데 버튼을 밟은 뒤 출발까지 (초). 막 올라선 순간 흔들리지 않게 한다. 호출 버튼은 바로 출발한다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (ClampMin = "0"))
	float DepartDelay = 0.5f;

	/** 버튼 한 변 (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator", meta = (ClampMin = "20"))
	float ButtonSize = 80.f;

	/** 시작할 때 위 정류장에 있을지. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Elevator")
	bool bStartAtTop = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandlePlatformButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleBottomCallButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleTopCallButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** 우리 플레이어 캐릭터인지 (다른 액터는 버튼을 누르지 않는다). */
	static bool IsRunner(const AActor* Actor);
	void Depart();
	void SetState(EFRElevatorState NewState);
	/** 지금 누를 수 있는 버튼만 올라와 보이게 한다. */
	void UpdateButtonVisuals();
	bool IsIdle() const
	{
		return (State == EFRElevatorState::AtBottom || State == EFRElevatorState::AtTop) && !bDeparting;
	}

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<USceneComponent> Root;

	/** 발판과 가운데 버튼을 함께 옮기는 부모. 이동은 이 컴포넌트 위치만 바꾼다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<USceneComponent> Carriage;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UStaticMeshComponent> Platform;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UStaticMeshComponent> PlatformButton;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UBoxComponent> PlatformButtonTrigger;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UStaticMeshComponent> BottomCallButton;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UBoxComponent> BottomCallTrigger;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UStaticMeshComponent> TopCallButton;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UBoxComponent> TopCallTrigger;

	EFRElevatorState State = EFRElevatorState::AtBottom;
	/** 가운데 버튼을 밟고 출발을 기다리는 중 (다시 밟아도 무시). */
	bool bDeparting = false;
	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTo = FVector::ZeroVector;
	float MoveDuration = 0.f;
	float MoveElapsed = 0.f;
	FTimerHandle DepartTimer;
};
