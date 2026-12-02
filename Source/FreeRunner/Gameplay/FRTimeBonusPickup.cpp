// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRTimeBonusPickup.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

namespace FRTimeBonusPickup
{
	constexpr float TriggerRadius = 90.f;
	constexpr float VisualScale = 0.6f;
	const TCHAR* VisualMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	/** 빛나는 초록 구 (build_course01.py build_bonus_orb_material: Unlit 발광, 가장자리가 더 밝다). */
	const TCHAR* VisualMaterialPath = TEXT("/Game/FreeRunner/Materials/M_FR_BonusOrb.M_FR_BonusOrb");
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
	// 스스로 빛나는 구라 그림자를 드리우면 어색하다.
	Visual->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(FRTimeBonusPickup::VisualMeshPath);
	if (SphereMesh.Succeeded())
	{
		Visual->SetStaticMesh(SphereMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> OrbMaterial(FRTimeBonusPickup::VisualMaterialPath);
	if (OrbMaterial.Succeeded())
	{
		Visual->SetMaterial(0, OrbMaterial.Object);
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
