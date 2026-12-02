// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRRecordSubsystem.h"
#include "Gameplay/FRRecordSaveGame.h"
#include "Core/FRLogChannels.h"
#include "Kismet/GameplayStatics.h"

namespace FRRecords
{
	const TCHAR* SlotName = TEXT("FreeRunnerRecords");
	constexpr int32 UserIndex = 0;
	constexpr int32 MaxRunsPerCourse = 10;
}

void UFRRecordSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(FRRecords::SlotName, FRRecords::UserIndex))
	{
		SaveData =
			Cast<UFRRecordSaveGame>(UGameplayStatics::LoadGameFromSlot(FRRecords::SlotName, FRRecords::UserIndex));
		if (!SaveData)
		{
			UE_LOG(LogFRGameplay, Warning, TEXT("기록 파일을 읽지 못해 새로 만듭니다."));
		}
	}
	if (!SaveData)
	{
		SaveData = Cast<UFRRecordSaveGame>(UGameplayStatics::CreateSaveGameObject(UFRRecordSaveGame::StaticClass()));
	}
}

int32 UFRRecordSubsystem::SubmitRecord(FName CourseId, const FFRRunRecord& Record)
{
	if (!SaveData)
	{
		return 0;
	}

	TArray<FFRRunRecord>& Runs = SaveData->Courses.FindOrAdd(CourseId).Runs;
	int32 InsertIndex = Runs.Num();
	for (int32 Index = 0; Index < Runs.Num(); ++Index)
	{
		if (Record.TotalTime < Runs[Index].TotalTime)
		{
			InsertIndex = Index;
			break;
		}
	}

	if (InsertIndex >= FRRecords::MaxRunsPerCourse)
	{
		return 0;
	}

	Runs.Insert(Record, InsertIndex);
	if (Runs.Num() > FRRecords::MaxRunsPerCourse)
	{
		Runs.SetNum(FRRecords::MaxRunsPerCourse);
	}
	SaveToDisk();
	return InsertIndex + 1;
}

TArray<FFRRunRecord> UFRRecordSubsystem::GetCourseRecords(FName CourseId) const
{
	if (SaveData)
	{
		if (const FFRCourseRecords* Course = SaveData->Courses.Find(CourseId))
		{
			return Course->Runs;
		}
	}
	return {};
}

bool UFRRecordSubsystem::GetBestRecord(FName CourseId, FFRRunRecord& OutRecord) const
{
	if (SaveData)
	{
		if (const FFRCourseRecords* Course = SaveData->Courses.Find(CourseId))
		{
			if (Course->Runs.Num() > 0)
			{
				OutRecord = Course->Runs[0];
				return true;
			}
		}
	}
	return false;
}

void UFRRecordSubsystem::SaveToDisk()
{
	if (!UGameplayStatics::SaveGameToSlot(SaveData, FRRecords::SlotName, FRRecords::UserIndex))
	{
		UE_LOG(LogFRGameplay, Warning, TEXT("기록 저장에 실패했습니다."));
	}
}
