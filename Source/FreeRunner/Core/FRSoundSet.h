// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FRSoundSet.generated.h"

class USoundAttenuation;
class USoundBase;

/** 효과음 하나: 소리 + 볼륨·피치. 비어 있으면 아무것도 재생하지 않는다. */
USTRUCT(BlueprintType)
struct FREERUNNER_API FFRSoundCue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Sound")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Sound", meta = (ClampMin = "0"))
	float Volume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Sound", meta = (ClampMin = "0.1"))
	float Pitch = 1.f;

	/** 재생할 때마다 피치를 ±이만큼 흔든다. 같은 소리가 연달아 나도 덜 기계적으로 들리게. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FreeRunner|Sound", meta = (ClampMin = "0", ClampMax = "0.5"))
	float PitchJitter = 0.f;

	bool IsSet() const { return Sound != nullptr; }
	/** 이번 재생에 쓸 피치 (PitchJitter 반영). */
	float RollPitch() const;
};

/**
 * 게임 효과음 목록 (2026-12-05). /Game/FreeRunner/Data/DA_Sounds 하나를 캐릭터 연출·HUD·엘리베이터가 함께 쓴다.
 * 소리를 바꿀 때는 코드가 아니라 이 에셋을 고친다. 발소리·착지·손 짚기 같은 몸 소리는 샘플 폴리(애님 노티파이)가 낸다.
 */
UCLASS(BlueprintType)
class FREERUNNER_API UFRSoundSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ---- 이동 (캐릭터, UFRMovementFeedbackComponent) ----

	/** 벽 달리기 시작. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRSoundCue WallRunStart;

	/** 벽 타고 오르기 시작. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRSoundCue WallClimbStart;

	/** 벽 타고 오르기 중 박차기. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRSoundCue WallClimbBoost;

	/** 일반 점프 (땅·늦은·이른·슬라이딩 점프). 벽 차고 점프와 같은 소리를 써서 점프 느낌을 맞춘다. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRSoundCue Jump;

	/** 벽 차고 점프. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRSoundCue WallJump;

	/** 난간 박차기 점프. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	FFRSoundCue ParapetJump;

	// ---- 주행 (AFRHUD, 일시정지 중에도 들리는 UI 소리) ----

	/** 출발 옥상을 벗어나 주행 시계가 시작됐다. */
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	FFRSoundCue RunStart;

	/** 시간 보너스를 먹었다. */
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	FFRSoundCue Bonus;

	/** 낙하 탈락 (연출 시작). */
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	FFRSoundCue Fall;

	/** 도착. */
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	FFRSoundCue Finish;

	/** 도착 기록이 최고 기록이면 Finish 대신 낸다. 비어 있으면 Finish. */
	UPROPERTY(EditDefaultsOnly, Category = "Run")
	FFRSoundCue NewBest;

	// ---- 엘리베이터 (AFRElevator, 3D 소리) ----

	/** 버튼이 눌려 엘리베이터가 움직이기로 했다. */
	UPROPERTY(EditDefaultsOnly, Category = "Elevator")
	FFRSoundCue ElevatorButton;

	/** 움직이는 동안 반복 재생 (끝나면 다시 튼다). */
	UPROPERTY(EditDefaultsOnly, Category = "Elevator")
	FFRSoundCue ElevatorMotorLoop;

	/** 정류장에 도착했다. */
	UPROPERTY(EditDefaultsOnly, Category = "Elevator")
	FFRSoundCue ElevatorArrive;

	/** 엘리베이터 소리의 거리 감쇠. 비어 있으면 소리 에셋 설정(대개 감쇠 없음)을 따른다. */
	UPROPERTY(EditDefaultsOnly, Category = "Elevator")
	TObjectPtr<USoundAttenuation> ElevatorAttenuation;
};

namespace FRSound
{
	/** 기본 효과음 목록 경로. 소비자 클래스의 SoundSet 기본값으로 쓴다. */
	inline const TCHAR* DefaultSoundSetPath = TEXT("/Game/FreeRunner/Data/DA_Sounds.DA_Sounds");

	/**
	 * 2D로 재생한다. bUISound면 게임 일시정지 중에도 들린다.
	 * @return 재생했으면 true (소리가 비어 있으면 false)
	 */
	FREERUNNER_API bool Play2D(const UObject* WorldContextObject, const FFRSoundCue& Cue, bool bUISound);

	/** 월드 위치에서 3D로 재생한다. */
	FREERUNNER_API bool PlayAtLocation(const UObject* WorldContextObject, const FFRSoundCue& Cue,
		const FVector& Location, USoundAttenuation* Attenuation);
}
