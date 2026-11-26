// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/FRTypes.h"
#include "FRRecordSubsystem.generated.h"

class UFRRecordSaveGame;

/**
 * 코스별 기록을 로컬 저장 파일에 보관한다. 게임을 시작할 때 불러오고, 기록이 들어올 때마다 저장한다.
 */
UCLASS()
class FREERUNNER_API UFRRecordSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/**
	 * 기록을 추가하고 저장한다.
	 * @return 코스 기록 중 순위 (1부터). 상위 기록에 들지 못하면 0.
	 */
	int32 SubmitRecord(FName CourseId, const FFRRunRecord& Record);

	/** 코스의 기록 목록 (빠른 순). 없으면 빈 배열. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	TArray<FFRRunRecord> GetCourseRecords(FName CourseId) const;

	/** 코스 최고 기록. 기록이 없으면 false. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Run")
	bool GetBestRecord(FName CourseId, FFRRunRecord& OutRecord) const;

private:
	void SaveToDisk();

	UPROPERTY()
	TObjectPtr<UFRRecordSaveGame> SaveData;
};
