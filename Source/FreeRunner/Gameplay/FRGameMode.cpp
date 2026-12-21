// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRGameMode.h"
#include "Core/FRLogChannels.h"
#include "Core/FRPresentationSettings.h"
#include "Core/FRScoreSet.h"
#include "Character/FRRunnerCharacter.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

AFRGameMode::AFRGameMode()
{
	// HUD 클래스는 GM_FR(BP)에서 BP_FRHUD로 지정한다. 게임플레이 모듈 코드가 UI 클래스를 몰라야 하므로 (CLAUDE.md 12-1).
	PresentationSettings =
		TSoftObjectPtr<UFRPresentationSettings>(FSoftObjectPath(FRPresentation::DefaultSettingsPath));
	ScoreSettings = TSoftObjectPtr<UFRScoreSet>(FSoftObjectPath(FRScore::DefaultScoreSetPath));
}

void AFRGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	if (!bDelayPlayerSpawn)
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
		return;
	}
	// 캐릭터는 타이틀의 START에서 빙의한다 (시작하자마자 T 자세 캐릭터가 메뉴 뒤로 보이지 않게).
	// 스폰 비용이 START 프레임에 몰리지 않도록 지금 숨겨 만들어 둔다.
	ShowTitleView(NewPlayer);
	PrepareReservedRunner(NewPlayer);
}

void AFRGameMode::PrepareReservedRunner(APlayerController* Controller)
{
	if (ReservedRunner.IsValid() || !IsValid(Controller) || !GetDefaultPawnClassForController(Controller))
	{
		return;
	}
	AActor* Start = FindPlayerStart(Controller);
	if (!IsValid(Start))
	{
		return;
	}
	APawn* Pawn = SpawnDefaultPawnFor(Controller, Start);
	if (!IsValid(Pawn))
	{
		return;
	}
	StashRunner(Pawn, Controller);
	UE_LOG(LogFRGameplay, Verbose, TEXT("타이틀: 캐릭터를 숨겨 만들어 둠 (%s)"), *Pawn->GetName());
}

void AFRGameMode::StashRunner(APawn* Pawn, APlayerController* Controller)
{
	if (AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(Pawn))
	{
		Runner->SetPresentationHidden(true);
		// 동작·이동 상태를 끊고 PlayerStart에 세운다 (START의 RestartRun이 출발 옥상으로 옮긴다).
		if (const AActor* Start = FindPlayerStart(Controller))
		{
			const float HalfHeight = Runner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Runner->ResetForRespawn(FTransform(FRotator(0.f, Start->GetActorRotation().Yaw, 0.f),
				Start->GetActorLocation() - FVector(0.f, 0.f, HalfHeight)));
		}
	}
	else
	{
		Pawn->SetActorHiddenInGame(true);
	}
	ReservedRunner = Pawn;
}

bool AFRGameMode::SpawnRunner(APlayerController* Controller)
{
	if (!IsValid(Controller) || IsValid(Controller->GetPawn()))
	{
		return false;
	}
	if (APawn* Reserved = ReservedRunner.Get())
	{
		// 숨겨 둔 캐릭터를 엔진 재시작 경로(있는 폰 그대로 빙의)로 넘긴다. 숨김은 연출(PlayIntro)이 다시 정한다.
		ReservedRunner.Reset();
		if (AFRRunnerCharacter* Runner = Cast<AFRRunnerCharacter>(Reserved))
		{
			Runner->SetPresentationHidden(false);
		}
		else
		{
			Reserved->SetActorHiddenInGame(false);
		}
		Controller->SetPawn(Reserved);
	}
	RestartPlayer(Controller);
	if (!IsValid(Controller->GetPawn()))
	{
		UE_LOG(
			LogFRGameplay, Error, TEXT("플레이어 캐릭터를 스폰하지 못했습니다. (PlayerStart·DefaultPawnClass 확인)"));
		return false;
	}
	return true;
}

void AFRGameMode::DespawnRunner(APlayerController* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}
	if (APawn* Pawn = Controller->GetPawn())
	{
		Controller->UnPossess();
		// 없애지 않고 숨겨 두었다가 다음 START에 다시 쓴다 (다시 스폰하면 START 프레임이 끊긴다).
		if (ReservedRunner.IsValid() && ReservedRunner.Get() != Pawn)
		{
			Pawn->Destroy();
		}
		else
		{
			StashRunner(Pawn, Controller);
		}
	}
	// 폰 없이 Playing 상태로 남으면 다음 PlayerTick이 Inactive로 바꾸며 SetPawn(nullptr) →
	// AutoManageActiveCameraTarget(this)로 화면 대상을 PC 자신으로 되돌린다. 먼저 상태를 바꿔 둔다.
	if (Controller->IsInState(NAME_Playing))
	{
		Controller->ChangeState(NAME_Inactive);
	}
	ShowTitleView(Controller);
}

void AFRGameMode::ShowTitleView(APlayerController* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}
	if (ACameraActor* Camera = GetTitleCamera(Controller))
	{
		Controller->SetViewTarget(Camera);
	}
}

ACameraActor* AFRGameMode::GetTitleCamera(APlayerController* Controller)
{
	if (ACameraActor* Cached = TitleCamera.Get())
	{
		return Cached;
	}
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}
	// 판마다 한두 번(시작·타이틀 복귀)만 불리고 결과를 캐시하므로 액터 순회를 쓴다.
	for (TActorIterator<ACameraActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TitleCameraTag))
		{
			TitleCamera = *It;
			return *It;
		}
	}

	UE_LOG(LogFRGameplay, Warning,
		TEXT("'%s' 태그가 붙은 타이틀 카메라가 맵에 없어 PlayerStart 뒤 위에 임시 카메라를 둡니다."),
		*TitleCameraTag.ToString());
	const AActor* Start = FindPlayerStart(Controller);
	const FTransform StartTransform = IsValid(Start) ? Start->GetActorTransform() : FTransform::Identity;
	const FVector Location = StartTransform.TransformPosition(FallbackTitleCameraOffset);
	const FRotator Rotation = (StartTransform.GetLocation() - Location).Rotation();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ACameraActor* Camera = World->SpawnActor<ACameraActor>(Location, Rotation, Params);
	TitleCamera = Camera;
	return Camera;
}
