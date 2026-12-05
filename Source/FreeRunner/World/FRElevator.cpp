// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/FRElevator.h"
#include "Character/FRRunnerCharacter.h"
#include "Core/FRLogChannels.h"
#include "Core/FRSoundSet.h"
#include "Components/AudioComponent.h"
#include "Core/FRTypes.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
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
	constexpr float ButtonPressedTop = 3.f;
	/** 버튼 받침판 두께 (cm)와 버튼 대비 크기. 눌린 버튼 윗면이 받침판보다 살짝 나온다. */
	constexpr float ButtonBaseThickness = 2.f;
	constexpr float ButtonBaseScale = 1.5f;
	/** 겉모습 재질 기본값. 엘리베이터는 위아래로만 움직여, 월드 정렬 재질의 윗면(XY 투영)이 미끄러지지 않는다. */
	const TCHAR* PlatformMaterialPath = TEXT("/Game/FreeRunner/Materials/MI_FR_MetalGrating.MI_FR_MetalGrating");
	const TCHAR* FrameMaterialPath = TEXT("/Game/FreeRunner/Materials/MI_FR_CraneYellow.MI_FR_CraneYellow");
	const TCHAR* ButtonBaseMaterialPath = TEXT("/Game/FreeRunner/Materials/MI_FR_DarkMetal.MI_FR_DarkMetal");
	const TCHAR* ButtonMaterialPath = TEXT("/Game/FreeRunner/Materials/M_FR_ElevatorButton.M_FR_ElevatorButton");
	/** 버튼 재질 파라미터 이름. */
	const FName ButtonColorParam(TEXT("Color"));
	const FName ButtonIntensityParam(TEXT("Intensity"));
	/** 버튼 위 겹침 상자 높이 (cm). 발이 버튼에 닿으면 겹치도록 캡슐 아래쪽만 덮는다. */
	constexpr float TriggerHeight = 60.f;
	/** 너무 짧은 거리라도 이 시간 (초)보다는 천천히 움직인다. */
	constexpr float MinMoveDuration = 0.5f;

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

	UInstancedStaticMeshComponent* CreateVisualISM(
		AActor* Owner, const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Cube)
	{
		UInstancedStaticMeshComponent* ISM = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(Parent);
		ISM->SetStaticMesh(Cube);
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetMobility(EComponentMobility::Movable);
		ISM->SetCanEverAffectNavigation(false);
		return ISM;
	}

	/** 기준점이 가운데인 상자를 중심·크기(cm)로 놓는 인스턴스 변환. */
	FTransform BoxTransform(const FVector& Center, const FVector& Size)
	{
		return FTransform(FQuat::Identity, Center, Size / CubeSize);
	}

	UMaterialInstanceDynamic* EnsureMID(
		UMaterialInstanceDynamic* Existing, UMaterialInterface* Parent, UStaticMeshComponent* Mesh, UObject* Outer)
	{
		if (!IsValid(Parent))
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* MID = (IsValid(Existing) && Existing->Parent == Parent)
			? Existing
			: UMaterialInstanceDynamic::Create(Parent, Outer);
		Mesh->SetMaterial(0, MID);
		return MID;
	}
}

AFRElevator::AFRElevator()
{
	// 이동하는 동안에만 켠다.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Tags.Add(FRTags::NoWallRun());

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

	CarriageFrame = FRElevator::CreateVisualISM(this, TEXT("CarriageFrame"), Carriage, Cube);
	CarriageButtonBase = FRElevator::CreateVisualISM(this, TEXT("CarriageButtonBase"), Carriage, Cube);
	CallButtonBases = FRElevator::CreateVisualISM(this, TEXT("CallButtonBases"), Root, Cube);
	CarriageButtonBase->SetCastShadow(false);
	CallButtonBases->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlatformMatFinder(FRElevator::PlatformMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FrameMatFinder(FRElevator::FrameMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMatFinder(FRElevator::ButtonBaseMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ButtonMatFinder(FRElevator::ButtonMaterialPath);
	PlatformMaterial = PlatformMatFinder.Succeeded() ? PlatformMatFinder.Object : nullptr;
	FrameMaterial = FrameMatFinder.Succeeded() ? FrameMatFinder.Object : nullptr;
	ButtonBaseMaterial = BaseMatFinder.Succeeded() ? BaseMatFinder.Object : nullptr;
	ButtonMaterial = ButtonMatFinder.Succeeded() ? ButtonMatFinder.Object : nullptr;
	SoundSet = TSoftObjectPtr<UFRSoundSet>(FSoftObjectPath(FRSound::DefaultSoundSetPath));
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
	BuildVisuals();
	UpdateButtonVisuals();
}

void AFRElevator::BuildVisuals()
{
	if (IsValid(PlatformMaterial))
	{
		Platform->SetMaterial(0, PlatformMaterial);
	}

	// 철골 틀: 모서리 기둥 4개 + 머리 위 윗테 4개. 옆면은 비워 어느 쪽으로든 타고 내린다.
	CarriageFrame->ClearInstances();
	const float T = FrameThickness;
	const float H = FMath::Max(FrameHeight, T);
	const float HalfX = PlatformSize.X * 0.5f - T * 0.5f;
	const float HalfY = PlatformSize.Y * 0.5f - T * 0.5f;
	for (const float SX : {-1.f, 1.f})
	{
		for (const float SY : {-1.f, 1.f})
		{
			CarriageFrame->AddInstance(
				FRElevator::BoxTransform(FVector(SX * HalfX, SY * HalfY, H * 0.5f), FVector(T, T, H)));
		}
	}
	const float RingZ = H - T * 0.5f;
	for (const float S : {-1.f, 1.f})
	{
		CarriageFrame->AddInstance(
			FRElevator::BoxTransform(FVector(0.f, S * HalfY, RingZ), FVector(PlatformSize.X, T, T)));
		CarriageFrame->AddInstance(
			FRElevator::BoxTransform(FVector(S * HalfX, 0.f, RingZ), FVector(T, PlatformSize.Y - 2.f * T, T)));
	}
	if (IsValid(FrameMaterial))
	{
		CarriageFrame->SetMaterial(0, FrameMaterial);
	}

	// 버튼 받침판: 버튼보다 넓은 어두운 판이라 바닥에서 버튼 자리가 보인다.
	const float BaseSize = ButtonSize * FRElevator::ButtonBaseScale;
	const FVector BaseExtent(BaseSize, BaseSize, FRElevator::ButtonBaseThickness);
	const FVector BaseLift(0.f, 0.f, FRElevator::ButtonBaseThickness * 0.5f);
	CarriageButtonBase->ClearInstances();
	CarriageButtonBase->AddInstance(FRElevator::BoxTransform(BaseLift, BaseExtent));
	CallButtonBases->ClearInstances();
	CallButtonBases->AddInstance(FRElevator::BoxTransform(BottomCallButtonOffset + BaseLift, BaseExtent));
	CallButtonBases->AddInstance(FRElevator::BoxTransform(TopCallButtonOffset + BaseLift, BaseExtent));
	if (IsValid(ButtonBaseMaterial))
	{
		CarriageButtonBase->SetMaterial(0, ButtonBaseMaterial);
		CallButtonBases->SetMaterial(0, ButtonBaseMaterial);
	}

	EnsureButtonMaterials();
}

void AFRElevator::EnsureButtonMaterials()
{
	PlatformButtonMID = FRElevator::EnsureMID(PlatformButtonMID, ButtonMaterial, PlatformButton, this);
	BottomCallButtonMID = FRElevator::EnsureMID(BottomCallButtonMID, ButtonMaterial, BottomCallButton, this);
	TopCallButtonMID = FRElevator::EnsureMID(TopCallButtonMID, ButtonMaterial, TopCallButton, this);
}

void AFRElevator::BeginPlay()
{
	Super::BeginPlay();
	// 동적 재질은 Transient라 레벨 로드·PIE 복제 뒤에는 비어 있으므로 다시 만든다.
	EnsureButtonMaterials();
	UpdateButtonVisuals();
	// 효과음 목록은 이미 로드돼 있으면 바로 돌아온다 (캐릭터·HUD와 같은 에셋).
	Sounds = SoundSet.IsNull() ? nullptr : SoundSet.LoadSynchronous();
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
	if (IsValid(MotorAudio))
	{
		MotorAudio->OnAudioFinished.RemoveAll(this);
		MotorAudio->Stop();
		MotorAudio->DestroyComponent();
		MotorAudio = nullptr;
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
	if (IsValid(Sounds))
	{
		PlaySoundAt(Sounds->ElevatorButton, PlatformButton);
	}
	GetWorldTimerManager().SetTimer(
		DepartTimer, this, &AFRElevator::Depart, FMath::Max(DepartDelay, KINDA_SMALL_NUMBER), false);
}

void AFRElevator::HandleBottomCallButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsRunner(OtherActor) && RequestMoveTo(false) && IsValid(Sounds))
	{
		PlaySoundAt(Sounds->ElevatorButton, BottomCallButton);
	}
}

void AFRElevator::HandleTopCallButton(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsRunner(OtherActor) && RequestMoveTo(true) && IsValid(Sounds))
	{
		PlaySoundAt(Sounds->ElevatorButton, TopCallButton);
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
	StartMotorSound();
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
		StopMotorSound();
		if (IsValid(Sounds))
		{
			PlaySoundAt(Sounds->ElevatorArrive, Carriage);
		}
	}
}

void AFRElevator::StartMotorSound()
{
	if (!IsValid(Sounds) || !Sounds->ElevatorMotorLoop.IsSet())
	{
		return;
	}
	if (!IsValid(MotorAudio))
	{
		MotorAudio = NewObject<UAudioComponent>(this, TEXT("FRMotorAudio"));
		MotorAudio->bAutoActivate = false;
		MotorAudio->SetupAttachment(Carriage);
		MotorAudio->RegisterComponent();
		MotorAudio->OnAudioFinished.AddDynamic(this, &AFRElevator::HandleMotorSoundFinished);
	}
	const FFRSoundCue& Cue = Sounds->ElevatorMotorLoop;
	MotorAudio->SetSound(Cue.Sound);
	MotorAudio->AttenuationSettings = Sounds->ElevatorAttenuation;
	MotorAudio->SetVolumeMultiplier(Cue.Volume);
	MotorAudio->SetPitchMultiplier(Cue.Pitch);
	MotorAudio->Play();
}

void AFRElevator::StopMotorSound()
{
	if (IsValid(MotorAudio))
	{
		MotorAudio->Stop();
	}
}

void AFRElevator::HandleMotorSoundFinished()
{
	// Stop()도 이 이벤트를 부르므로 움직이는 중일 때만 다시 튼다.
	if (IsMoving() && IsValid(MotorAudio))
	{
		MotorAudio->Play();
	}
}

void AFRElevator::PlaySoundAt(const FFRSoundCue& Cue, const USceneComponent* At) const
{
	if (IsValid(Sounds) && IsValid(At))
	{
		FRSound::PlayAtLocation(this, Cue, At->GetComponentLocation(), Sounds->ElevatorAttenuation);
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
	const bool bBottomReady = IsIdle() && State == EFRElevatorState::AtTop;
	const bool bTopReady = IsIdle() && State == EFRElevatorState::AtBottom;
	Place(PlatformButton, FVector::ZeroVector, IsIdle());
	Place(BottomCallButton, BottomCallButtonOffset, bBottomReady);
	Place(TopCallButton, TopCallButtonOffset, bTopReady);

	// 색: 누를 수 있음 = 초록, 출발 대기·이동 중 = 주황, 그 밖(엘리베이터가 이미 이쪽) = 꺼짐.
	const bool bBusy = !IsIdle();
	const auto Paint = [this, bBusy](UMaterialInstanceDynamic* MID, bool bReady)
	{
		if (!IsValid(MID))
		{
			return;
		}
		const FLinearColor& Color = bReady ? ButtonReadyColor : (bBusy ? ButtonBusyColor : ButtonIdleColor);
		const float Intensity = bReady ? ButtonReadyIntensity : (bBusy ? ButtonBusyIntensity : ButtonIdleIntensity);
		MID->SetVectorParameterValue(FRElevator::ButtonColorParam, Color);
		MID->SetScalarParameterValue(FRElevator::ButtonIntensityParam, Intensity);
	};
	Paint(PlatformButtonMID, IsIdle());
	Paint(BottomCallButtonMID, bBottomReady);
	Paint(TopCallButtonMID, bTopReady);
}
