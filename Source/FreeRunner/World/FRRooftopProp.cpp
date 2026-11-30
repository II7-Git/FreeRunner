// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRRooftopProp.h"
#include "Components/ChildActorComponent.h"

namespace FRRooftopProp
{
	/** 샘플 블록 한 칸의 크기 (cm). 블록 액터 스케일 1 = 100cm, 기준점은 모서리. */
	constexpr float BlockUnit = 100.f;
	/** 한 오브젝트의 최대 조각 수. 물탱크(다리 4 + 탱크)가 가장 많다. */
	constexpr int32 MaxParts = 6;
	/** 벽 동작을 막는 태그. UFRCharacterMovementComponent::NoWallRunTag 기본값과 같아야 한다. */
	const FName NoWallActionTag(TEXT("NoWallRun"));
	const TCHAR* DefaultSolidClass = TEXT("/Game/Levels/LevelPrototyping/LevelBlock.LevelBlock_C");
	const TCHAR* DefaultTraversableClass = TEXT("/Game/Levels/LevelPrototyping/LevelBlock_Traversable.LevelBlock_Traversable_C");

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
		{
			Out.Add({ FVector::ZeroVector, Size, bTraversable, bWall });
		};
		switch (Type)
		{
		case EFRRooftopPropType::ACUnit:		Box(FVector(200.f, 120.f, 130.f)); break;
		case EFRRooftopPropType::MaterialPile:	Box(FVector(200.f, 150.f, 120.f)); break;
		case EFRRooftopPropType::LowWall:		Box(FVector(300.f, 20.f, 100.f)); break;
		case EFRRooftopPropType::RoofBench:		Box(FVector(200.f, 50.f, 75.f)); break;
		case EFRRooftopPropType::Stairhouse:	Box(FVector(400.f, 300.f, 350.f)); break;
		case EFRRooftopPropType::MachineRoom:	Box(FVector(600.f, 400.f, 450.f)); break;
		case EFRRooftopPropType::ScaffoldTier:	Box(FVector(300.f, 150.f, 200.f)); break;
		case EFRRooftopPropType::Chimney:		Box(FVector(80.f, 80.f, 180.f), false, false); break;
		case EFRRooftopPropType::PlywoodWall:	Box(FVector(800.f, 20.f, 350.f)); break;
		case EFRRooftopPropType::Duct:
			// 받침 두 개 위에 덕트. 아래 틈 140cm로 슬라이딩해서 지나간다.
			Out.Add({ FVector(0.f, 0.f, 0.f), FVector(30.f, 80.f, 140.f), false, false });
			Out.Add({ FVector(370.f, 0.f, 0.f), FVector(30.f, 80.f, 140.f), false, false });
			Out.Add({ FVector(0.f, 0.f, 140.f), FVector(400.f, 80.f, 60.f), false, false });
			break;
		case EFRRooftopPropType::WaterTank:
			// 다리 네 개 위에 탱크. 다리 사이 140cm로 슬라이딩해서 지나간다.
			Out.Add({ FVector(0.f, 0.f, 0.f), FVector(30.f, 30.f, 140.f), false, false });
			Out.Add({ FVector(270.f, 0.f, 0.f), FVector(30.f, 30.f, 140.f), false, false });
			Out.Add({ FVector(0.f, 270.f, 0.f), FVector(30.f, 30.f, 140.f), false, false });
			Out.Add({ FVector(270.f, 270.f, 0.f), FVector(30.f, 30.f, 140.f), false, false });
			Out.Add({ FVector(0.f, 0.f, 140.f), FVector(300.f, 300.f, 400.f), true, true });
			break;
		case EFRRooftopPropType::BillboardFrame:
			// 낮은 기둥 위 패널. 패널 아래를 50cm로 낮게 둬야 벽 달리기의 발 높이 판정에 걸린다.
			Out.Add({ FVector(0.f, 0.f, 0.f), FVector(30.f, 30.f, 50.f), false, false });
			Out.Add({ FVector(970.f, 0.f, 0.f), FVector(30.f, 30.f, 50.f), false, false });
			Out.Add({ FVector(0.f, 0.f, 50.f), FVector(1000.f, 20.f, 400.f), true, true });
			break;
		// 꾸밈: 작은 물건이라 벽 동작이 붙으면 어색하므로 모두 막는다. 허들이 나와야 하는 화분대만 Traversable.
		case EFRRooftopPropType::Planter:		Box(FVector(60.f, 60.f, 60.f), false, false); break;
		case EFRRooftopPropType::PlanterBox:	Box(FVector(200.f, 50.f, 75.f), true, false); break;
		// 천창은 캐릭터가 올라설 수 있는 높이(45cm 이하)라 그냥 밟고 지나간다.
		case EFRRooftopPropType::Skylight:		Box(FVector(150.f, 100.f, 40.f), false, false); break;
		case EFRRooftopPropType::RoofHatch:		Box(FVector(100.f, 100.f, 60.f), false, false); break;
		case EFRRooftopPropType::VentPipe:		Box(FVector(30.f, 30.f, 120.f), false, false); break;
		case EFRRooftopPropType::ClotheslinePosts:
			Out.Add({ FVector(0.f, 0.f, 0.f), FVector(10.f, 10.f, 200.f), false, false });
			Out.Add({ FVector(390.f, 0.f, 0.f), FVector(10.f, 10.f, 200.f), false, false });
			break;
		case EFRRooftopPropType::ExhaustFan:	Box(FVector(100.f, 100.f, 80.f), false, false); break;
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
}

AFRRooftopProp::AFRRooftopProp()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Parts.Reserve(FRRooftopProp::MaxParts);
	for (int32 Index = 0; Index < FRRooftopProp::MaxParts; ++Index)
	{
		UChildActorComponent* Part = CreateDefaultSubobject<UChildActorComponent>(*FString::Printf(TEXT("Part%d"), Index));
		Part->SetupAttachment(Root);
		Parts.Add(Part);
	}

	SolidBlockClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRRooftopProp::DefaultSolidClass));
	TraversableBlockClass = TSoftClassPtr<AActor>(FSoftObjectPath(FRRooftopProp::DefaultTraversableClass));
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
	return FVector(SizeOverride.X > 0.f ? SizeOverride.X : Default.X, SizeOverride.Y > 0.f ? SizeOverride.Y : Default.Y, SizeOverride.Z > 0.f ? SizeOverride.Z : Default.Z);
}

void AFRRooftopProp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	UClass* SolidClass = SolidBlockClass.LoadSynchronous();
	UClass* TraversableClass = TraversableBlockClass.LoadSynchronous();
	if (!SolidClass || !TraversableClass)
	{
		return;
	}

	FRRooftopProp::FPartList PartList;
	FVector Scale = FVector::OneVector;
	if (PropType == EFRRooftopPropType::Custom)
	{
		PartList.Add({ FVector::ZeroVector, CustomSize.ComponentMax(FVector(1.f)), bCustomTraversable, bCustomAllowWallAction });
	}
	else
	{
		FRRooftopProp::GetDefaultParts(PropType, PartList);
		const FVector Default = FRRooftopProp::GetBounds(PartList);
		const FVector Size = GetPropSize();
		Scale = FVector(Default.X > 0.f ? Size.X / Default.X : 1.f, Default.Y > 0.f ? Size.Y / Default.Y : 1.f, Default.Z > 0.f ? Size.Z / Default.Z : 1.f);
	}

	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		UChildActorComponent* Component = Parts[Index];
		if (!PartList.IsValidIndex(Index))
		{
			Component->SetChildActorClass(nullptr);
			continue;
		}
		const FRRooftopProp::FPart& Part = PartList[Index];
		UClass* BlockClass = Part.bTraversable ? TraversableClass : SolidClass;
		// 같은 클래스면 다시 만들지 않는다 (액터 재생성은 느리고 에디터 선택이 풀린다).
		if (Component->GetChildActorClass() != BlockClass)
		{
			Component->SetChildActorClass(BlockClass);
		}
		Component->SetRelativeLocation(Part.Offset * Scale);
		Component->SetRelativeScale3D(Part.Size * Scale / FRRooftopProp::BlockUnit);
	}
	ApplyPartTags();
}

void AFRRooftopProp::BeginPlay()
{
	Super::BeginPlay();
	ApplyPartTags();
}

void AFRRooftopProp::ApplyPartTags() const
{
	FRRooftopProp::FPartList PartList;
	if (PropType == EFRRooftopPropType::Custom)
	{
		PartList.Add({ FVector::ZeroVector, CustomSize, bCustomTraversable, bCustomAllowWallAction });
	}
	else
	{
		FRRooftopProp::GetDefaultParts(PropType, PartList);
	}
	for (int32 Index = 0; Index < Parts.Num() && Index < PartList.Num(); ++Index)
	{
		AActor* Child = Parts[Index]->GetChildActor();
		if (!IsValid(Child))
		{
			continue;
		}
		if (PartList[Index].bAllowWallAction)
		{
			Child->Tags.Remove(FRRooftopProp::NoWallActionTag);
		}
		else
		{
			Child->Tags.AddUnique(FRRooftopProp::NoWallActionTag);
		}
	}
}
