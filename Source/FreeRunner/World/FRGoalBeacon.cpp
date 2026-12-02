// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRGoalBeacon.h"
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
	/** 벽 동작 제외 태그. UFRCharacterMovementComponent::NoWallRunTag 기본값과 같아야 한다. */
	const FName NoWallActionTag(TEXT("NoWallRun"));
}

AFRGoalBeacon::AFRGoalBeacon()
{
	PrimaryActorTick.bCanEverTick = false;
	Tags.Add(FRGoalBeacon::NoWallActionTag);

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

	Light->SetRelativeLocation(FVector(0.f, 0.f, FRGoalBeacon::LightHeight));
	Light->SetLightColor(BeamColor);
	Light->SetIntensity(LightIntensity);
	Light->SetAttenuationRadius(LightRadius);
}
