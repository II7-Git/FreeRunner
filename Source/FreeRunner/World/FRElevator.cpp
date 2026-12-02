// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRElevator.h"
#include "Character/FRRunnerCharacter.h"
#include "Core/FRLogChannels.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace FRElevator
{
	/** 엔진 기본 상자 메시. 한 변 100cm, 기준점은 가운데. */
	const TCHAR* CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
	constexpr float CubeSize = 100.f;
	/** 발판 두께 (cm). 윗면이 정류장 높이가 되도록 아래로 내려 둔다. */
	constexpr float PlatformThickness = 20.f;
	/** 버튼 두께와, 눌렸을 때 / 누를 수 있을 때 바닥 위로 나온 높이 (cm). */
	constexpr float ButtonThickness = 10.f;
	constexpr float ButtonRaisedTop = 8.f;
	constexpr float ButtonPressedTop = 2.f;
	/** 버튼 위 겹침 상자 높이 (cm). 발이 버튼에 닿으면 겹치도록 캡슐 아래쪽만 덮는다. */
	constexpr float TriggerHeight = 60.f;
	/** 너무 짧은 거리라도 이 시간 (초)보다는 천천히 움직인다. */
	constexpr float MinMoveDuration = 0.5f;
	/** 벽 동작 제외 태그. UFRCharacterMovementComponent::NoWallRunTag 기본값과 같아야 한다. */
	const FName NoWallActionTag(TEXT("NoWallRun"));

	void SetupTrigger(UBoxComponent* Box)
	{
		Box->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		Box->SetGenerateOverlapEvents(true);
	}

	void SetupButtonMesh(UStaticMeshComponent* Mesh, UStaticMesh* Cube)
	{
		Mesh->SetStaticMesh(Cube);
		// 보이기만 한다. 밟는 판정은 겹침 상자가, 발을 받치는 것은 발판·지붕이 맡는다.
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetMobility(EComponentMobility::Movable);
	}
}

AFRElevator::AFRElevator()
{
	// 이동하는 동안에만 켠다.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Tags.Add(FRElevator::NoWallActionTag);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(FRElevator::CubeMeshPath);
	UStaticMesh* Cube = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Carriage = CreateDefaultSubobject<USceneComponent>(TEXT("Carriage"));
	Carriage->SetupAttachment(Root);
	Carriage->SetMobility(EComponentMobility::Movable);

	Platform = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Platform"));
	Platform->SetupAttachment(Carriage);
	Platform->SetStaticMesh(Cube);
	Platform->SetMobility(EComponentMobility::Movable);
	Platform->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);

	PlatformButton = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatformButton"));
	PlatformButton->SetupAttachment(Carriage);
	FRElevator::SetupButtonMesh(PlatformButton, Cube);

	PlatformButtonTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("PlatformButtonTrigger"));
	PlatformButtonTrigger->SetupAttachment(Carriage);
	FRElevator::SetupTrigger(PlatformButtonTrigger);

	BottomCallButton = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BottomCallButton"));
	BottomCallButton->SetupAttachment(Root);
	FRElevator::SetupButtonMesh(BottomCallButton, Cube);

	BottomCallTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("BottomCallTrigger"));
	BottomCallTrigger->SetupAttachment(Root);
	FRElevator::SetupTrigger(BottomCallTrigger);

	TopCallButton = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopCallButton"));
	TopCallButton->SetupAttachment(Root);
	FRElevator::SetupButtonMesh(TopCallButton, Cube);

	TopCallTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("TopCallTrigger"));
	TopCallTrigger->SetupAttachment(Root);
	FRElevator::SetupTrigger(TopCallTrigger);
}

void AFRElevator::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const float Unit = FRElevator::CubeSize;
	Platform->SetRelativeLocation(FVector(0.f, 0.f, -FRElevator::PlatformThickness * 0.5f));
	Platform->SetRelativeScale3D(
		FVector(PlatformSize.X / Unit, PlatformSize.Y / Unit, FRElevator::PlatformThickness / Unit));

	const FVector ButtonScale(ButtonSize / Unit, ButtonSize / Unit, FRElevator::ButtonThickness / Unit);
	const FVector TriggerExtent(ButtonSize * 0.5f, ButtonSize * 0.5f, FRElevator::TriggerHeight * 0.5f);
	PlatformButton->SetRelativeScale3D(ButtonScale);
	BottomCallButton->SetRelativeScale3D(ButtonScale);
	TopCallButton->SetRelativeScale3D(ButtonScale);
	PlatformButtonTrigger->SetBoxExtent(TriggerExtent);
	BottomCallTrigger->SetBoxExtent(TriggerExtent);
	TopCallTrigger->SetBoxExtent(TriggerExtent);
	PlatformButtonTrigger->SetRelativeLocation(FVector(0.f, 0.f, TriggerExtent.Z));
	BottomCallTrigger->SetRelativeLocation(BottomCallButtonOffset + FVector(0.f, 0.f, TriggerExtent.Z));
	TopCallTrigger->SetRelativeLocation(TopCallButtonOffset + FVector(0.f, 0.f, TriggerExtent.Z));

	State = bStartAtTop ? EFRElevatorState::AtTop : EFRElevatorState::AtBottom;
	Carriage->SetRelativeLocation(bStartAtTop ? TopStopOffset : FVector::ZeroVector);
	UpdateButtonVisuals();
}

void AFRElevator::BeginPlay()
{
	Super::BeginPlay();
	PlatformButtonTrigger->OnComponentBeginOverlap.AddDynamic(this, &AFRElevator::HandlePlatformButton);
	BottomCallTrigger->OnComponentBeginOverlap.AddDynamic(this, &AFRElevator::HandleBottomCallButton);
	TopCallTrigger->OnComponentBeginOverlap.AddDynamic(this, &AFRElevator::HandleTopCallButton);
}

void AFRElevator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	PlatformButtonTrigger->OnComponentBeginOverlap.RemoveDynamic(this, &AFRElevator::HandlePlatformButton);
	BottomCallTrigger->OnComponentBeginOverlap.RemoveDynamic(this, &AFRElevator::HandleBottomCallButton);
	TopCallTrigger->OnComponentBeginOverlap.RemoveDynamic(this, &AFRElevator::HandleTopCallButton);
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DepartTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool AFRElevator::IsRunner(const AActor* Actor)
{
	return IsValid(Actor) && Actor->IsA<AFRRunnerCharacter>();
}

void AFRElevator::HandlePlatformButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!IsRunner(OtherActor) || !IsIdle())
	{
		return;
	}
	bDeparting = true;
	UpdateButtonVisuals();
	GetWorldTimerManager().SetTimer(DepartTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Depart(); }),
		FMath::Max(DepartDelay, KINDA_SMALL_NUMBER), false);
}

void AFRElevator::HandleBottomCallButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsRunner(OtherActor))
	{
		RequestMoveTo(false);
	}
}

void AFRElevator::HandleTopCallButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsRunner(OtherActor))
	{
		RequestMoveTo(true);
	}
}

void AFRElevator::Depart()
{
	bDeparting = false;
	RequestMoveTo(State == EFRElevatorState::AtBottom);
}

bool AFRElevator::RequestMoveTo(bool bToTop)
{
	if (!IsIdle() || (bToTop ? State == EFRElevatorState::AtTop : State == EFRElevatorState::AtBottom))
	{
		return false;
	}
	MoveFrom = Carriage->GetRelativeLocation();
	MoveTo = bToTop ? TopStopOffset : FVector::ZeroVector;
	MoveDuration = FMath::Max(FVector::Distance(MoveFrom, MoveTo) / TravelSpeed, FRElevator::MinMoveDuration);
	MoveElapsed = 0.f;
	SetState(bToTop ? EFRElevatorState::MovingUp : EFRElevatorState::MovingDown);
	SetActorTickEnabled(true);
	UE_LOG(LogFRGameplay, Verbose, TEXT("%s: %s (%.1f초)"), *GetName(),
		bToTop ? TEXT("위로 출발") : TEXT("아래로 출발"), MoveDuration);
	return true;
}

void AFRElevator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	MoveElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(MoveElapsed / MoveDuration, 0.f, 1.f);
	// 처음과 끝을 부드럽게 (smoothstep).
	const float Eased = Alpha * Alpha * (3.f - 2.f * Alpha);
	Carriage->SetRelativeLocation(FMath::Lerp(MoveFrom, MoveTo, Eased));

	if (Alpha >= 1.f)
	{
		SetActorTickEnabled(false);
		SetState(State == EFRElevatorState::MovingUp ? EFRElevatorState::AtTop : EFRElevatorState::AtBottom);
	}
}

void AFRElevator::SetState(EFRElevatorState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	UpdateButtonVisuals();
	OnStateChanged.Broadcast(State);
}

void AFRElevator::UpdateButtonVisuals()
{
	// 버튼 기준점은 가운데라 두께의 절반만큼 내려 놓으면 윗면이 바닥에서 Top만큼 나온다.
	auto Place = [](UStaticMeshComponent* Mesh, const FVector& Base, bool bRaised)
	{
		const float Top = bRaised ? FRElevator::ButtonRaisedTop : FRElevator::ButtonPressedTop;
		Mesh->SetRelativeLocation(Base + FVector(0.f, 0.f, Top - FRElevator::ButtonThickness * 0.5f));
	};
	Place(PlatformButton, FVector::ZeroVector, IsIdle());
	Place(BottomCallButton, BottomCallButtonOffset, IsIdle() && State == EFRElevatorState::AtTop);
	Place(TopCallButton, TopCallButtonOffset, IsIdle() && State == EFRElevatorState::AtBottom);
}
