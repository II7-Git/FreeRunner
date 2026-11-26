// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRDebugTeleportSubsystem.h"
#include "Gameplay/FRDebugTeleportPoint.h"
#include "Core/FRLogChannels.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace FRDebugTeleport
{
	constexpr float MessageDuration = 2.f;
	constexpr float ExtraHeight = 2.f;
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
	{
		return !Entry.IsValid() || Entry.Get() == Point;
	});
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
	FVector Location = Point->GetActorLocation();

	if (ACharacter* Character = Cast<ACharacter>(Pawn))
	{
		// Traversal 몽타주 도중에 옮기면 이동 모드가 Flying으로 남으므로 동작을 먼저 끊는다.
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			if (UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
			{
				AnimInstance->StopAllMontages(0.f);
			}
		}
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_Falling);
		}
		Location.Z += Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + FRDebugTeleport::ExtraHeight;
	}

	Pawn->TeleportTo(Location, Rotation, false, true);
	Controller->SetControlRotation(Rotation);

	UE_LOG(LogFRGameplay, Log, TEXT("디버그 순간이동: [%d] %s"), SlotIndex, *Point->Label);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, FRDebugTeleport::MessageDuration, FColor::Cyan,
			FString::Printf(TEXT("Teleport [%d] %s"), SlotIndex, *Point->Label));
	}
	return true;
}
