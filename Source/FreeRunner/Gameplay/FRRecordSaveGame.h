// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/FRTypes.h"
#include "FRRecordSaveGame.generated.h"

/** 코스 하나의 기록 목록. 최종 기록이 빠른 순으로 정렬해 둔다. */
USTRUCT(BlueprintType)
struct FFRCourseRecords
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "FreeRunner|Run")
	TArray<FFRRunRecord> Runs;
};

/** 로컬 기록 저장 파일. 코스(레벨 이름)마다 상위 기록을 보관한다. */
UCLASS()
class FREERUNNER_API UFRRecordSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	TMap<FName, FFRCourseRecords> Courses;
};
