// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/FRMusicSubsystem.h"
#include "Core/FRLogChannels.h"
#include "Core/FRSoundSet.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundBase.h"

namespace FRMusic
{
	/** 먹먹함이 없을 때의 저역 통과 주파수 (사실상 꺼짐). */
	constexpr float OpenLowPassFrequency = 20000.f;
	/** 이 값 아래면 먹먹함·가중치를 0으로 본다. */
	constexpr float SettleTolerance = 0.001f;

	/** Current를 Target 쪽으로 최대 Step만큼 옮긴다. 다 왔으면 true. */
	bool MoveToward(float& Current, float Target, float Step)
	{
		Current = Step > 0.f ? FMath::FInterpConstantTo(Current, Target, 1.f, Step) : Target;
		return FMath::IsNearlyEqual(Current, Target, SettleTolerance);
	}

	/** 시간 Duration 동안 Range만큼 옮기는 속도로 DeltaTime 동안 갈 거리. Duration이 0이면 바로 (음수 = 즉시). */
	float StepFor(float Range, float Duration, float DeltaTime)
	{
		return Duration > 0.f ? Range * DeltaTime / Duration : -1.f;
	}
}

void UFRMusicSubsystem::SetSoundSet(const UFRSoundSet* InSounds)
{
	Sounds = InSounds;
	bNeedsUpdate = true;
}

bool UFRMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFRMusicSubsystem::Deinitialize()
{
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Components); ++Index)
	{
		if (UAudioComponent* Component = Components[Index].Get(); IsValid(Component))
		{
			Component->OnAudioFinishedNative.RemoveAll(this);
			Component->Stop();
		}
		Components[Index] = nullptr;
		Slots[Index] = FSlot();
	}
	Sounds = nullptr;
	CurrentTrack = EFRMusicTrack::None;
	bNeedsUpdate = false;
	Super::Deinitialize();
}

TStatId UFRMusicSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFRMusicSubsystem, STATGROUP_Tickables);
}

const FFRSoundCue* UFRMusicSubsystem::GetTrackCue(EFRMusicTrack Track) const
{
	if (!IsValid(Sounds))
	{
		return nullptr;
	}
	switch (Track)
	{
	case EFRMusicTrack::Title:
		return &Sounds->TitleMusic;
	case EFRMusicTrack::Run:
		return &Sounds->RunMusic;
	case EFRMusicTrack::Finish:
		return &Sounds->FinishMusic;
	case EFRMusicTrack::None:
		break;
	}
	return nullptr;
}

UAudioComponent* UFRMusicSubsystem::GetOrCreateComponent(int32 SlotIndex, USoundBase* Sound)
{
	if (UAudioComponent* Existing = Components[SlotIndex].Get(); IsValid(Existing))
	{
		return Existing;
	}
	// 끝나도 지우지 않고 두 자리를 계속 다시 쓴다 (다음 곡은 SetSound로 바꾼다).
	UAudioComponent* Component = UGameplayStatics::CreateSound2D(this, Sound, 0.f, 1.f, 0.f, nullptr, false, false);
	if (!IsValid(Component))
	{
		return nullptr;
	}
	// 일시정지 중에도 들리게 UI 소리로 튼다 (일시정지 메뉴에서는 분위기로 작고 먹먹하게).
	Component->bIsUISound = true;
	Component->OnAudioFinishedNative.AddUObject(this, &UFRMusicSubsystem::HandleAudioFinished);
	Components[SlotIndex] = Component;
	return Component;
}

void UFRMusicSubsystem::PlayTrack(EFRMusicTrack Track)
{
	if (Track == CurrentTrack)
	{
		return;
	}
	CurrentTrack = Track;
	bNeedsUpdate = true;

	// 교차 전환 중 원래 곡으로 돌아오면 그 자리를 다시 올린다 (처음부터 다시 틀지 않음).
	const int32 OtherSlot = 1 - ActiveSlot;
	if (Track != EFRMusicTrack::None && Slots[OtherSlot].Track == Track && Slots[OtherSlot].Weight > 0.f)
	{
		Slots[ActiveSlot].TargetWeight = 0.f;
		ActiveSlot = OtherSlot;
		Slots[ActiveSlot].TargetWeight = 1.f;
		return;
	}

	Slots[ActiveSlot].TargetWeight = 0.f;
	const FFRSoundCue* Cue = GetTrackCue(Track);
	if (!Cue || !IsValid(Cue->Sound))
	{
		UE_LOG(LogFR, Verbose, TEXT("음악: 곡 없음 (%d)"), static_cast<int32>(Track));
		return;
	}

	// 다른 자리에서 새 곡을 0부터 올린다. 그 자리가 아직 줄어드는 중이면(빠른 연속 전환) 끊고 다시 쓴다.
	ActiveSlot = OtherSlot;
	UAudioComponent* Component = GetOrCreateComponent(ActiveSlot, Cue->Sound);
	if (!IsValid(Component))
	{
		return;
	}
	FSlot& Slot = Slots[ActiveSlot];
	// 자리 정보를 바꾸기 전에 멈춘다 (Stop이 부르는 끝남 알림이 옛 곡을 다시 틀지 않게).
	Slot = FSlot();
	Component->Stop();
	Slot.Track = Track;
	Slot.TargetWeight = 1.f;
	Slot.CueVolume = Cue->Volume;
	Component->SetSound(Cue->Sound);
	Component->SetPitchMultiplier(Cue->Pitch);
	Component->SetVolumeMultiplier(0.f);
	Component->Play();
	UE_LOG(LogFR, Verbose, TEXT("음악: %s"), *Cue->Sound->GetName());
	ApplyVolumes();
}

void UFRMusicSubsystem::SetMood(EFRMusicMood Mood)
{
	if (Mood != CurrentMood)
	{
		CurrentMood = Mood;
		bNeedsUpdate = true;
	}
}

void UFRMusicSubsystem::NotifySfxPlayed()
{
	if (!IsValid(Sounds) || CurrentTrack == EFRMusicTrack::None)
	{
		return;
	}
	// 줄이는 양은 고정이고 유지 시간만 늘린다 (효과음이 몰려도 음악이 점점 작아지지 않게).
	DuckHoldUntil = FPlatformTime::Seconds() + Sounds->SfxDuckAttackTime + Sounds->SfxDuckHoldTime;
	bNeedsUpdate = true;
}

void UFRMusicSubsystem::HandleAudioFinished(UAudioComponent* Component)
{
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Components); ++Index)
	{
		if (Components[Index] == Component && Slots[Index].TargetWeight > 0.f &&
			Slots[Index].Track != EFRMusicTrack::None && IsValid(Component))
		{
			Component->Play();
			return;
		}
	}
}

void UFRMusicSubsystem::Tick(float DeltaTime)
{
	if (!IsValid(Sounds))
	{
		bNeedsUpdate = false;
		return;
	}
	// 슬로우 모션(낙하)·일시정지와 상관없이 실제 시간으로 옮긴다.
	const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
	bool bSettled = true;

	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Slots); ++Index)
	{
		FSlot& Slot = Slots[Index];
		bSettled &= FRMusic::MoveToward(
			Slot.Weight, Slot.TargetWeight, FRMusic::StepFor(1.f, Sounds->MusicCrossfadeTime, RealDelta));
		if (Slot.TargetWeight <= 0.f && Slot.Weight <= FRMusic::SettleTolerance && Slot.Track != EFRMusicTrack::None)
		{
			Slot.Weight = 0.f;
			Slot.Track = EFRMusicTrack::None;
			if (UAudioComponent* Component = Components[Index].Get(); IsValid(Component))
			{
				Component->Stop();
			}
		}
	}

	float TargetMoodVolume = 1.f;
	float TargetMuffle = 0.f;
	switch (CurrentMood)
	{
	case EFRMusicMood::Paused:
		TargetMoodVolume = Sounds->PausedMusicVolume;
		TargetMuffle = 1.f;
		break;
	case EFRMusicMood::Falling:
		TargetMoodVolume = Sounds->FallingMusicVolume;
		TargetMuffle = 1.f;
		break;
	case EFRMusicMood::Normal:
		break;
	}
	const float MoodStep = FRMusic::StepFor(1.f, Sounds->MusicMoodChangeTime, RealDelta);
	bSettled &= FRMusic::MoveToward(MoodVolume, TargetMoodVolume, MoodStep);
	bSettled &= FRMusic::MoveToward(MuffleAmount, TargetMuffle, MoodStep);

	const bool bHolding = FPlatformTime::Seconds() < DuckHoldUntil;
	const float DuckRange = 1.f - Sounds->SfxDuckVolume;
	const float DuckStep =
		FRMusic::StepFor(DuckRange, bHolding ? Sounds->SfxDuckAttackTime : Sounds->SfxDuckReleaseTime, RealDelta);
	// 유지 중에는 목표에 닿아도 시간이 지나야 돌아오므로 계속 갱신한다.
	bSettled &= FRMusic::MoveToward(DuckVolume, bHolding ? Sounds->SfxDuckVolume : 1.f, DuckStep) && !bHolding;

	ApplyVolumes();
	bNeedsUpdate = !bSettled;
}

void UFRMusicSubsystem::ApplyVolumes()
{
	if (!IsValid(Sounds))
	{
		return;
	}
	const float Shared = Sounds->MusicVolume * MoodVolume * DuckVolume;
	const bool bMuffled = MuffleAmount > FRMusic::SettleTolerance;
	// 귀는 주파수를 로그로 느끼므로 차단 주파수는 로그 공간에서 옮긴다.
	const float LowPass = FMath::Exp(FMath::Lerp(FMath::Loge(FRMusic::OpenLowPassFrequency),
		FMath::Loge(FMath::Max(Sounds->MuffledLowPassFrequency, 1.f)), MuffleAmount));

	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Slots); ++Index)
	{
		UAudioComponent* Component = Components[Index].Get();
		if (!IsValid(Component) || Slots[Index].Track == EFRMusicTrack::None)
		{
			continue;
		}
		Component->SetVolumeMultiplier(Shared * Slots[Index].Weight * Slots[Index].CueVolume);
		// Set...은 재생 중인 소리에만 걸리므로, 곡이 다시 시작될 때(반복) 쓰이는 컴포넌트 값도 함께 맞춘다.
		Component->bEnableLowPassFilter = bMuffled;
		Component->LowPassFilterFrequency = LowPass;
		Component->SetLowPassFilterEnabled(bMuffled);
		Component->SetLowPassFilterFrequency(LowPass);
	}
}
