// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/FRTypes.h"
#include "FRRooftopProp.generated.h"

class UChildActorComponent;
class UFRPropVisualSet;
class UInstancedStaticMeshComponent;

/**
 * 옥상 오브젝트 한 개. 종류(PropType)를 고르면 기획서 3-3 치수대로 블록 조각을 자식 액터로 조립한다.
 * - 샘플 동작(허들·맨틀·Vault·잡기)이 나와야 하는 조각은 LevelBlock_Traversable, 받침·다리 같은 조각은 일반 LevelBlock.
 * - 벽 동작(벽 오르기·벽 달리기)이 나오면 안 되는 조각에는 NoWallRun 태그를 붙인다.
 * - SizeOverride로 놓은 오브젝트마다 전체 크기를 바꿀 수 있다(축마다 0이면 기본값). Custom은 박스 하나를 직접 정한다.
 * 에디터에서 값을 바꾸면 OnConstruction에서 다시 조립하고, 게임 중에는 아무것도 하지 않는다(Tick 없음).
 * 액터 위치 = 오브젝트 모서리(최소 X·Y)의 지붕 높이. X = 길이 방향.
 */
UCLASS()
class FREERUNNER_API AFRRooftopProp : public AActor
{
	GENERATED_BODY()

public:
	AFRRooftopProp();

	virtual void OnConstruction(const FTransform& Transform) override;
	/** 로드 때 자식 액터가 다시 만들어진 뒤 재질을 다시 씌운다. */
	virtual void PostRegisterAllComponents() override;

	// 레벨에 놓인 오브젝트마다 값을 다르게 줘야 하므로 EditAnywhere를 쓴다 (기본 최소 권한 원칙의 예외).

	/** 오브젝트 종류. 종류마다 동작이 확실히 나오는 기본 치수가 있다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop")
	EFRRooftopPropType PropType = EFRRooftopPropType::ACUnit;

	/** 전체 크기 X·Y·Z (cm). 축마다 0이면 그 종류의 기본값. 조각 위치·크기가 비율대로 늘어난다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop",
		meta = (EditCondition = "PropType != EFRRooftopPropType::Custom", EditConditionHides))
	FVector SizeOverride = FVector::ZeroVector;

	/** Custom 박스 크기 (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop",
		meta = (EditCondition = "PropType == EFRRooftopPropType::Custom", EditConditionHides))
	FVector CustomSize = FVector(200.f, 200.f, 100.f);

	/** Custom 박스에서 샘플 동작(허들·맨틀·잡기)이 나오게 할지. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop",
		meta = (EditCondition = "PropType == EFRRooftopPropType::Custom", EditConditionHides))
	bool bCustomTraversable = true;

	/** Custom 박스에서 벽 동작(벽 오르기·벽 달리기)을 허용할지. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop",
		meta = (EditCondition = "PropType == EFRRooftopPropType::Custom", EditConditionHides))
	bool bCustomAllowWallAction = true;

	/** 조각에 쓸 블록 클래스. 샘플 LevelBlock / BP_FRLevelBlockTraversable(샘플 Traversable 블록의 자식, 가장자리 계산 수정). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Prop")
	TSoftClassPtr<AActor> SolidBlockClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Prop")
	TSoftClassPtr<AActor> TraversableBlockClass;

	/** 모든 조각의 겉모습 재질 (MI_FR_*, 월드 정렬). 비어 있으면 샘플 격자 그대로. 충돌·판정은 바뀌지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop")
	TObjectPtr<UMaterialInterface> SurfaceMaterial;

	/**
	 * 겉모습 메시 키 (VisualSet의 Entries). 비어 있으면 PropType 이름(예: ACUnit)을 쓴다.
	 * 맞는 항목이 있으면 메시를 상자 자리에 맞춰 보이고 블록 조각은 숨긴다(충돌·판정은 블록 그대로). "Off"면 메시를 쓰지 않는다.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Prop")
	FName VisualKey;

	/** 겉모습 메시 표. 비어 있으면 재질만 입힌 상자로 둔다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Prop")
	TSoftObjectPtr<UFRPropVisualSet> VisualSet;

	/** 지금 종류·크기로 계산한 전체 크기 (cm). */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Prop")
	FVector GetPropSize() const;

protected:
	/** 자식 액터는 로드·PIE 때 다시 만들어져 에디터에서 붙인 태그가 사라지므로, 게임 시작 때 조각 태그를 다시 붙인다. */
	virtual void BeginPlay() override;

private:
	/** 조각마다 벽 동작 금지 태그를 맞춘다. */
	void ApplyPartTags() const;
	/** 모든 조각에 SurfaceMaterial을 씌우고, 겉모습 메시가 있으면 조각을 숨긴다. */
	void ApplySurfaceMaterial() const;
	/** VisualSet에서 키에 맞는 후보를 골라 겉모습 메시를 배치한다. @return 메시를 하나라도 놓았으면 true */
	bool BuildVisual(const FVector& PropSize);
	/** 지금 쓸 겉모습 키 (VisualKey, 비면 PropType 이름). */
	FName GetEffectiveVisualKey() const;

	/** 겉모습 메시가 놓여 있는지 (인스턴스 수로 판단: 인스턴스는 레벨에 저장되므로 로드 뒤에도 맞다). */
	bool HasVisual() const;

	/** 겉모습 메시 자리. 조각마다 하나, 반복 배치는 인스턴스로. 충돌 없음. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Prop")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> VisualMeshes;
	/** 경사로: 첫 조각 하나를 수평 거리·높이에 맞게 기울인 판자로 만든다. */
	void SetupRamp(UClass* BlockClass, const FVector& Size);

	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Prop")
	TObjectPtr<USceneComponent> Root;

	/** 조각 자리. 종류마다 앞에서부터 쓰고 남는 자리는 비운다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Prop")
	TArray<TObjectPtr<UChildActorComponent>> Parts;
};
