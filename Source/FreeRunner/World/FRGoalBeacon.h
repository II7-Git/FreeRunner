// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRGoalBeacon.generated.h"

class UCapsuleComponent;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * 목표 지점 표시용 빛 기둥. 헬기장 위에서 하늘로 솟아 출발 옥상에서도 방향을 잡을 수 있게 한다 (기획서 1장 목표 시인성).
 * 그림자 없이 Tick하지 않는다. 액터 위치 = 기둥 밑동 가운데.
 * 기둥 밑동의 도착 판정(GoalTrigger, 기둥과 같은 반지름)에 캐릭터가 닿으면 도착한다 (2026-12-07).
 * 맵에 기둥이 하나라도 있으면 Goal 옥상에 내려서는 것만으로는 도착하지 않는다 (UFRRunSubsystem).
 */
UCLASS()
class FREERUNNER_API AFRGoalBeacon : public AActor
{
	GENERATED_BODY()

public:
	AFRGoalBeacon();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** 도착 연출: 기둥과 라이트를 Duration초에 걸쳐 끈다 (클로즈업 카메라가 기둥 안에 들어가므로). 끄는 동안만 Tick한다. */
	void FadeOutBeam(float Duration);

	/** 기둥을 다시 켠다 (재시작). */
	void ResetBeam();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	// 레벨에 놓인 기둥마다 높이·색을 맞추므로 EditAnywhere를 쓴다 (기본 최소 권한 원칙의 예외).

	/** 기둥 높이 (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon", meta = (ClampMin = "100"))
	float BeamHeight = 30000.f;

	/** 기둥 반지름 (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon", meta = (ClampMin = "10"))
	float BeamRadius = 150.f;

	/** 빛 색. 기둥 머티리얼의 Color 파라미터와 포인트 라이트에 함께 쓴다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon")
	FLinearColor BeamColor = FLinearColor(1.f, 0.55f, 0.1f);

	/** 기둥 밝기 (머티리얼 Intensity 파라미터). 안개 너머에서도 보이도록 높게 둔다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon", meta = (ClampMin = "0"))
	float BeamIntensity = 20.f;

	/** 기둥 머티리얼. Color(벡터)·Intensity(스칼라) 파라미터를 가진 발광 머티리얼. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon")
	TObjectPtr<UMaterialInterface> BeamMaterial;

	/** 밑동 포인트 라이트 밝기 (cd)와 범위 (cm). 헬기장 주변을 물들인다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon", meta = (ClampMin = "0"))
	float LightIntensity = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon", meta = (ClampMin = "0"))
	float LightRadius = 4000.f;

	/**
	 * 도착 판정 높이 (cm). 밑동부터 이 높이까지 기둥 반지름 안에 캐릭터 캡슐이 닿으면 도착이다.
	 * 헬기장 위에서 점프 중에 닿아도 인정하도록 키보다 넉넉히 둔다.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Beacon", meta = (ClampMin = "100"))
	float GoalTriggerHeight = 400.f;

private:
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<UPointLightComponent> Light;

	/** 도착 판정. Pawn과만 겹치고 막지 않는다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<UCapsuleComponent> GoalTrigger;

	/** 밝기 비율 (1 = 원래, 0 = 꺼짐)을 기둥 머티리얼과 라이트에 넣는다. */
	void ApplyBeamFade(float Alpha);

	float FadeDuration = 0.f;
	float FadeElapsed = 0.f;

	UFUNCTION()
	void HandleGoalTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
