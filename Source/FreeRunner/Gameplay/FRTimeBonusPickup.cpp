// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRTimeBonusPickup.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

namespace FRTimeBonusPickup
{
	constexpr float TriggerRadius = 90.f;
	constexpr float VisualScale = 0.6f;
	const TCHAR* VisualMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
}

AFRTimeBonusPickup::AFRTimeBonusPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	SetRootComponent(Trigger);
	Trigger->SetSphereRadius(FRTimeBonusPickup::TriggerRadius);
	Trigger->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Trigger);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetRelativeScale3D(FVector(FRTimeBonusPickup::VisualScale));
	Visual->SetRelativeLocation(FVector(0.f, 0.f, -50.f * FRTimeBonusPickup::VisualScale));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(FRTimeBonusPickup::VisualMeshPath);
	if (SphereMesh.Succeeded())
	{
		Visual->SetStaticMesh(SphereMesh.Object);
	}
}

void AFRTimeBonusPickup::BeginPlay()
{
	Super::BeginPlay();

	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AFRTimeBonusPickup::HandleBeginOverlap);
	if (UFRRunSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Subsystem->RegisterPickup(this);
	}
}

void AFRTimeBonusPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Trigger->OnComponentBeginOverlap.RemoveDynamic(this, &AFRTimeBonusPickup::HandleBeginOverlap);
	if (UWorld* World = GetWorld())
	{
		if (UFRRunSubsystem* Subsystem = World->GetSubsystem<UFRRunSubsystem>())
		{
			Subsystem->UnregisterPickup(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AFRTimeBonusPickup::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bCollected || !Cast<AFRRunnerCharacter>(OtherActor))
	{
		return;
	}
	if (UFRRunSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Subsystem->NotifyBonusCollected(this);
	}
}

void AFRTimeBonusPickup::MarkCollected()
{
	bCollected = true;
	SetActive(false);
}

void AFRTimeBonusPickup::ResetPickup()
{
	bCollected = false;
	SetActive(true);
}

void AFRTimeBonusPickup::SetActive(bool bActive)
{
	SetActorHiddenInGame(!bActive);
	Trigger->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}
