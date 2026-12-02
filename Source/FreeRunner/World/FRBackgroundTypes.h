// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "FRBackgroundTypes.generated.h"

class UStaticMesh;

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

/**
 * 거리·공원 꾸밈 하나의 배치 (가로수, 공원 나무, 가로등, 벤치, 노면 표시). PCG 그래프 PCG_FR_StreetDress가 읽는 데이터 테이블 행.
 * 레벨 스크립트(Tools/LevelKit, street_dress_rows)가 코스 지형을 보고 행을 채우고, 그래프는 Load Data Table(Point) ->
 * Static Mesh Spawner(메시는 Mesh 속성, 그림자·컬링은 아래 두 값을 인스턴스 설명자에 덮어씀)로 인스턴스를 만든다.
 * 액터를 만들지 않아 메시·설정 조합마다 인스턴스 묶음 하나다. 모두 충돌 없는 겉모습이다: 거리는 낙하 영역이라 밟는 일이 없다.
 */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRStreetDressRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 인스턴스의 월드 변환 (PCG 포인트 $Transform으로 매핑). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|StreetDress")
	FTransform Transform;

	/** 놓을 메시. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|StreetDress")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** 그림자를 드리울지. 나무·가로등만 켜고, 벤치·노면 표시처럼 작은 것은 꺼서 그림자 비용을 아낀다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|StreetDress")
	bool bCastShadow = true;

	/** 이 거리(cm)보다 멀면 그리지 않는다. 0이면 끝까지 그린다. 옥상에서 내려다볼 때 작은 소품은 멀리서 보이지 않으므로 줄인다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|StreetDress", meta = (ClampMin = "0"))
	int32 EndCullDistance = 0;
};
