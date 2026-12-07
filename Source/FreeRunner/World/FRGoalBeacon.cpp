// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRGoalBeacon.h"
#include "Core/FRTypes.h"
#include "Character/FRRunnerCharacter.h"
#include "Gameplay/FRRunSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace FRGoalBeacon
{
	/** 엔진 기본 원기둥. 지름 100cm, 높이 100cm, 기준점은 가운데. */
	const TCHAR* CylinderMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	constexpr float CylinderSize = 100.f;
	/** 라이트를 밑동에서 띄우는 높이 (cm). 헬기장 바닥에 묻히지 않게. */
	constexpr float LightHeight = 300.f;
	const FName ColorParam(TEXT("Color"));
	const FName IntensityParam(TEXT("Intensity"));
}

AFRGoalBeacon::AFRGoalBeacon()
{
	// 도착 연출에서 기둥을 끄는 동안만 Tick한다.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Tags.Add(FRTags::NoWallRun());

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(FRGoalBeacon::CylinderMeshPath);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Root);
	Beam->SetStaticMesh(CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr);
	// 보이기만 한다: 충돌·그림자·내비 영향 없음.
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beam->SetCastShadow(false);
	Beam->SetCanEverAffectNavigation(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetCastShadows(false);

	GoalTrigger = CreateDefaultSubobject<UCapsuleComponent>(TEXT("GoalTrigger"));
	GoalTrigger->SetupAttachment(Root);
	GoalTrigger->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	GoalTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GoalTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	GoalTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	GoalTrigger->SetGenerateOverlapEvents(true);
	GoalTrigger->SetCanEverAffectNavigation(false);
	GoalTrigger->SetHiddenInGame(true);
}

void AFRGoalBeacon::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const float Unit = FRGoalBeacon::CylinderSize;
	Beam->SetRelativeScale3D(FVector(BeamRadius * 2.f / Unit, BeamRadius * 2.f / Unit, BeamHeight / Unit));
	Beam->SetRelativeLocation(FVector(0.f, 0.f, BeamHeight * 0.5f));
	if (IsValid(BeamMaterial))
	{
		Beam->SetMaterial(0, BeamMaterial);
		// 머티리얼 인스턴스 다이내믹을 만들어 레벨의 기둥마다 색을 다르게 줄 수 있게 한다.
		Beam->SetVectorParameterValueOnMaterials(
			FRGoalBeacon::ColorParam, FVector(BeamColor.R, BeamColor.G, BeamColor.B));
		Beam->SetScalarParameterValueOnMaterials(FRGoalBeacon::IntensityParam, BeamIntensity);
	}

	// 캡슐 양끝은 반구라 그대로 두면 바닥 근처에서 판정 반지름이 줄어든다. 반구를 밑동 아래·판정 높이 위로 빼서
	// 밑동~GoalTriggerHeight 구간을 기둥과 같은 반지름의 원기둥으로 만든다 (아래 반구는 건물 속이라 상관없다).
	GoalTrigger->SetCapsuleSize(BeamRadius, GoalTriggerHeight * 0.5f + BeamRadius);
	GoalTrigger->SetRelativeLocation(FVector(0.f, 0.f, GoalTriggerHeight * 0.5f));

	Light->SetRelativeLocation(FVector(0.f, 0.f, FRGoalBeacon::LightHeight));
	Light->SetLightColor(BeamColor);
	Light->SetIntensity(LightIntensity);
	Light->SetAttenuationRadius(LightRadius);
}

void AFRGoalBeacon::FadeOutBeam(float Duration)
{
	FadeDuration = Duration;
	FadeElapsed = 0.f;
	if (Duration <= 0.f)
	{
		ApplyBeamFade(0.f);
		return;
	}
	SetActorTickEnabled(true);
}

void AFRGoalBeacon::ResetBeam()
{
	SetActorTickEnabled(false);
	ApplyBeamFade(1.f);
}

void AFRGoalBeacon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FadeElapsed += DeltaSeconds;
	const float Alpha = 1.f - FMath::Clamp(FadeElapsed / FMath::Max(FadeDuration, KINDA_SMALL_NUMBER), 0.f, 1.f);
	ApplyBeamFade(Alpha);
	if (Alpha <= 0.f)
	{
		SetActorTickEnabled(false);
	}
}

void AFRGoalBeacon::ApplyBeamFade(float Alpha)
{
	if (IsValid(BeamMaterial))
	{
		Beam->SetScalarParameterValueOnMaterials(FRGoalBeacon::IntensityParam, BeamIntensity * Alpha);
	}
	Light->SetIntensity(LightIntensity * Alpha);
	const bool bVisible = Alpha > 0.f;
	Beam->SetVisibility(bVisible);
	Light->SetVisibility(bVisible);
}

void AFRGoalBeacon::BeginPlay()
{
	Super::BeginPlay();
	if (UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Run->RegisterGoalBeacon(this);
	}
	GoalTrigger->OnComponentBeginOverlap.AddDynamic(this, &AFRGoalBeacon::HandleGoalTriggerOverlap);
}

void AFRGoalBeacon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GoalTrigger->OnComponentBeginOverlap.RemoveDynamic(this, &AFRGoalBeacon::HandleGoalTriggerOverlap);
	if (UWorld* World = GetWorld())
	{
		if (UFRRunSubsystem* Run = World->GetSubsystem<UFRRunSubsystem>())
		{
			Run->UnregisterGoalBeacon(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AFRGoalBeacon::HandleGoalTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(OtherActor);
	if (!IsValid(Runner))
	{
		return;
	}
	if (UFRRunSubsystem* Run = GetWorld()->GetSubsystem<UFRRunSubsystem>())
	{
		Run->NotifyReachedGoal(Runner, this);
	}
}
