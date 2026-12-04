// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRRooftopZone.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Character/FRRunnerCharacter.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Core/FRLogChannels.h"
#include "CollisionQueryParams.h"

namespace FRRooftopZone
{
	/** 기본 영역 크기 (반 크기). 레벨에서 스케일로 옥상에 맞춘다. */
	const FVector DefaultHalfExtent(500.f, 500.f, 250.f);
	const FColor ZoneColor(255, 180, 0);

	/** 안전한 리스폰 자리 찾기: 고리 사이 간격 (cm). */
	constexpr float SafeSpawnRingStep = 100.f;
	/** 고리 수 (리스폰 지점에서 최대 6m까지). */
	constexpr int32 SafeSpawnMaxRings = 6;
	/** 고리 하나의 후보 수 = 이 값 × 고리 번호 (후보 간격이 대략 고리 간격과 같도록). */
	constexpr int32 SafeSpawnPointsPerRing = 6;
	/** 영역 가장자리에서 캡슐 반지름에 더해 띄울 거리 (옥상 끝·난간에 붙어 서지 않게). */
	constexpr float SafeSpawnEdgeMargin = 60.f;
	/** 리스폰 지점 높이(지붕)에서 바닥 높이가 이만큼 넘게 다르면 지붕이 아니라고 본다 (오브젝트 윗면, 경사로 등). */
	constexpr float SafeSpawnFloorTolerance = 30.f;
	/** 바닥을 찾는 트레이스 시작 높이 (지붕 위). 오브젝트 윗면에 먼저 맞으면 그 자리는 제외된다. */
	constexpr float SafeSpawnTraceAbove = 500.f;
	/** 걸을 수 있는 바닥 법선 Z (약 45도). */
	constexpr float SafeSpawnMinFloorNormalZ = 0.7f;
	/** 캡슐 겹침 검사 여유 (cm). 오브젝트에 딱 붙어 나오지 않게 캡슐을 이만큼 키워 본다. */
	constexpr float SafeSpawnClearance = 15.f;
	/** ResetForRespawn이 발 위로 띄우는 높이와 맞춘 값. */
	constexpr float SafeSpawnLift = 2.f;
}

AFRRooftopZone::AFRRooftopZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	SetRootComponent(Area);
	Area->SetBoxExtent(FRRooftopZone::DefaultHalfExtent);
	// 출발 영역 이탈 판정에만 겹침을 쓴다. 다른 역할은 착지 시 ContainsLocation으로 판정하므로 기본은 충돌을 꺼 둔다.
	Area->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCollisionResponseToAllChannels(ECR_Ignore);
	Area->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Area->SetGenerateOverlapEvents(false);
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

	UpdateOverlapState();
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

void AFRRooftopZone::UpdateOverlapState()
{
	const bool bNeedOverlap = RooftopRole == EFRRooftopRole::Start;
	Area->SetCollisionEnabled(bNeedOverlap ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	Area->SetGenerateOverlapEvents(bNeedOverlap);
	if (bNeedOverlap)
	{
		Area->OnComponentEndOverlap.AddUniqueDynamic(this, &AFRRooftopZone::HandleAreaEndOverlap);
	}
	else
	{
		Area->OnComponentEndOverlap.RemoveDynamic(this, &AFRRooftopZone::HandleAreaEndOverlap);
	}
}

void AFRRooftopZone::SetRooftopRole(EFRRooftopRole NewRole)
{
	RooftopRole = NewRole;
	if (UWorld* World = GetWorld(); IsValid(World) && World->IsGameWorld())
	{
		UpdateOverlapState();
		if (UFRRunSubsystem* Subsystem = World->GetSubsystem<UFRRunSubsystem>())
		{
			Subsystem->RefreshZone(this);
		}
	}
}

FBox AFRRooftopZone::GetWorldAreaBounds() const
{
	const FVector Extent = Area->GetUnscaledBoxExtent();
	return FBox(-Extent, Extent).TransformBy(Area->GetComponentTransform());
}

void AFRRooftopZone::ConfigureArea(const FVector& HalfExtent, const FVector& RespawnLocal, float RespawnYaw)
{
	Area->SetBoxExtent(HalfExtent);
	RespawnPoint->SetRelativeLocationAndRotation(RespawnLocal, FRotator(0.f, RespawnYaw, 0.f));
	if (UWorld* World = GetWorld(); IsValid(World) && World->IsGameWorld())
	{
		if (UFRRunSubsystem* Subsystem = World->GetSubsystem<UFRRunSubsystem>())
		{
			Subsystem->RefreshZone(this);
		}
	}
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

FTransform AFRRooftopZone::FindSafeRespawnTransform(
	float CapsuleRadius, float CapsuleHalfHeight, const AActor* IgnoreActor) const
{
	using namespace FRRooftopZone;

	const FTransform Fallback = GetRespawnTransform();
	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return Fallback;
	}

	const FVector Origin = Fallback.GetLocation();
	const FQuat AreaRotation = Area->GetComponentQuat();
	const FVector AreaCenter = Area->GetComponentLocation();
	const FVector AreaExtent = Area->GetScaledBoxExtent();
	const float EdgeInset = CapsuleRadius + SafeSpawnEdgeMargin;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRSafeRespawn), false, IgnoreActor);
	Params.AddIgnoredActor(this);
	const FCollisionShape Capsule =
		FCollisionShape::MakeCapsule(CapsuleRadius + SafeSpawnClearance, CapsuleHalfHeight + SafeSpawnClearance);

	// 후보 하나 검사: 영역 안 + 지붕 높이의 바닥 + 캡슐이 비어 있음. 통과하면 발 위치를 돌려준다.
	auto TryCandidate = [&](const FVector& Candidate, FVector& OutFeet) -> bool
	{
		const FVector Local = AreaRotation.UnrotateVector(Candidate - AreaCenter);
		if (FMath::Abs(Local.X) > AreaExtent.X - EdgeInset || FMath::Abs(Local.Y) > AreaExtent.Y - EdgeInset)
		{
			return false;
		}

		FHitResult Hit;
		const FVector TraceStart(Candidate.X, Candidate.Y, Origin.Z + SafeSpawnTraceAbove);
		const FVector TraceEnd(Candidate.X, Candidate.Y, Origin.Z - SafeSpawnFloorTolerance);
		if (!World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Pawn, Params))
		{
			return false; // 바닥 없음 (틈)
		}
		if (FMath::Abs(Hit.ImpactPoint.Z - Origin.Z) > SafeSpawnFloorTolerance ||
			Hit.ImpactNormal.Z < SafeSpawnMinFloorNormalZ)
		{
			return false; // 오브젝트 윗면이나 경사 등 지붕 바닥이 아님
		}

		const FVector CapsuleCenter(
			Candidate.X, Candidate.Y, Hit.ImpactPoint.Z + CapsuleHalfHeight + SafeSpawnClearance + SafeSpawnLift);
		if (World->OverlapBlockingTestByChannel(CapsuleCenter, FQuat::Identity, ECC_Pawn, Capsule, Params))
		{
			return false; // 오브젝트와 겹침
		}
		OutFeet = FVector(Candidate.X, Candidate.Y, Hit.ImpactPoint.Z);
		return true;
	};

	FVector Feet;
	if (TryCandidate(Origin, Feet))
	{
		return FTransform(Fallback.GetRotation(), Feet);
	}
	for (int32 Ring = 1; Ring <= SafeSpawnMaxRings; ++Ring)
	{
		const float Radius = Ring * SafeSpawnRingStep;
		const int32 Count = Ring * SafeSpawnPointsPerRing;
		for (int32 i = 0; i < Count; ++i)
		{
			const float Angle = 2.f * UE_PI * i / Count;
			const FVector Offset =
				AreaRotation.RotateVector(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius);
			if (TryCandidate(Origin + Offset, Feet))
			{
				UE_LOG(LogFRGameplay, Verbose, TEXT("%s: 리스폰 지점이 막혀 %.0fcm 옆으로 옮김"), *GetName(), Radius);
				return FTransform(Fallback.GetRotation(), Feet);
			}
		}
	}
	UE_LOG(LogFRGameplay, Warning, TEXT("%s: 리스폰 지점 둘레 %.0fcm 안에 빈 자리가 없어 원래 지점을 씁니다."),
		*GetName(), SafeSpawnMaxRings * SafeSpawnRingStep);
	return Fallback;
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
