// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRRooftopProp.h"
#include "World/FRPropVisualSet.h"
#include "World/FRSurfaceMaterial.h"
#include "Components/ChildActorComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Core/FRLogChannels.h"

namespace FRRooftopProp
{
	/** 샘플 블록 한 칸의 크기 (cm). 블록 액터 스케일 1 = 100cm, 기준점은 모서리. */
	constexpr float BlockUnit = 100.f;
	/** 한 오브젝트의 최대 조각 수. 물탱크(다리 4 + 탱크)가 가장 많다. */
	constexpr int32 MaxParts = 6;
	/** Traversable 조각(자식 액터) 자리 수. 지금 종류는 모두 1개 이하라 여유를 하나 둔다. */
	constexpr int32 MaxTraversableParts = 2;
	/** 판자 두께 (cm). 아래쪽 끝 턱이 캐릭터가 올라설 수 있는 높이(45cm)보다 낮아야 한다. */
	constexpr float RampThickness = 20.f;
	/** 이 각도를 넘으면 경고한다. PIE 측정으로 38도까지 달려서 오르내렸고, 걸을 수 있는 한계는 44.7도다. */
	constexpr float RampWarnAngleDeg = 35.f;
	/** 판자 아래 받침 단 수. 받침과 판자 사이 틈이 높이의 1/(N+1) 이하라 캐릭터가 들어가지 못한다. */
	constexpr int32 RampSupportSteps = 3;
	/** 샘플 LevelBlock이 쓰는 큐브 (0~100cm, 모서리 기준). 일반 조각 충돌 상자를 예전 블록과 똑같은 크기로 만든다. */
	const TCHAR* DefaultSolidMesh = TEXT("/Game/Levels/LevelPrototyping/Meshes/SM_Cube.SM_Cube");
	// 샘플 LevelBlock_Traversable의 자식. 늘린 블록에서 가장자리 지점을 cm 단위로 계산하도록 GetLedgeTransforms를 고쳤다.
	const TCHAR* DefaultTraversableClass =
		TEXT("/Game/FreeRunner/Blueprints/World/BP_FRLevelBlockTraversable.BP_FRLevelBlockTraversable_C");
	const TCHAR* DefaultVisualSet = TEXT("/Game/FreeRunner/Data/DA_PropVisuals.DA_PropVisuals");
	/** 겉모습 조각 수 상한 (다리 달린 물탱크: 몸통 + 지붕 + 다리 넷 = 6). */
	constexpr int32 MaxVisualPieces = 6;
	/** 이 키면 겉모습 메시를 쓰지 않는다. */
	const FName VisualOffKey(TEXT("Off"));
	/** 메시 크기가 이보다 작은 축은 맞추지 않는다 (판자처럼 얇은 메시의 0 나눗셈 방지, cm). */
	constexpr float MinMeshExtent = 0.1f;

	/** 조각 하나: 오브젝트 모서리 기준 위치·크기 (cm)와 성질. */
	struct FPart
	{
		FVector Offset;
		FVector Size;
		bool bTraversable;
		bool bAllowWallAction;
	};
	using FPartList = TArray<FPart, TInlineAllocator<MaxParts>>;

	/**
	 * 종류별 기본 조각. 치수는 Docs/LevelDesignMetrics.md 측정값 기준이며, 바꾸면 PIE로 동작을 다시 확인한다.
	 */
	void GetDefaultParts(EFRRooftopPropType Type, FPartList& Out)
	{
		auto Box = [&Out](const FVector& Size, bool bTraversable = true, bool bWall = true)
		{ Out.Add({FVector::ZeroVector, Size, bTraversable, bWall}); };
		switch (Type)
		{
		case EFRRooftopPropType::ACUnit:
			Box(FVector(200.f, 120.f, 130.f));
			break;
		case EFRRooftopPropType::MaterialPile:
			Box(FVector(200.f, 150.f, 120.f));
			break;
		case EFRRooftopPropType::LowWall:
			Box(FVector(300.f, 20.f, 100.f));
			break;
		case EFRRooftopPropType::RoofBench:
			Box(FVector(200.f, 50.f, 75.f));
			break;
		case EFRRooftopPropType::Stairhouse:
			Box(FVector(400.f, 300.f, 350.f));
			break;
		case EFRRooftopPropType::MachineRoom:
			Box(FVector(600.f, 400.f, 450.f));
			break;
		case EFRRooftopPropType::ScaffoldTier:
			Box(FVector(300.f, 150.f, 200.f));
			break;
		case EFRRooftopPropType::Chimney:
			Box(FVector(80.f, 80.f, 180.f), false, false);
			break;
		case EFRRooftopPropType::PlywoodWall:
			Box(FVector(800.f, 20.f, 350.f));
			break;
		case EFRRooftopPropType::Duct:
			// 받침 두 개 위에 덕트. 아래 틈 140cm로 슬라이딩해서 지나가고, 옆면 앞에서 점프하면 샘플 높은 오르기로
			// 윗면(200cm)에 올라선다 (2026-12-02, 덕트 줄과 같은 규칙: 몸통 Traversable + 벽 동작 허용).
			Out.Add({FVector(0.f, 0.f, 0.f), FVector(30.f, 80.f, 140.f), false, false});
			Out.Add({FVector(370.f, 0.f, 0.f), FVector(30.f, 80.f, 140.f), false, false});
			Out.Add({FVector(0.f, 0.f, 140.f), FVector(400.f, 80.f, 60.f), true, true});
			break;
		case EFRRooftopPropType::WaterTank:
			// 다리 네 개 위에 탱크. 다리 사이 140cm로 슬라이딩해서 지나간다.
			// 탱크 겉모습은 이 300cm 상자에 내접하는 원통이라, 다리를 모서리에 두면 탱크 밖 허공에 선다(2026-12-02 피드백).
			// 다리 중심을 탱크 중심에서 45도 방향 약 100cm(반지름 150의 2/3)에 둔다.
			Out.Add({FVector(64.f, 64.f, 0.f), FVector(30.f, 30.f, 140.f), false, false});
			Out.Add({FVector(206.f, 64.f, 0.f), FVector(30.f, 30.f, 140.f), false, false});
			Out.Add({FVector(64.f, 206.f, 0.f), FVector(30.f, 30.f, 140.f), false, false});
			Out.Add({FVector(206.f, 206.f, 0.f), FVector(30.f, 30.f, 140.f), false, false});
			Out.Add({FVector(0.f, 0.f, 140.f), FVector(300.f, 300.f, 400.f), true, true});
			break;
		case EFRRooftopPropType::BillboardFrame:
			// 낮은 기둥 위 패널. 패널 아래를 50cm로 낮게 둬야 벽 달리기의 발 높이 판정에 걸린다.
			Out.Add({FVector(0.f, 0.f, 0.f), FVector(30.f, 30.f, 50.f), false, false});
			Out.Add({FVector(970.f, 0.f, 0.f), FVector(30.f, 30.f, 50.f), false, false});
			Out.Add({FVector(0.f, 0.f, 50.f), FVector(1000.f, 20.f, 400.f), true, true});
			break;
		// 꾸밈: 작은 물건이라 벽 동작이 붙으면 어색하므로 모두 막는다. 허들이 나와야 하는 화분대만 Traversable.
		case EFRRooftopPropType::Planter:
			Box(FVector(60.f, 60.f, 60.f), false, false);
			break;
		case EFRRooftopPropType::PlanterBox:
			Box(FVector(200.f, 50.f, 75.f), true, false);
			break;
		// 천창은 캐릭터가 올라설 수 있는 높이(45cm 이하)라 그냥 밟고 지나간다.
		case EFRRooftopPropType::Skylight:
			Box(FVector(150.f, 100.f, 40.f), false, false);
			break;
		case EFRRooftopPropType::RoofHatch:
			Box(FVector(100.f, 100.f, 60.f), false, false);
			break;
		case EFRRooftopPropType::VentPipe:
			Box(FVector(30.f, 30.f, 120.f), false, false);
			break;
		case EFRRooftopPropType::ClotheslinePosts:
			Out.Add({FVector(0.f, 0.f, 0.f), FVector(10.f, 10.f, 200.f), false, false});
			Out.Add({FVector(390.f, 0.f, 0.f), FVector(10.f, 10.f, 200.f), false, false});
			break;
		case EFRRooftopPropType::ExhaustFan:
			Box(FVector(100.f, 100.f, 80.f), false, false);
			break;
		// 경사로는 크기가 "수평 거리 x 폭 x 오르는 높이"를 뜻한다. 실제 판자 배치는 OnConstruction에서 기울여 만든다.
		case EFRRooftopPropType::Ramp:
			Box(FVector(600.f, 200.f, 300.f), false, false);
			break;
		default:
			break;
		}
	}

	FVector GetBounds(const FPartList& Parts)
	{
		FVector Max = FVector::ZeroVector;
		for (const FPart& Part : Parts)
		{
			Max = Max.ComponentMax(Part.Offset + Part.Size);
		}
		return Max;
	}

	/** 조각 목록을 Traversable(자식 액터)과 일반(충돌 상자 인스턴스)으로 나눈다. 순서는 유지한다. */
	void SplitParts(const FPartList& All, FPartList& OutTraversable, FPartList& OutSolid)
	{
		for (const FPart& Part : All)
		{
			(Part.bTraversable ? OutTraversable : OutSolid).Add(Part);
		}
	}

	void ApplyTagsToParts(const TArray<TObjectPtr<UChildActorComponent>>& Parts, const FPartList& TraversableParts)
	{
		const FName& NoWallTag = FRTags::NoWallRun();
		for (int32 Index = 0; Index < Parts.Num() && Index < TraversableParts.Num(); ++Index)
		{
			AActor* Child = IsValid(Parts[Index]) ? Parts[Index]->GetChildActor() : nullptr;
			if (!IsValid(Child))
			{
				continue;
			}
			if (TraversableParts[Index].bAllowWallAction)
			{
				Child->Tags.Remove(NoWallTag);
			}
			else
			{
				Child->Tags.AddUnique(NoWallTag);
			}
		}
	}

	/** 일반 조각 충돌 상자 ISM 설정. 예전 LevelBlock 조각과 같은 충돌(BlockAllDynamic, 밟고 올라설 수 있음). */
	void SetupSolidPieces(UInstancedStaticMeshComponent* Pieces)
	{
		Pieces->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
		Pieces->SetCanEverAffectNavigation(false);
	}
}

AFRRooftopProp::AFRRooftopProp()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Parts.Reserve(FRRooftopProp::MaxTraversableParts);
	for (int32 Index = 0; Index < FRRooftopProp::MaxTraversableParts; ++Index)
	{
		UChildActorComponent* Part =
			CreateDefaultSubobject<UChildActorComponent>(*FString::Printf(TEXT("Part%d"), Index));
		Part->SetupAttachment(Root);
		Parts.Add(Part);
	}

	SolidPieces = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SolidPieces"));
	SolidPieces->SetupAttachment(Root);
	FRRooftopProp::SetupSolidPieces(SolidPieces);
	SolidPiecesNoWall = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SolidPiecesNoWall"));
	SolidPiecesNoWall->SetupAttachment(Root);
	FRRooftopProp::SetupSolidPieces(SolidPiecesNoWall);
	// 벽 동작 판정(UFRCharacterMovementComponent)이 맞은 컴포넌트의 태그도 본다.
	SolidPiecesNoWall->ComponentTags.Add(FRTags::NoWallRun());

	SolidPieceMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FRRooftopProp::DefaultSolidMesh));
	TraversableBlockClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRRooftopProp::DefaultTraversableClass));
	VisualSet = TSoftObjectPtr<UFRPropVisualSet>(FSoftObjectPath(FRRooftopProp::DefaultVisualSet));

	VisualMeshes.Reserve(FRRooftopProp::MaxVisualPieces);
	for (int32 Index = 0; Index < FRRooftopProp::MaxVisualPieces; ++Index)
	{
		UInstancedStaticMeshComponent* Visual =
			CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Visual%d"), Index));
		Visual->SetupAttachment(Root);
		// 보이기만 한다. 충돌·Traversal 판정은 블록 조각이 맡는다.
		Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Visual->SetCanEverAffectNavigation(false);
		VisualMeshes.Add(Visual);
	}
}

FName AFRRooftopProp::GetEffectiveVisualKey() const
{
	if (!VisualKey.IsNone())
	{
		return VisualKey;
	}
	// enum class 이름은 "EFRRooftopPropType::ACUnit" 형태일 수 있어 마지막 부분만 쓴다.
	FString Name = StaticEnum<EFRRooftopPropType>()->GetNameStringByValue(static_cast<int64>(PropType));
	int32 Separator = INDEX_NONE;
	if (Name.FindLastChar(TEXT(':'), Separator))
	{
		Name.RightChopInline(Separator + 1);
	}
	return FName(*Name);
}

bool AFRRooftopProp::HasVisual() const
{
	for (const UInstancedStaticMeshComponent* Visual : VisualMeshes)
	{
		if (IsValid(Visual) && Visual->GetInstanceCount() > 0)
		{
			return true;
		}
	}
	return false;
}

bool AFRRooftopProp::BuildVisual(const FVector& PropSize)
{
	for (UInstancedStaticMeshComponent* Visual : VisualMeshes)
	{
		Visual->ClearInstances();
	}

	const FName Key = GetEffectiveVisualKey();
	const UFRPropVisualSet* Set = Key == FRRooftopProp::VisualOffKey ? nullptr : VisualSet.LoadSynchronous();
	const FFRPropVisualEntry* Entry = IsValid(Set) ? Set->Entries.Find(Key) : nullptr;
	if (!Entry || Entry->Variants.IsEmpty())
	{
		return false;
	}
	// 같은 오브젝트는 다시 조립해도 같은 후보가 나오도록 이름으로 고른다.
	const FFRPropVisualVariant& Variant = Entry->Variants[GetTypeHash(GetFName()) % Entry->Variants.Num()];

	bool bPlaced = false;
	for (int32 Index = 0; Index < Variant.Pieces.Num() && Index < VisualMeshes.Num(); ++Index)
	{
		const FFRPropVisualPiece& Piece = Variant.Pieces[Index];
		UStaticMesh* Mesh = Piece.Mesh.LoadSynchronous();
		if (!IsValid(Mesh))
		{
			UE_LOG(
				LogFR, Warning, TEXT("%s: 겉모습 메시를 불러오지 못했습니다 (%s)"), *GetName(), *Piece.Mesh.ToString());
			continue;
		}
		UInstancedStaticMeshComponent* Visual = VisualMeshes[Index];
		Visual->SetStaticMesh(Mesh);
		Visual->EmptyOverrideMaterials();
		if (UMaterialInterface* Material = Piece.MaterialOverride.LoadSynchronous())
		{
			for (int32 Slot = 0; Slot < Visual->GetNumMaterials(); ++Slot)
			{
				Visual->SetMaterial(Slot, Material);
			}
		}

		const FVector TargetMin = Piece.BoxMin * PropSize;
		const FVector Target = (Piece.BoxMax - Piece.BoxMin) * PropSize;
		const FQuat Rotation = Piece.Rotation.Quaternion();
		const FBox MeshBox = Mesh->GetBoundingBox();
		// 메시를 돌린 뒤의 크기 (90도 단위 회전을 전제로 한다).
		const FVector Rotated =
			MeshBox.TransformBy(FTransform(Rotation)).GetSize().ComponentMax(FVector(FRRooftopProp::MinMeshExtent));

		const int32 Count = Piece.bTileAlongX ? FMath::Max(1, FMath::RoundToInt(Target.X / Rotated.X)) : 1;
		const FVector Cell(Target.X / Count, Target.Y, Target.Z);
		FVector WorldScale = Cell / Rotated;
		FVector Inset = FVector::ZeroVector;
		if (Piece.Fit == EFRPropVisualFit::Uniform)
		{
			const float Uniform = WorldScale.GetMin();
			WorldScale = FVector(Uniform);
			const FVector Placed = Rotated * Uniform;
			Inset = FVector((Cell.X - Placed.X) * 0.5f, (Cell.Y - Placed.Y) * 0.5f, 0.f);
		}
		// 회전 전(메시 축 기준) 배율로 바꾼다.
		const FVector LocalScale = Rotation.UnrotateVector(WorldScale).GetAbs();
		const FTransform Shape(Rotation, FVector::ZeroVector, LocalScale);
		const FVector ShapeMin = MeshBox.TransformBy(Shape).Min;
		for (int32 Step = 0; Step < Count; ++Step)
		{
			const FVector DesiredMin = TargetMin + Inset + FVector(Cell.X * Step, 0.f, 0.f);
			Visual->AddInstance(FTransform(Rotation, DesiredMin - ShapeMin, LocalScale), false);
		}
		bPlaced = true;
	}
	return bPlaced;
}

FVector AFRRooftopProp::GetPropSize() const
{
	if (PropType == EFRRooftopPropType::Custom)
	{
		return CustomSize;
	}
	FRRooftopProp::FPartList DefaultParts;
	FRRooftopProp::GetDefaultParts(PropType, DefaultParts);
	const FVector Default = FRRooftopProp::GetBounds(DefaultParts);
	return FVector(SizeOverride.X > 0.f ? SizeOverride.X : Default.X, SizeOverride.Y > 0.f ? SizeOverride.Y : Default.Y,
		SizeOverride.Z > 0.f ? SizeOverride.Z : Default.Z);
}

void AFRRooftopProp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	UClass* TraversableClass = TraversableBlockClass.LoadSynchronous();
	UStaticMesh* PieceMesh = SolidPieceMesh.LoadSynchronous();
	if (!TraversableClass || !IsValid(PieceMesh))
	{
		return;
	}
	for (UInstancedStaticMeshComponent* Pieces : {SolidPieces.Get(), SolidPiecesNoWall.Get()})
	{
		if (Pieces->GetStaticMesh() != PieceMesh)
		{
			Pieces->SetStaticMesh(PieceMesh);
		}
		Pieces->ClearInstances();
	}

	FRRooftopProp::FPartList PartList;
	FVector Size = FVector::ZeroVector;
	FVector Scale = FVector::OneVector;
	if (PropType == EFRRooftopPropType::Custom)
	{
		Size = CustomSize;
		PartList.Add(
			{FVector::ZeroVector, CustomSize.ComponentMax(FVector(1.f)), bCustomTraversable, bCustomAllowWallAction});
	}
	else
	{
		FRRooftopProp::GetDefaultParts(PropType, PartList);
		const FVector Default = FRRooftopProp::GetBounds(PartList);
		Size = FVector(SizeOverride.X > 0.f ? SizeOverride.X : Default.X,
			SizeOverride.Y > 0.f ? SizeOverride.Y : Default.Y, SizeOverride.Z > 0.f ? SizeOverride.Z : Default.Z);
		Scale = FVector(Default.X > 0.f ? Size.X / Default.X : 1.f, Default.Y > 0.f ? Size.Y / Default.Y : 1.f,
			Default.Z > 0.f ? Size.Z / Default.Z : 1.f);
	}

	FRRooftopProp::FPartList TraversableParts;
	FRRooftopProp::FPartList SolidParts;
	if (PropType == EFRRooftopPropType::Ramp)
	{
		SetupRamp(Size);
	}
	else
	{
		FRRooftopProp::SplitParts(PartList, TraversableParts, SolidParts);
		ensureMsgf(TraversableParts.Num() <= Parts.Num(), TEXT("%s: Traversable 조각 %d개가 자리 %d개보다 많습니다"),
			*GetName(), TraversableParts.Num(), Parts.Num());
		for (const FRRooftopProp::FPart& Part : SolidParts)
		{
			AddSolidPiece(
				FTransform(FQuat::Identity, Part.Offset * Scale, Part.Size * Scale / FRRooftopProp::BlockUnit),
				Part.bAllowWallAction);
		}
	}

	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		UChildActorComponent* Component = Parts[Index];
		if (!IsValid(Component))
		{
			continue;
		}
		if (!TraversableParts.IsValidIndex(Index))
		{
			Component->SetChildActorClass(nullptr);
			continue;
		}
		const FRRooftopProp::FPart& Part = TraversableParts[Index];
		// 같은 클래스면 다시 만들지 않는다 (액터 재생성은 느리고 에디터 선택이 풀린다).
		if (Component->GetChildActorClass() != TraversableClass)
		{
			Component->SetChildActorClass(TraversableClass);
		}
		Component->SetRelativeLocationAndRotation(Part.Offset * Scale, FRotator::ZeroRotator);
		Component->SetRelativeScale3D(Part.Size * Scale / FRRooftopProp::BlockUnit);
	}
	FRRooftopProp::ApplyTagsToParts(Parts, TraversableParts);
	BuildVisual(Size);
	ApplySurfaceMaterial();
}

void AFRRooftopProp::AddSolidPiece(const FTransform& Box, bool bAllowWallAction)
{
	(bAllowWallAction ? SolidPieces : SolidPiecesNoWall)->AddInstance(Box, false);
}

void AFRRooftopProp::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	ApplySurfaceMaterial();
}

void AFRRooftopProp::ApplySurfaceMaterial() const
{
	// 겉모습 메시가 있으면 블록 조각은 보이지 않게만 한다 (충돌·Traversal 판정은 그대로).
	// 숨길 블록에는 SetMaterial을 생략해 대량 프롭 로드·PIE 시작 시 불필요한 렌더 상태 갱신을 줄인다.
	const bool bShowBlocks = !HasVisual();
	for (UInstancedStaticMeshComponent* Pieces : {SolidPieces.Get(), SolidPiecesNoWall.Get()})
	{
		if (!IsValid(Pieces))
		{
			continue;
		}
		const bool bShow = bShowBlocks && Pieces->GetInstanceCount() > 0;
		if (Pieces->IsVisible() != bShow)
		{
			Pieces->SetVisibility(bShow);
		}
		if (bShow && IsValid(SurfaceMaterial) && Pieces->GetMaterial(0) != SurfaceMaterial)
		{
			Pieces->SetMaterial(0, SurfaceMaterial);
		}
	}
	for (const UChildActorComponent* Part : Parts)
	{
		if (bShowBlocks)
		{
			FRSurfaceMaterial::ApplyToChild(Part, SurfaceMaterial);
		}
		const AActor* Child = IsValid(Part) ? Part->GetChildActor() : nullptr;
		if (!IsValid(Child))
		{
			continue;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Child);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh->IsVisible() != bShowBlocks)
			{
				Mesh->SetVisibility(bShowBlocks);
			}
		}
		if (!bShowBlocks)
		{
			TInlineComponentArray<UTextRenderComponent*> Texts(Child);
			for (UTextRenderComponent* Text : Texts)
			{
				if (Text->IsVisible())
				{
					Text->SetVisibility(false);
				}
			}
		}
	}
}

void AFRRooftopProp::SetupRamp(const FVector& Size)
{
	// 윗면이 (0, ·, 0)에서 시작해 (수평 거리, ·, 높이)에서 끝나도록 판자를 기울인다. 상자 기준점은 아래 모서리라서
	// 두께만큼 기울어진 방향으로 기준점을 옮긴다.
	const float Run = FMath::Max(Size.X, 1.f);
	const float Rise = FMath::Max(Size.Z, 0.f);
	const float AngleRad = FMath::Atan2(Rise, Run);
	const float AngleDeg = FMath::RadiansToDegrees(AngleRad);
	if (AngleDeg > FRRooftopProp::RampWarnAngleDeg)
	{
		UE_LOG(LogFR, Warning, TEXT("%s: 경사로 기울기 %.1f도가 권장값(%.0f도)을 넘습니다. 수평 거리를 늘리세요."),
			*GetName(), AngleDeg, FRRooftopProp::RampWarnAngleDeg);
	}
	const float Length = FMath::Sqrt(Run * Run + Rise * Rise);
	const float Thickness = FRRooftopProp::RampThickness;

	// 판자와 받침 모두 벽 동작을 막는다.
	AddSolidPiece(FTransform(FRotator(AngleDeg, 0.f, 0.f),
					  FVector(Thickness * FMath::Sin(AngleRad), 0.f, -Thickness * FMath::Cos(AngleRad)),
					  FVector(Length, Size.Y, Thickness) / FRRooftopProp::BlockUnit),
		false);
	// 판자 아래 계단식 받침. 판자 밑이 비어 있으면 옆에서 들어가 높은 쪽 끝에 갇힌다 (Course01 PIE에서 확인).
	// 받침 i는 판자 길이의 i/N 지점부터 끝까지, 그 지점의 판자 아래면 높이만큼 채운다.
	for (int32 Step = 1; Step <= FRRooftopProp::RampSupportSteps; ++Step)
	{
		const float Fraction = static_cast<float>(Step) / (FRRooftopProp::RampSupportSteps + 1);
		const float SupportHeight = FMath::Max(Rise * Fraction - Thickness, 1.f);
		AddSolidPiece(FTransform(FQuat::Identity, FVector(Run * Fraction, 0.f, 0.f),
						  FVector(Run * (1.f - Fraction), Size.Y, SupportHeight) / FRRooftopProp::BlockUnit),
			false);
	}
}

void AFRRooftopProp::BeginPlay()
{
	Super::BeginPlay();
	ApplyPartTags();
	ApplySurfaceMaterial();
}

void AFRRooftopProp::ApplyPartTags() const
{
	FRRooftopProp::FPartList PartList;
	if (PropType == EFRRooftopPropType::Custom)
	{
		PartList.Add({FVector::ZeroVector, CustomSize, bCustomTraversable, bCustomAllowWallAction});
	}
	else if (PropType != EFRRooftopPropType::Ramp)
	{
		FRRooftopProp::GetDefaultParts(PropType, PartList);
	}
	FRRooftopProp::FPartList TraversableParts;
	FRRooftopProp::FPartList SolidParts;
	FRRooftopProp::SplitParts(PartList, TraversableParts, SolidParts);
	FRRooftopProp::ApplyTagsToParts(Parts, TraversableParts);
}
