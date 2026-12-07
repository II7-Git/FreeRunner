// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FRMusicSubsystem.generated.h"

class UAudioComponent;
class UFRSoundSet;
class USoundBase;
struct FFRSoundCue;

/** 지금 틀 곡. 곡 목록은 UFRSoundSet의 Music 항목. */
enum class EFRMusicTrack : uint8
{
	None,
	Title,
	Run,
	Finish,
};

/** 곡 위에 거는 분위기: 볼륨 배율과 먹먹함(저역 통과). */
enum class EFRMusicMood : uint8
{
	Normal,
	Paused,
	Falling,
};

/**
 * 배경 음악 (2026-12-08, 사용자 승인 설계). 효과음에 집중할 수 있게 작게 깔고, 효과음이 날 때마다 잠깐 더 줄인다.
 * 곡·분위기는 HUD가 화면 상태(타이틀·주행·일시정지·낙하·도착)에 맞춰 고른다. 효과음 감쇠는 FRSound::Play2D가 알린다.
 * 2D 오디오 컴포넌트 두 개로 곡을 교차 전환하고, UI 소리로 재생해 일시정지 중에도 들린다.
 * 볼륨이 바뀌는 동안(교차 전환·분위기 전환·감쇠)만 Tick하고, 시간은 실제 시간(슬로우 모션·일시정지와 상관없음)으로 잰다.
 */
UCLASS()
class FREERUNNER_API UFRMusicSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** 곡 목록과 조정값. HUD가 BeginPlay에서 넘긴다. 비어 있으면 음악을 틀지 않는다. */
	void SetSoundSet(const UFRSoundSet* InSounds);

	/** 곡을 바꾼다. 같은 곡이면 그대로 이어 튼다 (재시작해도 처음부터 다시 나오지 않게). */
	void PlayTrack(EFRMusicTrack Track);

	void SetMood(EFRMusicMood Mood);

	/** 효과음이 났다: 음악을 잠깐 줄인다. 연달아 불려도 줄어드는 양은 그대로고 유지 시간만 늘어난다. */
	void NotifySfxPlayed();

	EFRMusicTrack GetTrack() const { return CurrentTrack; }
	EFRMusicMood GetMood() const { return CurrentMood; }

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return bNeedsUpdate; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

private:
	/** 곡 하나를 트는 자리. 교차 전환 동안 두 자리가 함께 소리를 낸다. */
	struct FSlot
	{
		EFRMusicTrack Track = EFRMusicTrack::None;
		/** 교차 전환 가중치 (0~1)와 목표. */
		float Weight = 0.f;
		float TargetWeight = 0.f;
		/** 곡 자체 볼륨·피치 (FFRSoundCue). */
		float CueVolume = 1.f;
	};

	const FFRSoundCue* GetTrackCue(EFRMusicTrack Track) const;
	/** 자리의 오디오 컴포넌트. 없으면 Sound로 만든다 (CreateSound2D는 소리 없이 만들지 않는다). */
	UAudioComponent* GetOrCreateComponent(int32 SlotIndex, USoundBase* Sound);
	/** 곡이 끝났는데 아직 틀어야 하는 자리면 다시 튼다 (반복 표시가 없는 곡 에셋도 계속 돌게). */
	void HandleAudioFinished(UAudioComponent* Component);
	/** 가중치·분위기·감쇠를 컴포넌트에 반영한다. */
	void ApplyVolumes();

	UPROPERTY(Transient)
	TObjectPtr<const UFRSoundSet> Sounds;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Components[2];

	FSlot Slots[2];
	/** 지금 곡이 있는 자리. */
	int32 ActiveSlot = 0;

	EFRMusicTrack CurrentTrack = EFRMusicTrack::None;
	EFRMusicMood CurrentMood = EFRMusicMood::Normal;

	/** 분위기 볼륨 배율·먹먹함(0 = 없음, 1 = 최대)의 지금 값. */
	float MoodVolume = 1.f;
	float MuffleAmount = 0.f;
	/** 효과음 감쇠 배율의 지금 값과, 이 실제 시각까지 줄인 채 유지. */
	float DuckVolume = 1.f;
	double DuckHoldUntil = 0.0;

	bool bNeedsUpdate = false;
};
