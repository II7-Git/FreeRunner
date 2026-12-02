// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRRooftopZone.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"

namespace FRRooftopZone
{
	/** 기본 영역 크기 (반 크기). 레벨에서 스케일로 옥상에 맞춘다. */
	const FVector DefaultHalfExtent(500.f, 500.f, 250.f);
	const FColor ZoneColor(255, 180, 0);
}

AFRRooftopZone::AFRRooftopZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	SetRootComponent(Area);
	Area->SetBoxExtent(FRRooftopZone::DefaultHalfExtent);
	// 출발 영역 이탈 판정에만 겹침을 쓴다. 다른 역할은 착지 시 ContainsLocation으로 판정한다.
	Area->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Area->SetCollisionResponseToAllChannels(ECR_Ignore);
	Area->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Area->SetGenerateOverlapEvents(true);
	Area->ShapeColor = FRRooftopZone::ZoneColor;
	Area->SetHiddenInGame(true);

	RespawnPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("RespawnPoint"));
	RespawnPoint->SetupAttachment(Area);
	RespawnPoint->SetRelativeLocation(FVector(0.f, 0.f, -FRRooftopZone::DefaultHalfExtent.Z));
	RespawnPoint->ArrowColor = FColor::Green;
	RespawnPoint->bIsScreenSizeScaled = true;
}

void AFRRooftopZone::BeginPlay()
{
	Super::BeginPlay();

	Area->OnComponentEndOverlap.AddDynamic(this, &AFRRooftopZone::HandleAreaEndOverlap);
	if (UFRRunSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Subsystem->RegisterZone(this);
	}
}

void AFRRooftopZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Area->OnComponentEndOverlap.RemoveDynamic(this, &AFRRooftopZone::HandleAreaEndOverlap);
	if (UWorld* World = GetWorld())
	{
		if (UFRRunSubsystem* Subsystem = World->GetSubsystem<UFRRunSubsystem>())
		{
			Subsystem->UnregisterZone(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AFRRooftopZone::ConfigureArea(const FVector& HalfExtent, const FVector& RespawnLocal, float RespawnYaw)
{
	Area->SetBoxExtent(HalfExtent);
	RespawnPoint->SetRelativeLocationAndRotation(RespawnLocal, FRotator(0.f, RespawnYaw, 0.f));
}

bool AFRRooftopZone::ContainsLocation(const FVector& WorldLocation) const
{
	const FVector Local = Area->GetComponentTransform().InverseTransformPosition(WorldLocation);
	const FVector Extent = Area->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FTransform AFRRooftopZone::GetRespawnTransform() const
{
	const FRotator Yaw(0.f, RespawnPoint->GetComponentRotation().Yaw, 0.f);
	return FTransform(Yaw, RespawnPoint->GetComponentLocation());
}

void AFRRooftopZone::HandleAreaEndOverlap(
	UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (RooftopRole != EFRRooftopRole::Start)
	{
		return;
	}
	if (AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(OtherActor))
	{
		if (UFRRunSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRRunSubsystem>())
		{
			Subsystem->NotifyLeftStartZone(Runner);
		}
	}
}
