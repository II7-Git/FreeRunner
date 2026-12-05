// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRElevator.generated.h"

class UAudioComponent;
class UBoxComponent;
class UFRSoundSet;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMeshComponent;
struct FFRSoundCue;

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

	// ---- 겉모습 (충돌 없음, 판정은 발판·겹침 상자 그대로) ----

	/** 발판 재질 (금속 격자). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	TObjectPtr<UMaterialInterface> PlatformMaterial;

	/** 발판 위 철골 틀(모서리 기둥 + 윗테) 재질. 멀리서도 엘리베이터로 보이게 눈에 띄는 색을 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	TObjectPtr<UMaterialInterface> FrameMaterial;

	/** 버튼 받침판 재질. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	TObjectPtr<UMaterialInterface> ButtonBaseMaterial;

	/** 버튼 재질. Color·Intensity 파라미터로 상태를 보여 준다 (버튼마다 MID). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	TObjectPtr<UMaterialInterface> ButtonMaterial;

	/** 철골 틀 높이 (cm, 발판 윗면 기준). 캐릭터 머리 위로 지나가게 둔다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual", meta = (ClampMin = "100"))
	float FrameHeight = 260.f;

	/** 철골 기둥·윗테 굵기 (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual", meta = (ClampMin = "1"))
	float FrameThickness = 12.f;

	/** 누를 수 있는 버튼 색·밝기. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	FLinearColor ButtonReadyColor = FLinearColor(0.1f, 1.f, 0.2f);

	/** 출발 대기·이동 중 버튼 색. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	FLinearColor ButtonBusyColor = FLinearColor(1.f, 0.45f, 0.05f);

	/** 지금은 누를 수 없는 버튼 색 (엘리베이터가 이미 이쪽에 있음). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual")
	FLinearColor ButtonIdleColor = FLinearColor(0.25f, 0.25f, 0.25f);

	/** 누를 수 있는 / 대기·이동 중 / 누를 수 없는 버튼의 발광 세기. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual", meta = (ClampMin = "0"))
	float ButtonReadyIntensity = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual", meta = (ClampMin = "0"))
	float ButtonBusyIntensity = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Visual", meta = (ClampMin = "0"))
	float ButtonIdleIntensity = 0.f;

	/** 버튼·모터·도착 효과음 목록 (ElevatorButton·ElevatorMotorLoop·ElevatorArrive). 비어 있으면 소리 없음. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Elevator|Sound")
	TSoftObjectPtr<UFRSoundSet> SoundSet;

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

	/** 모터 소리: 움직이는 동안만 켜고, 소리가 끝나면 다시 튼다 (반복 설정 없는 소리도 쓰려고). */
	void StartMotorSound();
	void StopMotorSound();
	UFUNCTION()
	void HandleMotorSoundFinished();
	void PlaySoundAt(const FFRSoundCue& Cue, const USceneComponent* At) const;
	bool IsMoving() const { return State == EFRElevatorState::MovingUp || State == EFRElevatorState::MovingDown; }
	void SetState(EFRElevatorState NewState);
	/** 지금 누를 수 있는 버튼만 올라와 보이게 하고, 상태에 따라 버튼 색을 바꾼다. */
	void UpdateButtonVisuals();
	/** 철골 틀·버튼 받침판 인스턴스를 크기에 맞춰 다시 놓고 재질을 씌운다. */
	void BuildVisuals();
	/** 버튼마다 동적 재질을 만들어 씌운다 (이미 있으면 그대로). */
	void EnsureButtonMaterials();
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

	/** 발판과 함께 움직이는 철골 틀 (기둥 4 + 윗테 4). */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UInstancedStaticMeshComponent> CarriageFrame;

	/** 가운데 버튼 받침판 (발판과 함께 움직임). */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UInstancedStaticMeshComponent> CarriageButtonBase;

	/** 정류장 호출 버튼 받침판 2개. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Elevator")
	TObjectPtr<UInstancedStaticMeshComponent> CallButtonBases;

	/** 버튼별 동적 재질 (가운데·아래 호출·위 호출). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlatformButtonMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BottomCallButtonMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TopCallButtonMID;

	UPROPERTY(Transient)
	TObjectPtr<UFRSoundSet> Sounds;

	/** 처음 움직일 때 만든다 (맵의 엘리베이터 대부분은 타지 않으므로). */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MotorAudio;

	EFRElevatorState State = EFRElevatorState::AtBottom;
	/** 가운데 버튼을 밟고 출발을 기다리는 중 (다시 밟아도 무시). */
	bool bDeparting = false;
	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTo = FVector::ZeroVector;
	float MoveDuration = 0.f;
	float MoveElapsed = 0.f;
	FTimerHandle DepartTimer;
};
