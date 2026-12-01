// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "FRBackgroundTypes.generated.h"

/**
 * 배경 건물 한 채의 배치 (PCG 배경 그래프가 읽는 데이터 테이블 행).
 * 레벨 스크립트(Tools/LevelKit)가 필지를 나누고 건물을 골라 행을 채우고,
 * PCG 그래프 PCG_FR_Background가 Load Data Table(Point) -> Spawn Actor로 건물을 세운다.
 */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRBackgroundPlacementRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 건물 액터의 월드 변환 (PCG 포인트 $Transform으로 매핑). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Background")
	FTransform Transform;

	/** 세울 건물 (City Sample 팩의 Packed Level Actor 블루프린트 등). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Background")
	TSoftClassPtr<AActor> BuildingClass;
};
