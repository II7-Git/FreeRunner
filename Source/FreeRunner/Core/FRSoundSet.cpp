// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/FRSoundSet.h"
#include "Core/FRLogChannels.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

float FFRSoundCue::RollPitch() const
{
	return PitchJitter > 0.f ? Pitch * (1.f + FMath::FRandRange(-PitchJitter, PitchJitter)) : Pitch;
}

namespace FRSound
{
	bool Play2D(const UObject* WorldContextObject, const FFRSoundCue& Cue, bool bUISound)
	{
		if (!IsValid(Cue.Sound) || !IsValid(WorldContextObject))
		{
			return false;
		}
		UGameplayStatics::PlaySound2D(
			WorldContextObject, Cue.Sound, Cue.Volume, Cue.RollPitch(), 0.f, nullptr, nullptr, bUISound);
		UE_LOG(LogFR, Verbose, TEXT("효과음 2D: %s"), *Cue.Sound->GetName());
		return true;
	}

	bool PlayAtLocation(const UObject* WorldContextObject, const FFRSoundCue& Cue, const FVector& Location,
		USoundAttenuation* Attenuation)
	{
		if (!IsValid(Cue.Sound) || !IsValid(WorldContextObject))
		{
			return false;
		}
		UGameplayStatics::PlaySoundAtLocation(
			WorldContextObject, Cue.Sound, Location, Cue.Volume, Cue.RollPitch(), 0.f, Attenuation);
		UE_LOG(LogFR, Verbose, TEXT("효과음 3D: %s"), *Cue.Sound->GetName());
		return true;
	}
}
