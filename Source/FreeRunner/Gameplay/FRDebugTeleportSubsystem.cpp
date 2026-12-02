// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRDebugTeleportSubsystem.h"
#include "Gameplay/FRDebugTeleportPoint.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Core/FRLogChannels.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace FRDebugTeleport
{
	constexpr float MessageDuration = 2.f;
	/** 샘플 캐릭터처럼 FreeRunner 캐릭터가 아닌 폰을 옮길 때 띄우는 높이 (캡슐 반높이 정도). */
	constexpr float FallbackHeight = 100.f;
}

bool UFRDebugTeleportSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFRDebugTeleportSubsystem::RegisterPoint(AFRDebugTeleportPoint* Point)
{
	if (IsValid(Point))
	{
		Points.AddUnique(Point);
	}
}

void UFRDebugTeleportSubsystem::UnregisterPoint(AFRDebugTeleportPoint* Point)
{
	Points.RemoveAll([Point](const TWeakObjectPtr<AFRDebugTeleportPoint>& Entry)
	{ return !Entry.IsValid() || Entry.Get() == Point; });
}

AFRDebugTeleportPoint* UFRDebugTeleportSubsystem::FindPoint(int32 SlotIndex) const
{
	for (const TWeakObjectPtr<AFRDebugTeleportPoint>& Entry : Points)
	{
		AFRDebugTeleportPoint* Point = Entry.Get();
		if (IsValid(Point) && Point->SlotIndex == SlotIndex)
		{
			return Point;
		}
	}
	return nullptr;
}

bool UFRDebugTeleportSubsystem::TeleportToSlot(APlayerController* Controller, int32 SlotIndex)
{
	if (!IsValid(Controller))
	{
		return false;
	}

	AFRDebugTeleportPoint* Point = FindPoint(SlotIndex);
	APawn* Pawn = Controller->GetPawn();
	if (!Point || !IsValid(Pawn))
	{
		UE_LOG(LogFRGameplay, Warning, TEXT("디버그 순간이동: %d번 지점이 없거나 조종 중인 폰이 없습니다."), SlotIndex);
		return false;
	}

	const FRotator Rotation(0.f, Point->GetActorRotation().Yaw, 0.f);

	if (AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(Pawn))
	{
		Runner->ResetForRespawn(FTransform(Rotation, Point->GetActorLocation()));
	}
	else
	{
		// FreeRunner 캐릭터가 아닌 폰(샘플 캐릭터 등)은 위치만 옮긴다.
		Pawn->TeleportTo(
			Point->GetActorLocation() + FVector(0.f, 0.f, FRDebugTeleport::FallbackHeight), Rotation, false, true);
		Controller->SetControlRotation(Rotation);
	}

	// 디버그 이동을 쓴 판은 기록에 남기지 않는다.
	if (UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Run->NotifyDebugTeleportUsed();
	}

	UE_LOG(LogFRGameplay, Log, TEXT("디버그 순간이동: [%d] %s"), SlotIndex, *Point->Label);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, FRDebugTeleport::MessageDuration, FColor::Cyan,
			FString::Printf(TEXT("Teleport [%d] %s"), SlotIndex, *Point->Label));
	}
	return true;
}
