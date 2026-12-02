// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/FRTypes.h"
#include "FRBuilding.generated.h"

class UChildActorComponent;
class UFRFacadeTrimSet;
class UInstancedStaticMeshComponent;
class UStaticMesh;

/** 옥상 한 면의 난간 설정. */
USTRUCT(BlueprintType)
struct FFRParapetSide
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	bool bEnabled = false;

	/** 난간 높이 (지붕 윗면 기준, cm). 75~125면 허들, 옥상 끝이면 Vault. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (ClampMin = "10"))
	float Height = 100.f;

	/** 난간 두께 (cm). 59 미만이어야 허들·Vault가 나온다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (ClampMin = "10"))
	float Thickness = 20.f;
};

/**
 * 외벽 장식을 붙일 면. 이웃 건물에 가려지는 면, 3구역에서 위층과 같은 면을 공유하는 면은 build_course01.py가 끈다
 * (끄지 않으면 아래층 코니스가 위층 벽 앞에 가로줄로 튀어나온다).
 */
USTRUCT(BlueprintType)
struct FFRTrimFaces
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	bool bPosX = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	bool bNegX = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	bool bPosY = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	bool bNegY = true;
};

/**
 * 코스용 건물 한 채. 크기·지붕 높이·난간·옥상 역할만 정하면 규칙대로 조립한다.
 * - 본체 LevelBlock (바닥 ~ 지붕 -200cm) + 캡 LevelBlock_Traversable (지붕 위 200cm). 세로로 긴 Traversable 블록에서는 샘플 동작이 나오지 않기 때문.
 * - 면마다 선택하는 난간 (LevelBlock_Traversable, 얇은 블록)
 * - 옥상 영역 AFRRooftopZone (리스폰 지점 포함)
 * 각 부품은 자식 액터라서 샘플 Traversal·벽 동작·리스폰이 개별 배치와 똑같이 동작한다.
 * 에디터에서 값을 바꾸면 OnConstruction에서 다시 조립하고, 게임 중에는 아무것도 하지 않는다(Tick 없음).
 * 액터 위치 = 건물 모서리(최소 X·Y)의 거리 바닥 높이.
 */
UCLASS()
class FREERUNNER_API AFRBuilding : public AActor
{
	GENERATED_BODY()

public:
	AFRBuilding();

	virtual void OnConstruction(const FTransform& Transform) override;
	/** 로드 때 자식 액터가 다시 만들어진 뒤 재질을 다시 씌운다. */
	virtual void PostRegisterAllComponents() override;

protected:
	virtual void BeginPlay() override;

public:
	// 레벨에 놓인 건물마다 값을 다르게 줘야 하므로 EditAnywhere를 쓴다 (기본 최소 권한 원칙의 예외).

	/** 바닥 크기 X·Y (cm). 100 단위로 맞춘다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (ClampMin = "300"))
	FVector2D Footprint = FVector2D(2000.f, 1500.f);

	/** 지붕(캡 윗면) 높이 (거리 바닥 기준, cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (ClampMin = "400"))
	float RoofHeight = 2000.f;

	/** 건물 컨셉. 옥상 오브젝트 구성의 기준이 된다 (기획서 3-2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	EFRBuildingConcept Concept = EFRBuildingConcept::Office;

	/** 면마다 난간. PosX = +X 면, NegX = -X 면(액터 위치 쪽). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	FFRParapetSide ParapetPosX;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	FFRParapetSide ParapetNegX;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	FFRParapetSide ParapetPosY;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	FFRParapetSide ParapetNegY;

	/** 옥상 영역을 만들지. 코스 밖 배경 건물은 끈다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	bool bHasRooftopZone = true;

	UPROPERTY(
		EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (EditCondition = "bHasRooftopZone"))
	EFRRooftopRole RooftopRole = EFRRooftopRole::Normal;

	/** 리스폰 지점 (지붕 윗면 기준 X·Y 위치 비율 0~1)과 바라볼 방향(Yaw, 도). */
	UPROPERTY(
		EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (EditCondition = "bHasRooftopZone"))
	FVector2D RespawnPointRatio = FVector2D(0.5f, 0.5f);

	UPROPERTY(
		EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building", meta = (EditCondition = "bHasRooftopZone"))
	float RespawnYaw = 0.f;

	/** 본체·캡·난간의 겉모습 재질 (MI_FR_*, 월드 정렬: 옆면 벽·윗면 지붕). 비어 있으면 샘플 격자 그대로. 충돌·판정은 바뀌지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	TObjectPtr<UMaterialInterface> SurfaceMaterial;

	/** 본체·캡·난간에 쓸 블록 클래스. 샘플 LevelBlock / BP_FRLevelBlockTraversable(샘플 Traversable 블록의 자식, 가장자리 계산 수정). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Building")
	TSoftClassPtr<AActor> BodyBlockClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Building")
	TSoftClassPtr<AActor> TraversableBlockClass;

	/** 외벽 장식(코니스·띠·창턱·인방)을 붙일 면. 충돌 없는 겉모습만이라 동선에는 영향이 없다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Building")
	FFRTrimFaces TrimFaces;

	/** 컨셉별 장식 스타일 표. 비어 있거나 컨셉이 표에 없으면 장식을 만들지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Building")
	TSoftObjectPtr<UFRFacadeTrimSet> TrimSet;

	/** 장식 조각에 쓰는 메시 (엔진 큐브: 한 변 100cm, 원점 가운데). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Building")
	TSoftObjectPtr<UStaticMesh> TrimMesh;

private:
	/** 자식 액터 하나를 클래스·상대 위치·크기(cm)로 맞춘다. Size는 블록 한 칸(100cm) 기준으로 스케일이 된다. */
	void SetupBlock(
		UChildActorComponent* Component, UClass* BlockClass, const FVector& Offset, const FVector& Size) const;
	void SetupParapet(UChildActorComponent* Component, UClass* BlockClass, const FFRParapetSide& Side,
		const FVector& Offset, const FVector& SizeXY) const;
	void SetupRooftopZone() const;
	/** 옥상 영역 액터에 역할·크기·리스폰 지점을 넣는다. */
	void ApplyRooftopZoneSettings(AActor* ZoneActor) const;
	/** 본체·캡·난간에 SurfaceMaterial을 씌운다. */
	void ApplySurfaceMaterial();

	/**
	 * TrimSet의 컨셉 스타일대로 외벽 장식 인스턴스를 다시 만든다 (OnConstruction에서만, 인스턴스는 레벨에 저장된다).
	 * 띠·창턱·인방 위치는 SurfaceMaterial의 창 격자 파라미터(FloorHeight·WindowSpacing 등)를 읽어 재질과 같은 월드 격자로 계산한다.
	 */
	void BuildFacadeTrim();

	/**
	 * 건물별 외벽 재질 인스턴스. 외벽 재질(M_FR_Facade)은 지붕 높이(RoofZ)와 창 배치 씨앗(FacadeSeed)을 받아
	 * 난간·지붕 근처에는 창을 그리지 않고, 건물마다 불 켜진 창이 다르게 나온다. 재질에 그 파라미터가 없으면 그냥 무시된다.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SurfaceMID;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> Cap;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> ParapetPosXBlock;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> ParapetNegXBlock;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> ParapetPosYBlock;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> ParapetNegYBlock;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UChildActorComponent> Zone;

	/** 외벽 장식. 재질이 다른 묶음마다 하나씩: 코니스 / 띠·인방 / 창턱(작아서 그림자 없음). 모두 충돌 없음. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UInstancedStaticMeshComponent> TrimCornice;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UInstancedStaticMeshComponent> TrimBand;

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Building")
	TObjectPtr<UInstancedStaticMeshComponent> TrimSill;
};
