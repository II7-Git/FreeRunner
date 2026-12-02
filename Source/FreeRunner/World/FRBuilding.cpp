// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRBuilding.h"
#include "Gameplay/FRRooftopZone.h"
#include "World/FRSurfaceMaterial.h"
#include "Components/ChildActorComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FRBuilding
{
	/** 샘플 블록 한 칸의 크기 (cm). 블록 액터 스케일 1 = 100cm, 기준점은 모서리. */
	constexpr float BlockUnit = 100.f;
	/** 지붕 위 Traversable 캡 높이 (cm). 이보다 높은 Traversable 블록에서는 샘플 동작이 나오지 않는다. */
	constexpr float CapHeight = 200.f;
	/** 본체 최소 높이 (cm). */
	constexpr float MinBodyHeight = 200.f;
	/** 옥상 영역의 반 높이 (cm). 지붕 위로 이만큼의 두 배 높이를 덮는다. */
	constexpr float ZoneHalfHeight = 250.f;
	/** 크기를 맞추는 격자 (cm). */
	constexpr float SnapGrid = 100.f;
	/** 외벽 재질 파라미터: 지붕 높이(월드 Z, cm)와 창 배치 씨앗. */
	const FName RoofZParam(TEXT("RoofZ"));
	const FName FacadeSeedParam(TEXT("FacadeSeed"));
	/** 씨앗 범위. 재질에서 해시 입력으로만 쓰므로 작은 정수면 충분하다. */
	constexpr uint32 FacadeSeedRange = 997;
	const TCHAR* DefaultBodyClass = TEXT("/Game/Levels/LevelPrototyping/LevelBlock.LevelBlock_C");
	// 샘플 LevelBlock_Traversable의 자식. 늘린 블록에서 가장자리 지점을 cm 단위로 계산하도록 GetLedgeTransforms를 고쳤다.
	const TCHAR* DefaultTraversableClass =
		TEXT("/Game/FreeRunner/Blueprints/World/BP_FRLevelBlockTraversable.BP_FRLevelBlockTraversable_C");
}

AFRBuilding::AFRBuilding()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeChild = [this](const TCHAR* Name)
	{
		UChildActorComponent* Child = CreateDefaultSubobject<UChildActorComponent>(Name);
		Child->SetupAttachment(Root);
		return Child;
	};
	Body = MakeChild(TEXT("Body"));
	Cap = MakeChild(TEXT("Cap"));
	ParapetPosXBlock = MakeChild(TEXT("ParapetPosX"));
	ParapetNegXBlock = MakeChild(TEXT("ParapetNegX"));
	ParapetPosYBlock = MakeChild(TEXT("ParapetPosY"));
	ParapetNegYBlock = MakeChild(TEXT("ParapetNegY"));
	Zone = MakeChild(TEXT("RooftopZone"));

	BodyBlockClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRBuilding::DefaultBodyClass));
	TraversableBlockClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRBuilding::DefaultTraversableClass));
}

void AFRBuilding::SetupBlock(
	UChildActorComponent* Component, UClass* BlockClass, const FVector& Offset, const FVector& Size) const
{
	// 같은 클래스면 다시 만들지 않는다 (액터 재생성은 느리고 에디터 선택이 풀린다).
	if (Component->GetChildActorClass() != BlockClass)
	{
		Component->SetChildActorClass(BlockClass);
	}
	Component->SetRelativeLocation(Offset);
	Component->SetRelativeScale3D(Size / FRBuilding::BlockUnit);
}

void AFRBuilding::SetupParapet(UChildActorComponent* Component, UClass* BlockClass, const FFRParapetSide& Side,
	const FVector& Offset, const FVector& SizeXY) const
{
	if (!Side.bEnabled)
	{
		Component->SetChildActorClass(nullptr);
		return;
	}
	SetupBlock(Component, BlockClass, Offset, FVector(SizeXY.X, SizeXY.Y, Side.Height));
}

void AFRBuilding::SetupRooftopZone() const
{
	if (!bHasRooftopZone)
	{
		Zone->SetChildActorClass(nullptr);
		return;
	}
	if (Zone->GetChildActorClass() != AFRRooftopZone::StaticClass())
	{
		Zone->SetChildActorClass(AFRRooftopZone::StaticClass());
	}
	Zone->SetRelativeLocation(FVector(Footprint.X * 0.5f, Footprint.Y * 0.5f, RoofHeight + FRBuilding::ZoneHalfHeight));
	Zone->SetRelativeScale3D(FVector::OneVector);

	// 자식 액터는 템플릿에서 다시 만들어지므로(에디터 갱신·레벨 로드), 템플릿과 지금 자식 모두에 적용한다.
	ApplyRooftopZoneSettings(Zone->GetChildActorTemplate());
	ApplyRooftopZoneSettings(Zone->GetChildActor());
}

void AFRBuilding::ApplyRooftopZoneSettings(AActor* ZoneActor) const
{
	AFRRooftopZone* RooftopZone = Cast<AFRRooftopZone>(ZoneActor);
	if (!IsValid(RooftopZone))
	{
		return;
	}
	const FVector HalfExtent(Footprint.X * 0.5f, Footprint.Y * 0.5f, FRBuilding::ZoneHalfHeight);
	const FVector RespawnLocal((RespawnPointRatio.X - 0.5f) * Footprint.X, (RespawnPointRatio.Y - 0.5f) * Footprint.Y,
		-FRBuilding::ZoneHalfHeight);
	RooftopZone->RooftopRole = RooftopRole;
	RooftopZone->ConfigureArea(HalfExtent, RespawnLocal, RespawnYaw);
}

void AFRBuilding::BeginPlay()
{
	Super::BeginPlay();

	// PIE·게임 시작 때 자식 액터는 기본값으로 다시 만들어져 역할(Start/Goal)이 Normal로 돌아간다. 여기서 다시 넣는다.
	if (bHasRooftopZone)
	{
		ApplyRooftopZoneSettings(Zone->GetChildActor());
	}
	ApplySurfaceMaterial();
}

void AFRBuilding::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 규칙이 깨지지 않게 크기를 격자에 맞추고 최소값으로 보정한다.
	Footprint.X = FMath::Max(FMath::GridSnap(Footprint.X, FRBuilding::SnapGrid), FRBuilding::SnapGrid * 3.f);
	Footprint.Y = FMath::Max(FMath::GridSnap(Footprint.Y, FRBuilding::SnapGrid), FRBuilding::SnapGrid * 3.f);
	RoofHeight = FMath::Max(RoofHeight, FRBuilding::CapHeight + FRBuilding::MinBodyHeight);

	UClass* BodyClass = BodyBlockClass.LoadSynchronous();
	UClass* TraversableClass = TraversableBlockClass.LoadSynchronous();
	if (!BodyClass || !TraversableClass)
	{
		return;
	}

	const float BodyHeight = RoofHeight - FRBuilding::CapHeight;
	SetupBlock(Body, BodyClass, FVector::ZeroVector, FVector(Footprint.X, Footprint.Y, BodyHeight));
	SetupBlock(
		Cap, TraversableClass, FVector(0.f, 0.f, BodyHeight), FVector(Footprint.X, Footprint.Y, FRBuilding::CapHeight));

	// 난간은 지붕 윗면 위, 각 면 가장자리 안쪽에 놓는다. 모서리는 X 면 난간이 차지한다.
	SetupParapet(ParapetNegXBlock, TraversableClass, ParapetNegX, FVector(0.f, 0.f, RoofHeight),
		FVector(ParapetNegX.Thickness, Footprint.Y, 0.f));
	SetupParapet(ParapetPosXBlock, TraversableClass, ParapetPosX,
		FVector(Footprint.X - ParapetPosX.Thickness, 0.f, RoofHeight),
		FVector(ParapetPosX.Thickness, Footprint.Y, 0.f));
	SetupParapet(ParapetNegYBlock, TraversableClass, ParapetNegY, FVector(0.f, 0.f, RoofHeight),
		FVector(Footprint.X, ParapetNegY.Thickness, 0.f));
	SetupParapet(ParapetPosYBlock, TraversableClass, ParapetPosY,
		FVector(0.f, Footprint.Y - ParapetPosY.Thickness, RoofHeight),
		FVector(Footprint.X, ParapetPosY.Thickness, 0.f));

	SetupRooftopZone();
	ApplySurfaceMaterial();
}

void AFRBuilding::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	ApplySurfaceMaterial();
}

void AFRBuilding::ApplySurfaceMaterial()
{
	UMaterialInterface* Material = SurfaceMaterial;
	if (IsValid(SurfaceMaterial))
	{
		// 부모 재질이 바뀌었을 때만 새로 만든다 (조립·등록·게임 시작마다 불리므로).
		if (!IsValid(SurfaceMID) || SurfaceMID->Parent != SurfaceMaterial)
		{
			SurfaceMID = UMaterialInstanceDynamic::Create(SurfaceMaterial, this);
		}
		SurfaceMID->SetScalarParameterValue(
			FRBuilding::RoofZParam, static_cast<float>(GetActorLocation().Z) + RoofHeight);
		SurfaceMID->SetScalarParameterValue(
			FRBuilding::FacadeSeedParam, static_cast<float>(GetTypeHash(GetFName()) % FRBuilding::FacadeSeedRange));
		Material = SurfaceMID;
	}
	for (const UChildActorComponent* Block : {Body.Get(), Cap.Get(), ParapetPosXBlock.Get(), ParapetNegXBlock.Get(),
			 ParapetPosYBlock.Get(), ParapetNegYBlock.Get()})
	{
		FRSurfaceMaterial::ApplyToChild(Block, Material);
	}
}
