// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRBuilding.h"
#include "Gameplay/FRRooftopZone.h"
#include "World/FRSurfaceMaterial.h"
#include "World/FRFacadeTrimSet.h"
#include "Core/FRLogChannels.h"
#include "Components/ChildActorComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

	// ---- 외벽 장식 ----
	const TCHAR* DefaultTrimSet = TEXT("/Game/FreeRunner/Data/DA_FacadeTrim.DA_FacadeTrim");
	const TCHAR* DefaultTrimMesh = TEXT("/Engine/BasicShapes/Cube.Cube");
	/** 엔진 큐브 한 변 (cm). 원점이 가운데라 인스턴스 위치는 상자 중심. */
	constexpr float TrimCubeSize = 100.f;
	/** 장식이 벽 안으로 파고드는 깊이. 벽면과 딱 맞으면 그 사이 틈이 보인다. */
	constexpr float TrimWallOverlap = 1.f;
	/** 면 끝에서 이 안쪽에 들어오는 창에만 창턱·인방을 둔다 (모서리에 걸친 반쪽 창). */
	constexpr float TrimWindowEdgeMargin = 5.f;
	/** 코니스 아래 띠가 크라운에 비해 튀어나오는 비율. */
	constexpr float CorniceBandProjectionRatio = 0.45f;
	/** 층 반복 안전 상한 (재질 값이 이상해도 인스턴스가 폭주하지 않게). */
	constexpr int32 MaxTrimFloors = 80;
	/** 회전한 건물은 재질의 월드 창 격자와 맞출 수 없어 창턱·인방을 만들지 않는다 (도 단위 허용 오차). */
	constexpr float TrimRotationTolerance = 0.5f;
	/** M_FR_Facade 창 격자 파라미터 이름. */
	const FName FloorHeightParam(TEXT("FloorHeight"));
	const FName WindowSpacingParam(TEXT("WindowSpacing"));
	const FName WindowWidthParam(TEXT("WindowWidth"));
	const FName WindowHeightParam(TEXT("WindowHeight"));
	const FName SillHeightParam(TEXT("SillHeight"));
	const FName GroundFloorZParam(TEXT("GroundFloorZ"));
	const FName TopMarginParam(TEXT("TopMargin"));

	/** 장식을 붙일 한 면 (액터 로컬): 시작점, 면을 따라가는 방향, 바깥 법선, 길이, 모서리를 덮도록 양끝을 늘릴지. */
	struct FTrimFace
	{
		bool bEnabled;
		FVector Origin;
		FVector Along;
		FVector Out;
		float Length;
		bool bExtendEnds;
		/** 면을 따라가는 월드 좌표축 (재질 창 격자의 u: X 면이면 Y(1), Y 면이면 X(0)). */
		int32 WorldAxis;
		/** 이 면 벽의 맨 위 (액터 로컬 Z): 난간이 있으면 난간 위, 없으면 지붕 윗면. 코니스는 벽 맨 위를 덮는다. */
		float TopZ;
	};

	/** 면 좌표(따라가는 거리 A0~A1, 벽에서 나온 거리 0~Projection, 높이 Z0~Z1)의 상자를 큐브 인스턴스 변환으로. */
	FTransform MakeTrimBox(const FTrimFace& Face, float A0, float A1, float Projection, float Z0, float Z1)
	{
		const FVector P0 = Face.Origin + Face.Along * A0 - Face.Out * TrimWallOverlap + FVector(0.f, 0.f, Z0);
		const FVector P1 = Face.Origin + Face.Along * A1 + Face.Out * Projection + FVector(0.f, 0.f, Z1);
		const FVector Min = P0.ComponentMin(P1);
		const FVector Max = P0.ComponentMax(P1);
		return FTransform(FQuat::Identity, (Min + Max) * 0.5f, (Max - Min) / TrimCubeSize);
	}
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

	auto MakeTrim = [this](const TCHAR* Name, bool bCastShadow)
	{
		UInstancedStaticMeshComponent* Trim = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Trim->SetupAttachment(Root);
		Trim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Trim->SetCanEverAffectNavigation(false);
		Trim->SetCastShadow(bCastShadow);
		return Trim;
	};
	TrimCornice = MakeTrim(TEXT("TrimCornice"), true);
	TrimBand = MakeTrim(TEXT("TrimBand"), true);
	TrimSill = MakeTrim(TEXT("TrimSill"), false);
	TrimSet = TSoftObjectPtr<UFRFacadeTrimSet>(FSoftObjectPath(FRBuilding::DefaultTrimSet));
	TrimMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FRBuilding::DefaultTrimMesh));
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
	RooftopZone->ConfigureArea(HalfExtent, RespawnLocal, RespawnYaw);
	RooftopZone->SetRooftopRole(RooftopRole);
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
	BuildFacadeTrim();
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

void AFRBuilding::BuildFacadeTrim()
{
	using namespace FRBuilding;
	UInstancedStaticMeshComponent* const Trims[] = {TrimCornice.Get(), TrimBand.Get(), TrimSill.Get()};
	for (UInstancedStaticMeshComponent* Trim : Trims)
	{
		if (IsValid(Trim))
		{
			Trim->ClearInstances();
		}
	}

	const UFRFacadeTrimSet* Set = TrimSet.LoadSynchronous();
	UStaticMesh* Mesh = TrimMesh.LoadSynchronous();
	const FFRFacadeTrimStyle* Style = IsValid(Set) ? Set->Styles.Find(Concept) : nullptr;
	if (!Style || !IsValid(Mesh) || !IsValid(TrimCornice) || !IsValid(TrimBand) || !IsValid(TrimSill))
	{
		return;
	}
	auto SetupTrim = [Mesh](UInstancedStaticMeshComponent* Trim, const TSoftObjectPtr<UMaterialInterface>& Material)
	{
		if (Trim->GetStaticMesh() != Mesh)
		{
			Trim->SetStaticMesh(Mesh);
		}
		Trim->SetMaterial(0, Material.LoadSynchronous());
	};
	SetupTrim(TrimCornice, Style->CorniceMaterial);
	SetupTrim(TrimBand, Style->TrimMaterial);
	SetupTrim(TrimSill, Style->TrimMaterial);

	// X 면은 양끝을 튀어나온 만큼 늘려 모서리를 덮고, Y 면은 그 사이만 채운다 (겹치지 않게).
	// 난간이 있는 면은 난간 위가 벽 맨 위다 (지붕선에 두면 그 위로 맨 난간 벽이 띠처럼 남는다).
	auto WallTop = [this](const FFRParapetSide& Side) { return RoofHeight + (Side.bEnabled ? Side.Height : 0.f); };
	const float SizeX = static_cast<float>(Footprint.X);
	const float SizeY = static_cast<float>(Footprint.Y);
	const FTrimFace Faces[] = {
		{TrimFaces.bNegX, FVector::ZeroVector, FVector::YAxisVector, -FVector::XAxisVector, SizeY, true, 1,
			WallTop(ParapetNegX)},
		{TrimFaces.bPosX, FVector(SizeX, 0.f, 0.f), FVector::YAxisVector, FVector::XAxisVector, SizeY, true, 1,
			WallTop(ParapetPosX)},
		{TrimFaces.bNegY, FVector::ZeroVector, FVector::XAxisVector, -FVector::YAxisVector, SizeX, false, 0,
			WallTop(ParapetNegY)},
		{TrimFaces.bPosY, FVector(0.f, SizeY, 0.f), FVector::XAxisVector, FVector::YAxisVector, SizeX, false, 0,
			WallTop(ParapetPosY)},
	};

	TArray<FTransform> CorniceBoxes;
	CorniceBoxes.Reserve(8);
	TArray<FTransform> BandBoxes;
	TArray<FTransform> SillBoxes;

	// 코니스: 지붕 윗면에서 아래로, 크라운이 가장 많이 튀어나온다.
	if (Style->bCornice && Style->CorniceHeight > 0.f)
	{
		const float Crown = FMath::Min(Style->CorniceCrownHeight, Style->CorniceHeight);
		const float BandProjection = Style->CorniceProjection * CorniceBandProjectionRatio;
		for (const FTrimFace& Face : Faces)
		{
			if (!Face.bEnabled)
			{
				continue;
			}
			const float ExtendCrown = Face.bExtendEnds ? Style->CorniceProjection : 0.f;
			const float ExtendBand = Face.bExtendEnds ? BandProjection : 0.f;
			CorniceBoxes.Add(MakeTrimBox(
				Face, -ExtendCrown, Face.Length + ExtendCrown, Style->CorniceProjection, Face.TopZ - Crown, Face.TopZ));
			if (Style->CorniceHeight > Crown)
			{
				CorniceBoxes.Add(MakeTrimBox(Face, -ExtendBand, Face.Length + ExtendBand, BandProjection,
					Face.TopZ - Style->CorniceHeight, Face.TopZ - Crown));
			}
		}
	}

	// 층 띠·창턱·인방은 외벽 재질의 창 격자(월드 Z 기준 층, 월드 X/Y 기준 창 칸)에 맞춘다.
	UMaterialInterface* Facade = SurfaceMaterial;
	float FloorH = 0.f, Spacing = 0.f, WinW = 0.f, WinH = 0.f, Sill = 0.f, GroundZ = 0.f, TopMargin = 0.f;
	const bool bHasGrid = IsValid(Facade) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(FloorHeightParam), FloorH) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(WindowSpacingParam), Spacing) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(WindowWidthParam), WinW) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(WindowHeightParam), WinH) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(SillHeightParam), Sill) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(GroundFloorZParam), GroundZ) &&
		Facade->GetScalarParameterValue(FMaterialParameterInfo(TopMarginParam), TopMargin) && FloorH > 1.f &&
		Spacing > 1.f;
	if (bHasGrid)
	{
		const FVector ActorLocation = GetActorLocation();
		const float BaseZ = static_cast<float>(ActorLocation.Z);
		const float RoofWorldZ = BaseZ + RoofHeight;
		// 창 전체가 재질의 유효 범위(GroundFloorZ ~ RoofZ - TopMargin)에 드는 층만 쓴다.
		const int32 FirstFloor = FMath::CeilToInt((GroundZ - Sill) / FloorH);
		const int32 LastFloor = FMath::FloorToInt((RoofWorldZ - TopMargin - Sill - WinH) / FloorH);
		const int32 FloorCount = FMath::Clamp(LastFloor - FirstFloor + 1, 0, MaxTrimFloors);
		const float BandTopLimit = RoofHeight - (Style->bCornice ? Style->CorniceHeight : 0.f);

		for (const FTrimFace& Face : Faces)
		{
			if (!Face.bEnabled)
			{
				continue;
			}
			const float ExtendBand = Face.bExtendEnds ? Style->BandProjection : 0.f;
			for (int32 Index = 0; Index < FloorCount; ++Index)
			{
				const int32 Floor = FirstFloor + Index;
				const bool bGroundBand = Index == 0 && Style->bGroundFloorBand;
				const bool bRepeatBand = Index > 0 && Style->BandEveryFloors > 0 && Index % Style->BandEveryFloors == 0;
				const float LineZ = Floor * FloorH - BaseZ; // 액터 로컬 층 경계
				if ((bGroundBand || bRepeatBand) && LineZ + Style->BandHeight < BandTopLimit && LineZ > 0.f)
				{
					BandBoxes.Add(MakeTrimBox(Face, -ExtendBand, Face.Length + ExtendBand, Style->BandProjection,
						LineZ - Style->BandHeight * 0.5f, LineZ + Style->BandHeight * 0.5f));
				}
			}
		}

		// 창턱·인방은 재질의 월드 격자와 맞아야 해서 회전하지 않은 건물에만 둔다.
		const bool bAxisAligned = GetActorRotation().IsNearlyZero(TrimRotationTolerance);
		if ((Style->bSills || Style->bLintels) && !bAxisAligned)
		{
			UE_LOG(LogFR, Verbose, TEXT("%s: 회전한 건물이라 창턱·인방을 만들지 않습니다"), *GetName());
		}
		if ((Style->bSills || Style->bLintels) && bAxisAligned)
		{
			const int32 ApproxWindowsPerFace = FMath::Max(1, FMath::CeilToInt(FMath::Max(SizeX, SizeY) / Spacing));
			const int32 ApproxTotal = ApproxWindowsPerFace * FloorCount * 4;
			if (Style->bSills)
			{
				SillBoxes.Reserve(ApproxTotal);
			}
			if (Style->bLintels)
			{
				BandBoxes.Reserve(BandBoxes.Num() + ApproxTotal);
			}
			const float Inset = (Spacing - WinW) * 0.5f;
			const float HalfExtra = Style->SillExtraWidth * 0.5f;
			for (const FTrimFace& Face : Faces)
			{
				if (!Face.bEnabled)
				{
					continue;
				}
				const float FaceStart = static_cast<float>(ActorLocation[Face.WorldAxis]); // 이 면 A = 0의 월드 좌표
				const int32 FirstCell = FMath::FloorToInt(FaceStart / Spacing);
				const int32 LastCell = FMath::FloorToInt((FaceStart + Face.Length) / Spacing);
				for (int32 Cell = FirstCell; Cell <= LastCell; ++Cell)
				{
					const float A0 = Cell * Spacing + Inset - FaceStart;
					const float A1 = A0 + WinW;
					if (A0 < TrimWindowEdgeMargin || A1 > Face.Length - TrimWindowEdgeMargin)
					{
						continue;
					}
					for (int32 Index = 0; Index < FloorCount; ++Index)
					{
						const float SillZ = (FirstFloor + Index) * FloorH + Sill - BaseZ;
						if (Style->bSills)
						{
							SillBoxes.Add(MakeTrimBox(Face, A0 - HalfExtra, A1 + HalfExtra, Style->SillProjection,
								SillZ - Style->SillHeight, SillZ));
						}
						if (Style->bLintels)
						{
							BandBoxes.Add(MakeTrimBox(Face, A0 - HalfExtra, A1 + HalfExtra, Style->LintelProjection,
								SillZ + WinH, SillZ + WinH + Style->LintelHeight));
						}
					}
				}
			}
		}
	}

	TrimCornice->AddInstances(CorniceBoxes, false);
	TrimBand->AddInstances(BandBoxes, false);
	TrimSill->AddInstances(SillBoxes, false);
}
