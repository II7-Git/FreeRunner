// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRRecordSubsystem.h"
#include "Gameplay/FRRecordSaveGame.h"
#include "Core/FRLogChannels.h"
#include "Core/FRScoreSet.h"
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
		if (IsBetterRecord(Record, Runs[Index]))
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

bool UFRRecordSubsystem::IsBetterRecord(const FFRRunRecord& A, const FFRRunRecord& B)
{
	if (A.TotalScore != B.TotalScore)
	{
		return A.TotalScore > B.TotalScore;
	}
	return A.TotalTime < B.TotalTime;
}

void UFRRecordSubsystem::ApplyScoreRules(const UFRScoreSet* ScoreSet)
{
	if (!SaveData || !IsValid(ScoreSet))
	{
		return;
	}
	bool bChanged = false;
	for (TPair<FName, FFRCourseRecords>& Course : SaveData->Courses)
	{
		TArray<FFRRunRecord>& Runs = Course.Value.Runs;
		for (FFRRunRecord& Run : Runs)
		{
			// 점수가 있는 판도 기준 시간이 바뀌면 시간 점수가 달라지므로 모두 다시 계산한다 (파쿠르 점수는 그대로).
			const int32 TimeScore = ScoreSet->ComputeTimeScore(Run.TotalTime);
			const int32 ActionScore = Run.bScored ? Run.ActionScore : 0;
			if (Run.TimeScore != TimeScore || Run.ActionScore != ActionScore ||
				Run.TotalScore != TimeScore + ActionScore)
			{
				Run.TimeScore = TimeScore;
				Run.ActionScore = ActionScore;
				Run.TotalScore = TimeScore + ActionScore;
				bChanged = true;
			}
		}
		for (int32 Index = 1; Index < Runs.Num() && !bChanged; ++Index)
		{
			bChanged = IsBetterRecord(Runs[Index], Runs[Index - 1]);
		}
		Runs.StableSort(&UFRRecordSubsystem::IsBetterRecord);
	}
	if (bChanged)
	{
		UE_LOG(LogFRGameplay, Log, TEXT("기록 점수를 지금 점수 규칙으로 다시 계산했습니다."));
		SaveToDisk();
	}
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
