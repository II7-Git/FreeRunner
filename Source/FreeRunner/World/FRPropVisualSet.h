// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FRPropVisualSet.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** 메시를 대상 상자에 맞추는 방식. */
UENUM(BlueprintType)
enum class EFRPropVisualFit : uint8
{
	/** 상자 크기에 축마다 늘리거나 줄인다. */
	Stretch		UMETA(DisplayName = "Stretch"),
	/** 비율을 유지한 채 상자 안에 들어가는 가장 큰 크기 (바닥에 놓고 수평 가운데). */
	Uniform		UMETA(DisplayName = "Uniform"),
};

/** 겉모습 한 조각: 메시 하나를 오브젝트 상자의 일부 영역에 맞춰 놓는다. */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRPropVisualPiece
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** 놓을 영역: 오브젝트 전체 크기에 대한 비율 (0~1). 기본은 상자 전체. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	FVector BoxMin = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	FVector BoxMax = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	EFRPropVisualFit Fit = EFRPropVisualFit::Stretch;

	/** 켜면 메시를 X(길이) 방향으로 반복해 영역을 채운다 (합판 가벽처럼 긴 오브젝트). 개수는 메시 길이에 맞춰 반올림. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	bool bTileAlongX = false;

	/** 메시를 맞추기 전에 돌릴 회전 (메시 방향이 오브젝트 X와 다를 때, 보통 Yaw 90). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	FRotator Rotation = FRotator::ZeroRotator;

	/** 비어 있지 않으면 이 재질을 모든 슬롯에 씌운다 (엔진 기본 원기둥 등). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	TSoftObjectPtr<UMaterialInterface> MaterialOverride;
};

/** 같은 키 안의 겉모습 후보 하나 (조각 여러 개로 이뤄질 수 있다). */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRPropVisualVariant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	TArray<FFRPropVisualPiece> Pieces;
};

/** 한 키의 후보 목록. 오브젝트마다 이름 해시로 하나를 고른다. */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRPropVisualEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	TArray<FFRPropVisualVariant> Variants;
};

/**
 * 옥상 오브젝트 겉모습 표 (2026-12-02, 아트 분위기 2단계: 소품 메시).
 * 키(AFRRooftopProp::VisualKey, 비면 PropType 이름) → 메시 후보. 충돌·파쿠르 판정은 오브젝트의 상자 조각이 그대로 맡고,
 * 메시는 보이기만 한다. 맞는 키가 없으면 재질만 입힌 상자로 남는다.
 */
UCLASS(BlueprintType)
class FREERUNNER_API UFRPropVisualSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|PropVisual")
	TMap<FName, FFRPropVisualEntry> Entries;
};
