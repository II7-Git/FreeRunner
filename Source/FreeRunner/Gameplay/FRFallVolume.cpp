// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRFallVolume.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"

namespace FRFallVolume
{
	const FVector DefaultHalfExtent(1000.f, 1000.f, 200.f);
}

AFRFallVolume::AFRFallVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->SetBoxExtent(FRFallVolume::DefaultHalfExtent);
	Volume->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Volume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Volume->SetCollisionResponseToAllChannels(ECR_Ignore);
	Volume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Volume->SetGenerateOverlapEvents(true);
	Volume->ShapeColor = FColor::Red;
	Volume->SetHiddenInGame(true);
}

void AFRFallVolume::BeginPlay()
{
	Super::BeginPlay();
	Volume->OnComponentBeginOverlap.AddDynamic(this, &AFRFallVolume::HandleBeginOverlap);
}

void AFRFallVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Volume->OnComponentBeginOverlap.RemoveDynamic(this, &AFRFallVolume::HandleBeginOverlap);
	Super::EndPlay(EndPlayReason);
}

void AFRFallVolume::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(OtherActor))
	{
		if (UFRRunSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRRunSubsystem>())
		{
			Subsystem->NotifyFell(Runner);
		}
	}
}
