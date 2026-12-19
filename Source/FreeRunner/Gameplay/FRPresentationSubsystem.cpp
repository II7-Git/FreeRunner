// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRPresentationSubsystem.h"
#include "Gameplay/FRGameMode.h"
#include "Gameplay/FRPresentationCamera.h"
#include "Character/FRRunnerCharacter.h"
#include "World/FRGoalBeacon.h"
#include "Core/FRLogChannels.h"
#include "Core/FRPresentationSettings.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace FRPresentationDefaults
{
	/** 걸어 들어올 시작점 후보: 설정 거리에 이 비율을 곱해 먼 것부터 시험한다. */
	constexpr float WalkInFractions[] = {1.f, 0.75f, 0.5f, 0.25f};
	/**
	 * 걸어 들어올 방향 후보: 출발 방향 기준으로 걸어오는 쪽의 각도 (도, 0 = 바로 뒤에서 앞으로).
	 * 바로 뒤가 굴뚝·지붕 끝으로 막힌 출발 지점이 있어 비스듬한 뒤·옆에서도 들어온다. 같은 거리면 앞의 것을 고른다.
	 */
	constexpr float WalkInAngles[] = {0.f, 35.f, -35.f, 70.f, -70.f, 100.f, -100.f, 135.f, -135.f};
	/**
	 * 걸어 들어올 시작점은 화면 밖이어야 한다: 화면에 들기까지 이 거리(cm) 이상 걸어야 한다.
	 * 화면에 보이며 걷는 거리가 가장 긴 후보를 고른다 — 바로 뒤에서 오면 길 대부분이 카메라 뒤라 약 1초만 보였다 (2026-12-07).
	 */
	constexpr float WalkInMinHiddenDistance = 40.f;
	/**
	 * 걸어오는 방향과 출발 방향 사이 최대 각도 (도). 넘으면 게임 카메라로 넘길 때 캐릭터가 돌아서서 어색했다
	 * (반대로 걸어와 180도 돎, 2026-12-07 사용자 피드백). 맞는 후보가 없을 때만 넘는 후보를 쓴다.
	 */
	constexpr float WalkInMaxTurnAngle = 90.f;
	/** 걸어 들어올 시작점의 바닥이 출발 지점 바닥과 이 높이 (cm) 안이어야 한다 (계단·턱 너머 제외). */
	constexpr float WalkInMaxFloorStep = 30.f;
	/** 바닥 찾기 트레이스: 위에서 시작하는 높이와 아래로 보는 깊이 (cm). */
	constexpr float FloorProbeUp = 200.f;
	constexpr float FloorProbeDown = 300.f;
	/** 걸을 수 있는 바닥의 법선 Z 하한. */
	constexpr float WalkableNormalZ = 0.7f;
	/** 캡슐을 바닥에서 띄우는 높이 (cm). 경로 확인 스윕이 바닥에 닿지 않게. */
	constexpr float CapsuleLift = 5.f;
	/** 시작 숏 카메라가 벽에 막히면 막힌 지점에서 이만큼 띄운다 (cm). */
	constexpr float CameraWallPadding = 30.f;
	/**
	 * 시작 숏 후보: 설정 오프셋을 출발 방향 기준으로 돌리는 각도 (도). 출발 지점 바로 뒤에 굴뚝이 있어
	 * 기본 숏이 굴뚝 벽만 비춘 적이 있다 (2026-12-07, 할렘 출발 옥상).
	 */
	constexpr float IntroShotAngles[] = {0.f, -40.f, 40.f, -80.f, 80.f, -120.f, 120.f};
	/** 시작 숏에서 보여야 하는 캐릭터 부위: 출발 지점 발 기준 높이 (cm). */
	constexpr float IntroVisibleHeights[] = {30.f, 100.f, 170.f};
	/** 시작 숏 확인용 구 반지름 (cm). 카메라가 벽에 너무 붙거나 틈새로만 보이는 자리를 거른다. */
	constexpr float IntroShotProbeRadius = 15.f;
	/** 시작 숏 후보 순서를 바꾸려면 화면에 보이며 걷는 거리가 이만큼(cm) 더 길어야 한다 (앞 후보가 기본 구도에 가깝다). */
	constexpr float IntroShotSwitchMargin = 50.f;
	/**
	 * 시작 숏 화면 가장자리 확인: 시야각의 이 비율 방향으로 이 거리(cm) 안에 벽이 있으면 화면 한쪽을 가린다고 본다
	 * (카메라가 합판 가벽 바로 옆에 서서 화면 4분의 1을 가린 적이 있다, 2026-12-07).
	 */
	constexpr float IntroFrameEdgeFOVScale = 0.8f;
	constexpr float IntroFrameClearDistance = 400.f;
	/**
	 * 시작 숏 후보 등급 점수: 출발 방향 > 들어오는 쪽(화면 왼쪽, 2026-12-08) > 화면 가장자리 트임 > 화면 밖 시작.
	 * 걷기 결과 등급(FindWalkInStart)은 곧게 8 + 출발 방향 4 + 들어오는 쪽 2 + 화면 밖 시작 1.
	 * 곧게: 출발 지점 바로 뒤에서 출발 방향 그대로 걸어와 출발 지점에서 방향을 꺾지 않는다 (2026-12-08 사용자 피드백 —
	 * 비스듬히 걸어와 출발 지점에서 40도 꺾였다). 숏은 곧게를 빼고 예전 기준으로 고르고(곧게를 숏 등급에 넣으니 카메라 각도가
	 * 40도 바뀌었다), 고른 숏에서 걸어올 자리만 곧게를 먼저 찾는다. 막혀 있을 때만 비스듬한 후보를 쓴다.
	 */
	constexpr int32 WalkRankStraight = 8;
	constexpr int32 WalkRankFacing = 4;
	constexpr int32 WalkRankSide = 2;
	constexpr int32 WalkRankHidden = 1;
	constexpr int32 IntroRankFacing = 8;
	constexpr int32 IntroRankSide = 4;
	constexpr int32 IntroRankFrameClear = 2;
	constexpr int32 IntroRankHidden = 1;
	/** 걷기 시작점이 출발 지점보다 화면 옆으로 이만큼(cm) 넘게 비켜 있어야 그쪽에서 들어온다고 본다. */
	constexpr float WalkInMinSideOffset = 100.f;
	/** 비행 경로 확인: 곡선을 나누는 구간 수, 확인 구 반지름 (cm), 막히면 곡선을 올리는 단위 (cm). */
	constexpr int32 FlightPathSegments = 16;
	constexpr float FlightProbeRadius = 40.f;
	constexpr float FlightLiftStep = 500.f;
	/** 시작 숏 근처 마지막 구간은 옥상 구조물 옆으로 내려앉으므로 확인하지 않는다 (경로 비율). */
	constexpr float FlightCheckEndAlpha = 0.9f;
	/** 걸어오는 캐릭터가 화면에 들었는지: 길을 이 간격(cm)으로 보고, 캐릭터 가운데(발 + 이 높이)가 시야각의 이 비율 안이면 든 것으로 본다. */
	constexpr float WalkVisibilityStep = 20.f;
	constexpr float WalkVisibilityHeight = 90.f;
	constexpr float WalkVisibilityFOVScale = 0.85f;
	/** 건너뛰거나 엔딩을 닫을 때 게임 카메라로 넘어가는 시간 (초). */
	constexpr float SkipBlendTime = 0.3f;
	constexpr float OutroCloseBlendTime = 0.5f;
	/** 블렌드 곡선 지수 (VTBlend_EaseInOut). */
	constexpr float BlendExponent = 2.f;
	/**
	 * 엔딩 원경: 정면(출발 쪽)에서 등 뒤로 반 바퀴 도는 동안, 카메라가 캐릭터 옆(절반)을 지나고 더 돈 뒤에 출발 쪽 먼 점을 보기 시작한다.
	 * 그 전에는 먼 점이 카메라 등 뒤라, 옮기면 카메라가 캐릭터를 등지고 뒤집혔다 (2026-12-08). 0.5면 옆을 지날 때 캐릭터가
	 * 화면 왼쪽 끝에 걸렸다.
	 */
	constexpr float OutroLookBlendStartAlpha = 0.7f;
}

bool UFRPresentationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFRPresentationSubsystem::Deinitialize()
{
	ClearPending();
	Phase = EFRPresentationPhase::None;
	OnPhaseChanged.Clear();
	Super::Deinitialize();
}

const UFRPresentationSettings* UFRPresentationSubsystem::GetSettings()
{
	if (!IsValid(Settings))
	{
		// 작은 데이터 에셋이라 처음 쓸 때 동기 로드한다.
		const AFRGameMode* GameMode = GetWorld()->GetAuthGameMode<AFRGameMode>();
		Settings = GameMode ? GameMode->PresentationSettings.LoadSynchronous() : nullptr;
		if (!IsValid(Settings))
		{
			UE_LOG(LogFRGameplay, Warning, TEXT("연출 설정(PresentationSettings)이 없어 시작·엔딩 연출을 건너뜁니다."));
		}
	}
	return Settings;
}

AFRPresentationCamera* UFRPresentationSubsystem::GetCamera()
{
	if (!IsValid(Camera))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Camera = GetWorld()->SpawnActor<AFRPresentationCamera>(Params);
		if (IsValid(Camera))
		{
			Camera->OnShotFinished.AddUObject(this, &UFRPresentationSubsystem::HandleShotFinished);
		}
	}
	return Camera;
}

void UFRPresentationSubsystem::SetPhase(EFRPresentationPhase NewPhase)
{
	if (Phase != NewPhase)
	{
		Phase = NewPhase;
		UE_LOG(LogFRGameplay, Verbose, TEXT("연출 단계: %s"), *UEnum::GetValueAsString(NewPhase));
		OnPhaseChanged.Broadcast(NewPhase);
	}
}

bool UFRPresentationSubsystem::IsIntroPlaying() const
{
	return Phase == EFRPresentationPhase::IntroFlight || Phase == EFRPresentationPhase::IntroWalkIn ||
		Phase == EFRPresentationPhase::IntroHandoff;
}

void UFRPresentationSubsystem::ClearPending()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StepTimer);
	}
	if (AFRRunnerCharacter* Character = Runner.Get())
	{
		Character->OnScriptedWalkFinished.Remove(WalkFinishedHandle);
	}
	WalkFinishedHandle.Reset();
}

void UFRPresentationSubsystem::HandleShotFinished()
{
	switch (Phase)
	{
	case EFRPresentationPhase::IntroFlight:
	case EFRPresentationPhase::IntroWalkIn:
		HandleIntroFlightFinished();
		break;
	case EFRPresentationPhase::OutroFront:
		HandleOutroFrontFinished();
		break;
	case EFRPresentationPhase::OutroPullBack:
		HandleOutroPullBackFinished();
		break;
	default:
		break;
	}
}

void UFRPresentationSubsystem::RestoreRunnerControl(float BlendTime)
{
	APlayerController* PC = Controller.Get();
	AFRRunnerCharacter* Character = Runner.Get();
	if (IsValid(Character))
	{
		Character->StopScriptedWalk();
		Character->SetPresentationHidden(false);
		if (IsValid(IntroStretchMontage))
		{
			Character->StopAnimMontage(IntroStretchMontage);
		}
	}
	if (IsValid(PC) && IsValid(Character) && PC->GetPawn() == Character)
	{
		if (PC->GetViewTarget() != Character)
		{
			// 샘플 게임 카메라는 컨트롤 회전 뒤에 서므로, 캐릭터가 보는 쪽으로 맞춘 뒤 넘긴다.
			PC->SetControlRotation(FRotator(0.f, Character->GetActorRotation().Yaw, 0.f));
			PC->SetViewTargetWithBlend(Character, BlendTime, VTBlend_EaseInOut, FRPresentationDefaults::BlendExponent);
		}
		Character->EnableInput(PC);
	}
	if (IsValid(Camera))
	{
		Camera->HoldAt(
			Camera->GetActorLocation(), Camera->GetActorRotation(), Camera->GetCameraComponent()->FieldOfView);
	}
}

void UFRPresentationSubsystem::Cancel()
{
	if (!IsPlaying())
	{
		return;
	}
	ClearPending();
	RestoreRunnerControl(0.f);
	SetPhase(EFRPresentationPhase::None);
}

void UFRPresentationSubsystem::Skip()
{
	const UFRPresentationSettings* S = GetSettings();
	AFRRunnerCharacter* Character = Runner.Get();
	switch (Phase)
	{
	case EFRPresentationPhase::IntroFlight:
	case EFRPresentationPhase::IntroWalkIn:
	case EFRPresentationPhase::IntroHandoff:
		ClearPending();
		if (IsValid(Character))
		{
			// 걸어 들어오던 것을 끝내고 출발 지점에 바로 세운다.
			Character->StopScriptedWalk();
			Character->ResetForRespawn(FTransform(IntroForward.Rotation(), IntroMarkFeet));
		}
		RestoreRunnerControl(FRPresentationDefaults::SkipBlendTime);
		SetPhase(EFRPresentationPhase::None);
		break;
	case EFRPresentationPhase::OutroFront:
	case EFRPresentationPhase::OutroPullBack:
		ClearPending();
		if (IsValid(Character))
		{
			// 걷기·돌아서기를 끝내고 출발 지점 쪽을 바라보게 바로 세운다.
			Character->StopScriptedWalk();
			const FRotator FaceCourse(0.f, OutroFaceYaw, 0.f);
			Character->SetActorRotation(FaceCourse);
			if (APlayerController* PC = Controller.Get())
			{
				PC->SetControlRotation(FaceCourse);
			}
		}
		if (IsValid(S) && IsValid(Camera))
		{
			// 원경 숏의 끝으로 바로 간다. 숏 끝 알림이 원경 유지 단계로 넘긴다.
			StartOutroPullBack();
			Camera->JumpToShotEnd();
		}
		else
		{
			HandleOutroPullBackFinished();
		}
		break;
	default:
		break;
	}
}

// ---- 시작 ----

bool UFRPresentationSubsystem::PlayIntro(APlayerController* PC)
{
	Cancel();
	const UFRPresentationSettings* S = GetSettings();
	AFRRunnerCharacter* Character = IsValid(PC) ? Cast<AFRRunnerCharacter>(PC->GetPawn()) : nullptr;
	if (!IsValid(S) || !IsValid(Character) || !IsValid(PC->PlayerCameraManager) || !GetCamera())
	{
		return false;
	}
	Controller = PC;
	Runner = Character;
	IntroStretchMontage = S->IntroStretchMontage.LoadSynchronous();

	// 출발 지점(지금 캐릭터가 놓인 안전한 자리)과 앞 방향.
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FRotator Facing(0.f, Character->GetActorRotation().Yaw, 0.f);
	IntroForward = Facing.Vector();
	IntroMarkFeet = Character->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);

	// 시작 숏: 출발 지점 뒤 옆 위에서 캐릭터가 가리지 않고 보이는 각도.
	// 캐릭터는 화면 밖 걸어 들어올 자리에 숨겨 둔다 (비행 중에 보이지 않게).
	FVector WalkStart = IntroMarkFeet;
	const FMinimalViewInfo ShotView = FindIntroShot(Character, IntroMarkFeet, Facing, WalkStart);
	// 카메라가 멈추기 IntroWalkLeadTime 전에 캐릭터가 화면에 들어오도록 걷기 시작 시각을 맞춘다.
	// 비행 시간 안에 못 들어오면 시작점을 출발 지점 쪽으로 당겨 비행과 함께 걷는다.
	const float WalkSpeed = FMath::Max(S->WalkSpeed, 1.f);
	const float TimeIntoShot = FindDistanceIntoShot(ShotView, WalkStart, IntroMarkFeet) / WalkSpeed;
	float WalkDelay = S->IntroFlightTime - S->IntroWalkLeadTime - TimeIntoShot;
	if (WalkDelay < 0.f)
	{
		const FVector Toward = (IntroMarkFeet - WalkStart).GetSafeNormal2D();
		const float Pull =
			FMath::Min(-WalkDelay * WalkSpeed, FVector::Dist2D(WalkStart, IntroMarkFeet) - S->WalkAcceptRadius * 2.f);
		WalkStart += Toward * FMath::Max(Pull, 0.f);
		WalkDelay = 0.f;
	}
	Character->ResetForRespawn(FTransform(Facing, WalkStart));
	Character->SetPresentationHidden(true);
	Character->DisableInput(PC);
	PC->SetControlRotation(Facing);

	// 지금 보이는 시점(타이틀 원경)에서 시작 숏으로 날아간다.
	const FMinimalViewInfo From = PC->PlayerCameraManager->GetCameraCacheView();
	Camera->HoldAt(From.Location, From.Rotation, From.FOV);
	PC->SetViewTarget(Camera);
	SetPhase(EFRPresentationPhase::IntroFlight);
	bIntroFlightDone = false;
	bIntroWalkStarted = false;
	bIntroWalkDone = false;
	Camera->PlayFlight(From, ShotView, S->IntroFlightTime, FindFlightLift(From.Location, ShotView.Location));
	if (WalkDelay > KINDA_SMALL_NUMBER)
	{
		GetWorld()->GetTimerManager().SetTimer(
			StepTimer, this, &UFRPresentationSubsystem::StartIntroWalkIn, WalkDelay, false);
	}
	else
	{
		StartIntroWalkIn();
	}
	return true;
}

FMinimalViewInfo UFRPresentationSubsystem::FindIntroShot(
	const AFRRunnerCharacter* Character, const FVector& MarkFeet, const FRotator& Facing, FVector& OutWalkStart) const
{
	const UFRPresentationSettings* S = Settings;
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRIntroCamera), false, Character);
	const FCollisionShape Probe = FCollisionShape::MakeSphere(FRPresentationDefaults::IntroShotProbeRadius);
	const FVector Eye = MarkFeet + FVector(0.f, 0.f, S->IntroCameraOffset.Z);

	auto MakeView = [S, &MarkFeet](const FRotator& ShotFacing, const FVector& CameraLocation)
	{
		const FVector LookAt = MarkFeet + ShotFacing.RotateVector(S->IntroLookOffset);
		FMinimalViewInfo View;
		View.Location = CameraLocation;
		View.Rotation = (LookAt - CameraLocation).GetSafeNormal().Rotation();
		View.FOV = S->IntroCameraFOV;
		return View;
	};

	// 각도마다 걸어 들어올 자리까지 찾아 가장 좋은 조합을 고른다 (시작할 때 한 번만 하는 계산).
	bool bFound = false;
	FMinimalViewInfo BestView;
	FVector BestWalkStart = MarkFeet;
	FVector BestShotForward = Facing.Vector();
	float BestVisible = -1.f;
	int32 BestRank = -1;
	for (const float Angle : FRPresentationDefaults::IntroShotAngles)
	{
		const FRotator ShotFacing(0.f, Facing.Yaw + Angle, 0.f);
		const FVector CameraLocation = MarkFeet + ShotFacing.RotateVector(S->IntroCameraOffset);
		// 카메라 자리까지 비어 있어야 한다 (벽 속·구조물 너머 제외).
		if (World->SweepTestByChannel(Eye, CameraLocation, FQuat::Identity, ECC_Camera, Probe, Params))
		{
			continue;
		}
		bool bVisible = true;
		for (const float Height : FRPresentationDefaults::IntroVisibleHeights)
		{
			if (World->SweepTestByChannel(
					CameraLocation, MarkFeet + FVector(0.f, 0.f, Height), FQuat::Identity, ECC_Camera, Probe, Params))
			{
				bVisible = false;
				break;
			}
		}
		if (!bVisible)
		{
			continue;
		}
		const FMinimalViewInfo View = MakeView(ShotFacing, CameraLocation);
		float Visible = -1.f;
		int32 Rank = -1;
		const FVector WalkStart =
			FindWalkInStart(Character, MarkFeet, ShotFacing.Vector(), Facing.Vector(), View, false, Visible, Rank);
		// 화면 왼쪽·오른쪽 가장자리 방향(눈높이)이 가까이에서 막히지 않는지.
		bool bFrameClear = true;
		for (const float Side : {-1.f, 1.f})
		{
			const FRotator EdgeRotation(
				0.f, View.Rotation.Yaw + Side * View.FOV * 0.5f * FRPresentationDefaults::IntroFrameEdgeFOVScale, 0.f);
			if (World->LineTraceTestByChannel(CameraLocation,
					CameraLocation + EdgeRotation.Vector() * FRPresentationDefaults::IntroFrameClearDistance,
					ECC_Camera, Params))
			{
				bFrameClear = false;
				break;
			}
		}
		// 걷기 등급(출발 방향·들어오는 쪽·화면 밖)을 숏 등급으로 바꾼다.
		if (Rank >= 0)
		{
			Rank = ((Rank & FRPresentationDefaults::WalkRankFacing) ? FRPresentationDefaults::IntroRankFacing : 0) +
				((Rank & FRPresentationDefaults::WalkRankSide) ? FRPresentationDefaults::IntroRankSide : 0) +
				(bFrameClear ? FRPresentationDefaults::IntroRankFrameClear : 0) +
				((Rank & FRPresentationDefaults::WalkRankHidden) ? FRPresentationDefaults::IntroRankHidden : 0);
		}
		UE_LOG(LogFRGameplay, VeryVerbose, TEXT("시작 연출 후보: 숏 각도 %.0f, 걷기 시작 %s, 화면 안 %.0fcm, 등급 %d"),
			Angle, *WalkStart.ToCompactString(), Visible, Rank);
		if (!bFound || Rank > BestRank ||
			(Rank == BestRank && Visible > BestVisible + FRPresentationDefaults::IntroShotSwitchMargin))
		{
			bFound = true;
			BestView = View;
			BestShotForward = ShotFacing.Vector();
			BestWalkStart = WalkStart;
			BestVisible = Visible;
			BestRank = Rank;
		}
	}
	if (bFound)
	{
		// 고른 숏에서 출발 방향으로 곧게 걸어올 자리를 먼저 찾는다 (막혔으면 위에서 찾은 비스듬한 자리 그대로).
		float StraightVisible = -1.f;
		int32 StraightRank = -1;
		const FVector StraightStart = FindWalkInStart(
			Character, MarkFeet, BestShotForward, Facing.Vector(), BestView, true, StraightVisible, StraightRank);
		const bool bStraight = StraightRank >= 0 && (StraightRank & FRPresentationDefaults::WalkRankStraight);
		if (bStraight)
		{
			BestWalkStart = StraightStart;
			BestVisible = StraightVisible;
		}
		UE_LOG(LogFRGameplay, Verbose,
			TEXT("시작 연출: 걸어 들어오기 %.0fcm 중 화면 안 %.0fcm, %s (숏 등급 %d: 출발 방향 8 + 들어오는 쪽 4 + "
				 "화면 가장자리 트임 2 + 화면 밖 시작 1)"),
			FVector::Dist2D(BestWalkStart, MarkFeet), BestVisible, bStraight ? TEXT("곧게") : TEXT("비스듬히"),
			BestRank);
		OutWalkStart = BestWalkStart;
		return BestView;
	}

	// 모두 막혔다: 기본 각도에서 막힌 곳 앞으로 당긴다.
	UE_LOG(LogFRGameplay, Log, TEXT("시작 연출: 출발 지점 둘레가 막혀 카메라를 당깁니다."));
	FVector CameraLocation = MarkFeet + Facing.RotateVector(S->IntroCameraOffset);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Eye, CameraLocation, ECC_Camera, Params))
	{
		CameraLocation =
			Hit.Location + (Eye - CameraLocation).GetSafeNormal() * FRPresentationDefaults::CameraWallPadding;
	}
	const FMinimalViewInfo View = MakeView(Facing, CameraLocation);
	float Visible = -1.f;
	int32 Rank = -1;
	OutWalkStart = FindWalkInStart(Character, MarkFeet, Facing.Vector(), Facing.Vector(), View, true, Visible, Rank);
	return View;
}

FVector UFRPresentationSubsystem::FindWalkInStart(const AFRRunnerCharacter* Character, const FVector& MarkFeet,
	const FVector& Forward, const FVector& RunForward, const FMinimalViewInfo& ShotView, bool bPreferStraight,
	float& OutVisible, int32& OutRank) const
{
	const float MinFacingDot =
		FMath::Cos(FMath::DegreesToRadians(FRPresentationDefaults::WalkInMaxTurnAngle)) - KINDA_SMALL_NUMBER;
	const UFRPresentationSettings* S = Settings;
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const float Lift = HalfHeight + FRPresentationDefaults::CapsuleLift;
	const FVector MarkCenter = MarkFeet + FVector(0.f, 0.f, Lift);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRWalkInStart), false, Character);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	UWorld* World = GetWorld();

	// 걸어오는 방향 후보: bPreferStraight면 첫째가 출발 방향 그대로(곧게), 나머지는 숏 방향 둘레 비스듬한 방향.
	TArray<FVector, TInlineAllocator<UE_ARRAY_COUNT(FRPresentationDefaults::WalkInAngles) + 1>> Directions;
	if (bPreferStraight)
	{
		Directions.Add(RunForward.GetSafeNormal2D());
	}
	for (const float Angle : FRPresentationDefaults::WalkInAngles)
	{
		Directions.Add(Forward.RotateAngleAxis(Angle, FVector::UpVector).GetSafeNormal2D());
	}

	// 우선순위: 곧게 > 출발 방향과 맞음 > 화면의 정한 쪽에서 들어옴 > 화면 밖에서 시작 > 화면에 보이며 걷는 거리.
	FVector Best = MarkFeet;
	float BestVisible = -1.f;
	bool bBestHidden = false;
	bool bBestFacing = false;
	bool bBestSide = false;
	bool bBestStraight = false;
	for (const float Fraction : FRPresentationDefaults::WalkInFractions)
	{
		const float Distance = S->IntroWalkInDistance * Fraction;
		if (Distance <= S->WalkAcceptRadius * 2.f)
		{
			continue;
		}
		for (int32 DirectionIndex = 0; DirectionIndex < Directions.Num(); ++DirectionIndex)
		{
			const FVector Candidate = MarkFeet - Directions[DirectionIndex] * Distance;
			// 곧게·출발 방향·들어오는 쪽은 수평 위치만으로 정해진다. 이 셋이 지금 최선보다 못하면 남은 기준(화면 밖·보이는 거리)과
			// 상관없이 뽑히지 않으므로, 트레이스(바닥·캡슐 경로·화면 안 거리)를 건너뛴다. 결과는 그대로이고 START 프레임 비용만 준다.
			const bool bStraight = bPreferStraight && DirectionIndex == 0;
			const bool bFacing = FVector::DotProduct((MarkFeet - Candidate).GetSafeNormal2D(),
									 RunForward.GetSafeNormal2D()) >= MinFacingDot;
			const bool bSide = IsOnPreferredSide(ShotView, Candidate, MarkFeet);
			if (BestVisible >= 0.f)
			{
				const bool bWorse = bStraight != bBestStraight ? !bStraight
					: bFacing != bBestFacing                   ? !bFacing
															   : (bSide != bBestSide && !bSide);
				if (bWorse)
				{
					continue;
				}
			}
			FHitResult Floor;
			if (!World->LineTraceSingleByChannel(Floor,
					Candidate + FVector(0.f, 0.f, FRPresentationDefaults::FloorProbeUp),
					Candidate - FVector(0.f, 0.f, FRPresentationDefaults::FloorProbeDown), ECC_Visibility, Params) ||
				FMath::Abs(Floor.ImpactPoint.Z - MarkFeet.Z) > FRPresentationDefaults::WalkInMaxFloorStep ||
				Floor.ImpactNormal.Z < FRPresentationDefaults::WalkableNormalZ)
			{
				continue;
			}
			const FVector CandidateFeet(Candidate.X, Candidate.Y, Floor.ImpactPoint.Z);
			const FVector CandidateCenter = CandidateFeet + FVector(0.f, 0.f, Lift);
			// 시작점에서 출발 지점까지 캡슐이 막히지 않아야 한다 (시작점이 이미 겹쳐 있어도 막힌 것으로 본다).
			if (World->SweepTestByChannel(CandidateCenter, MarkCenter, FQuat::Identity, ECC_Pawn, Shape, Params))
			{
				continue;
			}
			const float Hidden = FindDistanceIntoShot(ShotView, CandidateFeet, MarkFeet);
			const float Visible = FVector::Dist2D(CandidateFeet, MarkFeet) - Hidden;
			const bool bHidden = Hidden >= FRPresentationDefaults::WalkInMinHiddenDistance;
			const bool bBetter = bStraight != bBestStraight ? bStraight
				: bFacing != bBestFacing                    ? bFacing
				: bSide != bBestSide                        ? bSide
				: bHidden != bBestHidden                    ? bHidden
															: Visible > BestVisible;
			if (BestVisible < 0.f || bBetter)
			{
				Best = CandidateFeet;
				BestVisible = Visible;
				bBestHidden = bHidden;
				bBestFacing = bFacing;
				bBestSide = bSide;
				bBestStraight = bStraight;
			}
		}
	}
	OutVisible = BestVisible;
	OutRank = BestVisible < 0.f ? -1
								: (bBestStraight ? FRPresentationDefaults::WalkRankStraight : 0) +
			(bBestFacing ? FRPresentationDefaults::WalkRankFacing : 0) +
			(bBestSide ? FRPresentationDefaults::WalkRankSide : 0) +
			(bBestHidden ? FRPresentationDefaults::WalkRankHidden : 0);
	return Best;
}

bool UFRPresentationSubsystem::IsOnPreferredSide(
	const FMinimalViewInfo& ShotView, const FVector& WalkStart, const FVector& MarkFeet) const
{
	const EFRScreenSide Side = Settings ? Settings->IntroWalkInSide : EFRScreenSide::Any;
	if (Side == EFRScreenSide::Any)
	{
		return true;
	}
	// 화면 오른쪽 방향(카메라 Y축) 기준으로 출발 지점보다 어느 쪽에 있는지. 걸어 들어오며 그쪽에서 화면에 든다.
	const FVector Right = FRotationMatrix(ShotView.Rotation).GetUnitAxis(EAxis::Y).GetSafeNormal2D();
	const float Offset = FVector::DotProduct(WalkStart - MarkFeet, Right);
	return Side == EFRScreenSide::Left ? Offset < -FRPresentationDefaults::WalkInMinSideOffset
									   : Offset > FRPresentationDefaults::WalkInMinSideOffset;
}

float UFRPresentationSubsystem::FindDistanceIntoShot(
	const FMinimalViewInfo& ShotView, const FVector& WalkStart, const FVector& MarkFeet) const
{
	const FRotationMatrix View(ShotView.Rotation);
	const FVector Forward = View.GetUnitAxis(EAxis::X);
	const FVector Right = View.GetUnitAxis(EAxis::Y);
	const float MaxTan =
		FMath::Tan(FMath::DegreesToRadians(ShotView.FOV * 0.5f)) * FRPresentationDefaults::WalkVisibilityFOVScale;
	const FVector Chest(0.f, 0.f, FRPresentationDefaults::WalkVisibilityHeight);
	const float Length = FVector::Dist2D(WalkStart, MarkFeet);
	const FVector Direction = (MarkFeet - WalkStart).GetSafeNormal2D();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRWalkVisibility), false, Runner.Get());
	for (float Distance = 0.f; Distance < Length; Distance += FRPresentationDefaults::WalkVisibilityStep)
	{
		const FVector Point = WalkStart + Direction * Distance + Chest;
		const FVector ToPoint = Point - ShotView.Location;
		const float Depth = FVector::DotProduct(ToPoint, Forward);
		// 화면 안이고 구조물에 가리지 않아야 보인다.
		if (Depth > 0.f && FMath::Abs(FVector::DotProduct(ToPoint, Right)) <= Depth * MaxTan &&
			!GetWorld()->LineTraceTestByChannel(ShotView.Location, Point, ECC_Visibility, Params))
		{
			return Distance;
		}
	}
	return Length;
}

float UFRPresentationSubsystem::FindFlightLift(const FVector& From, const FVector& To) const
{
	const UFRPresentationSettings* S = Settings;
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FRIntroFlight), false, Runner.Get());
	const FCollisionShape Probe = FCollisionShape::MakeSphere(FRPresentationDefaults::FlightProbeRadius);
	const int32 CheckedSegments =
		FMath::CeilToInt32(FRPresentationDefaults::FlightPathSegments * FRPresentationDefaults::FlightCheckEndAlpha);

	for (float Lift = 0.f; Lift <= S->IntroFlightMaxLift; Lift += FRPresentationDefaults::FlightLiftStep)
	{
		bool bClear = true;
		FVector Prev = From;
		for (int32 Index = 1; Index <= CheckedSegments && bClear; ++Index)
		{
			const float Alpha = static_cast<float>(Index) / FRPresentationDefaults::FlightPathSegments;
			const FVector Next = AFRPresentationCamera::EvalFlightPath(From, To, Lift, Alpha);
			bClear = !World->SweepTestByChannel(Prev, Next, FQuat::Identity, ECC_Camera, Probe, Params);
			Prev = Next;
		}
		if (bClear)
		{
			return Lift;
		}
	}
	UE_LOG(LogFRGameplay, Log, TEXT("시작 연출: 비행 경로가 막혀 가장 높은 곡선으로 날아갑니다."));
	return S->IntroFlightMaxLift;
}

void UFRPresentationSubsystem::HandleIntroFlightFinished()
{
	bIntroFlightDone = true;
	if (!bIntroWalkStarted)
	{
		StartIntroWalkIn();
	}
	else
	{
		TryIntroHandoff();
	}
}

void UFRPresentationSubsystem::StartIntroWalkIn()
{
	AFRRunnerCharacter* Character = Runner.Get();
	const UFRPresentationSettings* S = GetSettings();
	if (!IsValid(Character) || !IsValid(S))
	{
		Cancel();
		return;
	}
	bIntroWalkStarted = true;
	Character->SetPresentationHidden(false);
	SetPhase(EFRPresentationPhase::IntroWalkIn);

	bIntroWalkDone = false;
	bIntroStretchDone = !IsValid(IntroStretchMontage);
	const float Distance = FVector::Dist2D(Character->GetActorLocation(), IntroMarkFeet);
	if (Distance <= S->WalkAcceptRadius)
	{
		bIntroWalkDone = true;
	}
	else
	{
		WalkFinishedHandle =
			Character->OnScriptedWalkFinished.AddUObject(this, &UFRPresentationSubsystem::HandleIntroWalkFinished);
		Character->BeginScriptedWalk(
			IntroMarkFeet, S->WalkAcceptRadius, Distance / S->WalkSpeed + S->WalkTimeoutMargin);
	}

	if (!bIntroStretchDone)
	{
		GetWorld()->GetTimerManager().SetTimer(StepTimer, this, &UFRPresentationSubsystem::StartIntroStretch,
			FMath::Max(S->IntroStretchDelay, KINDA_SMALL_NUMBER), false);
	}
	TryIntroHandoff();
}

void UFRPresentationSubsystem::StartIntroStretch()
{
	AFRRunnerCharacter* Character = Runner.Get();
	const float Length =
		IsValid(Character) && IsValid(IntroStretchMontage) ? Character->PlayAnimMontage(IntroStretchMontage) : 0.f;
	if (Length <= 0.f)
	{
		HandleIntroStretchFinished();
		return;
	}
	GetWorld()->GetTimerManager().SetTimer(
		StepTimer, this, &UFRPresentationSubsystem::HandleIntroStretchFinished, Length, false);
}

void UFRPresentationSubsystem::HandleIntroStretchFinished()
{
	bIntroStretchDone = true;
	TryIntroHandoff();
}

void UFRPresentationSubsystem::HandleIntroWalkFinished()
{
	if (AFRRunnerCharacter* Character = Runner.Get())
	{
		Character->OnScriptedWalkFinished.Remove(WalkFinishedHandle);
	}
	WalkFinishedHandle.Reset();
	bIntroWalkDone = true;
	TryIntroHandoff();
}

void UFRPresentationSubsystem::TryIntroHandoff()
{
	if (Phase == EFRPresentationPhase::IntroWalkIn && bIntroFlightDone && bIntroWalkDone && bIntroStretchDone)
	{
		StartIntroHandoff();
	}
}

void UFRPresentationSubsystem::StartIntroHandoff()
{
	APlayerController* PC = Controller.Get();
	AFRRunnerCharacter* Character = Runner.Get();
	const UFRPresentationSettings* S = GetSettings();
	if (!IsValid(PC) || !IsValid(Character) || !IsValid(S))
	{
		Cancel();
		return;
	}
	SetPhase(EFRPresentationPhase::IntroHandoff);
	PC->SetControlRotation(IntroForward.Rotation());
	PC->SetViewTargetWithBlend(
		Character, S->IntroHandoffBlendTime, VTBlend_EaseInOut, FRPresentationDefaults::BlendExponent);
	GetWorld()->GetTimerManager().SetTimer(StepTimer, this, &UFRPresentationSubsystem::FinishIntro,
		FMath::Max(S->IntroHandoffBlendTime, KINDA_SMALL_NUMBER), false);
}

void UFRPresentationSubsystem::FinishIntro()
{
	ClearPending();
	RestoreRunnerControl(0.f);
	SetPhase(EFRPresentationPhase::None);
}

// ---- 엔딩 ----

bool UFRPresentationSubsystem::PlayOutro(
	AFRRunnerCharacter* Character, AFRGoalBeacon* GoalBeacon, const FVector& CourseStart)
{
	Cancel();
	const UFRPresentationSettings* S = GetSettings();
	APlayerController* PC = IsValid(Character) ? Character->GetController<APlayerController>() : nullptr;
	if (!IsValid(S) || !IsValid(PC) || !IsValid(PC->PlayerCameraManager) || !GetCamera())
	{
		return false;
	}
	Controller = PC;
	Runner = Character;
	Beacon = GoalBeacon;
	Character->DisableInput(PC);
	if (IsValid(GoalBeacon))
	{
		GoalBeacon->FadeOutBeam(S->BeaconFadeTime);
	}

	// 기둥 가운데로 걸어간 뒤 출발 지점 쪽으로 돌아서서 왔던 길을 되돌아본다 (2026-12-08 사용자 피드백).
	const FVector Pivot = Character->GetActorLocation();
	const FVector Center = IsValid(GoalBeacon) ? GoalBeacon->GetActorLocation() : Pivot;
	FVector ToCenter = Center - Pivot;
	ToCenter.Z = 0.f;
	const float WalkDistance = ToCenter.Size();
	const FVector Forward = WalkDistance > S->WalkAcceptRadius ? ToCenter / WalkDistance
															   : Character->GetActorForwardVector().GetSafeNormal2D();
	FVector CourseDirection = CourseStart - Center;
	CourseDirection.Z = 0.f;
	CourseDirection = CourseDirection.GetSafeNormal();
	if (CourseDirection.IsNearlyZero())
	{
		CourseDirection = -Forward;
	}
	OutroFaceYaw = CourseDirection.Rotation().Yaw;
	if (WalkDistance > S->WalkAcceptRadius)
	{
		WalkFinishedHandle =
			Character->OnScriptedWalkFinished.AddUObject(this, &UFRPresentationSubsystem::HandleOutroWalkFinished);
		Character->BeginScriptedWalk(Center, S->WalkAcceptRadius, WalkDistance / S->WalkSpeed + S->WalkTimeoutMargin);
	}
	else
	{
		Character->BeginScriptedTurn(OutroFaceYaw, S->OutroFaceCourseTurnRate);
	}

	// 회전 계획: 지금 카메라 자리(뒤) → 정면(코스 쪽에서 돌아선 캐릭터 얼굴) → 캐릭터 등 뒤(원경, 캐릭터와 함께 코스를 봄).
	// 정면까지 짧은 쪽으로 돌고, 같은 방향으로 이어서 반 바퀴 돈다.
	const FMinimalViewInfo From = PC->PlayerCameraManager->GetCameraCacheView();
	const FVector FromOffset = From.Location - Pivot;
	OutroStartYaw = FromOffset.GetSafeNormal2D().Rotation().Yaw;
	const float FrontYaw = OutroFaceYaw;
	const float FrontDelta = FMath::FindDeltaAngleDegrees(OutroStartYaw, FrontYaw);
	OutroDirection = FrontDelta >= 0.f ? 1.f : -1.f;
	const float FinalYawBase = (-CourseDirection).Rotation().Yaw;
	float PullBackTurn = FMath::Fmod((FinalYawBase - FrontYaw) * OutroDirection + 720.f, 360.f);
	if (PullBackTurn < S->OutroMinPullBackTurn)
	{
		PullBackTurn += 360.f;
	}
	OutroFrontYaw = OutroStartYaw + FrontDelta;
	OutroFinalYaw = OutroFrontYaw + OutroDirection * PullBackTurn;
	OutroFarLookPoint = Center + CourseDirection * S->OutroFarLookDistance - FVector(0.f, 0.f, S->OutroFarLookDrop);
	OutroFarLookPoint.Z += Pivot.Z - Center.Z;

	FFROrbitShot Shot;
	Shot.FollowActor = Character;
	Shot.Pivot = Pivot;
	Shot.StartYaw = OutroStartYaw;
	Shot.EndYaw = OutroFrontYaw;
	Shot.StartDistance = FromOffset.Size2D();
	Shot.EndDistance = S->OutroFrontDistance;
	Shot.StartHeight = FromOffset.Z;
	Shot.EndHeight = S->OutroFrontHeight;
	Shot.StartFOV = From.FOV;
	Shot.EndFOV = S->OutroFrontFOV;
	Shot.NearLookHeight = S->OutroLookHeight;
	Shot.FarLookPoint = OutroFarLookPoint;
	Shot.Duration = S->OutroFrontTime;

	Camera->HoldAt(From.Location, From.Rotation, From.FOV);
	PC->SetViewTarget(Camera);
	SetPhase(EFRPresentationPhase::OutroFront);
	Camera->PlayOrbit(Shot);
	return true;
}

void UFRPresentationSubsystem::HandleOutroWalkFinished()
{
	AFRRunnerCharacter* Character = Runner.Get();
	if (IsValid(Character))
	{
		Character->OnScriptedWalkFinished.Remove(WalkFinishedHandle);
		if (const UFRPresentationSettings* S = GetSettings())
		{
			Character->BeginScriptedTurn(OutroFaceYaw, S->OutroFaceCourseTurnRate);
		}
	}
	WalkFinishedHandle.Reset();
}

void UFRPresentationSubsystem::HandleOutroFrontFinished()
{
	const UFRPresentationSettings* S = GetSettings();
	GetWorld()->GetTimerManager().SetTimer(StepTimer, this, &UFRPresentationSubsystem::StartOutroPullBack,
		FMath::Max(IsValid(S) ? S->OutroFrontHold : 0.f, KINDA_SMALL_NUMBER), false);
}

void UFRPresentationSubsystem::StartOutroPullBack()
{
	const UFRPresentationSettings* S = GetSettings();
	if (!IsValid(S) || !IsValid(Camera))
	{
		return;
	}
	FFROrbitShot Shot;
	Shot.FollowActor = Runner;
	Shot.Pivot = IsValid(Runner.Get()) ? Runner->GetActorLocation() : Camera->GetActorLocation();
	Shot.StartYaw = OutroFrontYaw;
	Shot.EndYaw = OutroFinalYaw;
	Shot.StartDistance = S->OutroFrontDistance;
	Shot.EndDistance = S->OutroFinalDistance;
	Shot.StartHeight = S->OutroFrontHeight;
	Shot.EndHeight = S->OutroFinalHeight;
	Shot.StartFOV = S->OutroFrontFOV;
	Shot.EndFOV = S->OutroFinalFOV;
	Shot.NearLookHeight = S->OutroLookHeight;
	Shot.FarLookPoint = OutroFarLookPoint;
	Shot.StartLookBlend = 0.f;
	Shot.EndLookBlend = 1.f;
	Shot.LookBlendStartAlpha = FRPresentationDefaults::OutroLookBlendStartAlpha;
	Shot.Duration = S->OutroPullBackTime;
	Shot.DriftYawSpeed = OutroDirection * S->OutroDriftYawSpeed;
	SetPhase(EFRPresentationPhase::OutroPullBack);
	Camera->PlayOrbit(Shot);
}

void UFRPresentationSubsystem::HandleOutroPullBackFinished()
{
	SetPhase(EFRPresentationPhase::OutroHold);
}
