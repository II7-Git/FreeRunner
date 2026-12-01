// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRGoalBeacon.generated.h"

class UMaterialInterface;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * 목표 지점 표시용 빛 기둥. 헬기장 위에서 하늘로 솟아 출발 옥상에서도 방향을 잡을 수 있게 한다 (기획서 1장 목표 시인성).
 * 충돌·그림자 없이 보이기만 하며 Tick하지 않는다. 액터 위치 = 기둥 밑동 가운데.
 */
UCLASS()
class FREERUNNER_API AFRGoalBeacon : public AActor
{
	GENERATED_BODY()

public:
	AFRGoalBeacon();

	virtual void OnConstruction(const FTransform& Transform) override;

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

private:
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Beacon")
	TObjectPtr<UPointLightComponent> Light;
};
