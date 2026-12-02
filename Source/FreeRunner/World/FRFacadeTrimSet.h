// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/FRTypes.h"
#include "FRFacadeTrimSet.generated.h"

class UMaterialInterface;

/**
 * 건물 컨셉 하나의 외벽 장식 스타일 (2026-12-02, 아트 사실감 2단계). 치수는 cm.
 * 장식은 충돌 없는 겉모습이라 동선·Traversal에는 영향이 없다. 띠·창턱·인방 위치는 건물 외벽 재질(M_FR_Facade)의
 * 창 격자 파라미터를 읽어 그려진 창과 맞춘다.
 */
USTRUCT(BlueprintType)
struct FFRFacadeTrimStyle
{
	GENERATED_BODY()

	/** 지붕선 코니스 (아래 띠 + 위로 더 튀어나온 크라운). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	bool bCornice = true;

	/** 코니스 전체 높이 (지붕 윗면에서 아래로). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float CorniceHeight = 45.f;

	/** 그중 맨 위 크라운 높이. 크라운은 CorniceProjection만큼, 아래 띠는 그 절반 정도 튀어나온다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float CorniceCrownHeight = 12.f;

	/** 벽에서 튀어나온 거리. 벽 오르기 때 손이 겹쳐 보이므로 크게 하지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float CorniceProjection = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	TSoftObjectPtr<UMaterialInterface> CorniceMaterial;

	/** 1층(창이 시작되는 층) 바로 아래 띠. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	bool bGroundFloorBand = true;

	/** 그 위로 몇 층마다 띠를 둘지 (0이면 없음). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	int32 BandEveryFloors = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float BandHeight = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float BandProjection = 6.f;

	/** 창마다 창턱 (창 아래 돌판). 주거 건물용, 사무·타워의 평평한 창에는 끈다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	bool bSills = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float SillHeight = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float SillProjection = 6.f;

	/** 창 폭보다 양쪽 합쳐 이만큼 넓게. 창턱·인방 공통. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float SillExtraWidth = 10.f;

	/** 창마다 위 인방 (창 위 돌판). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	bool bLintels = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float LintelHeight = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim", meta = (ClampMin = "0"))
	float LintelProjection = 3.f;

	/** 띠·창턱·인방 재질. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	TSoftObjectPtr<UMaterialInterface> TrimMaterial;
};

/** 건물 컨셉별 외벽 장식 스타일 표 (= /Game/FreeRunner/Data/DA_FacadeTrim, 내용은 build_course01.py가 채운다). */
UCLASS()
class FREERUNNER_API UFRFacadeTrimSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** 표에 없는 컨셉은 장식을 만들지 않는다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|FacadeTrim")
	TMap<EFRBuildingConcept, FFRFacadeTrimStyle> Styles;
};
