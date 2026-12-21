// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FRGameMode.generated.h"

class ACameraActor;
class APlayerController;
class UFRPresentationSettings;
class UFRScoreSet;

/**
 * FreeRunner 게임 모드의 C++ 기반 클래스. GM_FR(GM_Sandbox 복제본)이 부모로 쓴다.
 * 게임 루프의 튜닝 값을 들고 있고, 판의 진행은 UFRRunSubsystem이 맡는다.
 * 시작할 때는 캐릭터를 스폰하지 않고 타이틀 카메라로 코스를 보여 준다 (bDelayPlayerSpawn).
 * 캐릭터 스폰·제거는 UFRRunSubsystem::StartRunFromTitle / ReturnToTitle이 이 클래스를 통해 한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFRGameMode();

	/**
	 * 플레이어 캐릭터가 없으면 빙의시킨다 (위치는 PlayerStart, 출발 옥상으로 옮기는 것은 호출한 쪽). 이미 있으면 false.
	 * 타이틀 동안 숨겨 만들어 둔 캐릭터가 있으면 그것을 쓰고, 없을 때만 새로 스폰한다.
	 */
	bool SpawnRunner(APlayerController* Controller);

	/** 플레이어 캐릭터를 빙의 해제해 숨겨 두고(다음 START에 다시 씀) 타이틀 카메라로 돌아간다. */
	void DespawnRunner(APlayerController* Controller);

	/** 시작할 때 캐릭터를 스폰하지 않고 타이틀 카메라를 보여 준다. 끄면 엔진 기본대로 바로 스폰한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Title")
	bool bDelayPlayerSpawn = true;

	/** 타이틀 화면에서 볼 카메라 액터의 태그. 맵에 이 태그가 붙은 CameraActor를 하나 둔다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Title")
	FName TitleCameraTag = TEXT("FRTitleCamera");

	/** 맵에 타이틀 카메라가 없을 때 PlayerStart 기준으로 임시 카메라를 둘 위치 (cm, PlayerStart 회전 기준). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Title")
	FVector FallbackTitleCameraOffset = FVector(-1500.f, 0.f, 800.f);

	/** 게임 시작·엔딩 연출 설정. 비어 있으면 연출 없이 바로 시작·기록 창을 띄운다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Presentation")
	TSoftObjectPtr<UFRPresentationSettings> PresentationSettings;

	/** 점수 규칙 (동작별 점수·기준 시간·콤보). 비어 있으면 점수 없이 시간만 잰다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|Run")
	TSoftObjectPtr<UFRScoreSet> ScoreSettings;

	/** 옥상에서 떨어질 때마다 기록에 더하는 시간 (초). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0"))
	float FallPenaltySeconds = 10.f;

	/** 낙하 연출의 슬로우 모션이 끝난 뒤 리스폰까지 기다리는 실제 시간 (초). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0"))
	float RespawnDelaySeconds = 0.5f;

	/** 낙하 연출 슬로우 모션 배율 (전체 시간 배율, 1 = 정상 속도). */
	UPROPERTY(
		EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0.01", ClampMax = "1"))
	float FallSlowMoTimeDilation = 0.25f;

	/** 낙하 연출 슬로우 모션을 유지하는 실제 시간 (초). 연출 전체 길이 = 이 값 + RespawnDelaySeconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FreeRunner|Run", meta = (ClampMin = "0"))
	float FallSlowMoSeconds = 1.5f;

protected:
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
	/** 컨트롤러 시점을 타이틀 카메라로 바꾼다. */
	void ShowTitleView(APlayerController* Controller);
	/** 타이틀 카메라를 찾는다. 맵에서 한 번만 찾아 캐시하고, 없으면 임시 카메라를 만든다. */
	ACameraActor* GetTitleCamera(APlayerController* Controller);
	/**
	 * 타이틀 동안 쓸 캐릭터를 빙의 없이 숨겨 PlayerStart에 만들어 둔다 (이미 있으면 그대로).
	 * START 프레임에 캐릭터 스폰(BP 구성·애님 초기화·외형 자식 액터)이 몰려 약 50ms 끊겼다 (2026-12-19 PIE).
	 * 숨김은 액터 숨김이라 렌더 프록시는 만들어진 채로 남는다.
	 */
	void PrepareReservedRunner(APlayerController* Controller);
	/** 캐릭터를 숨기고 PlayerStart로 옮겨 타이틀 대기 상태로 둔다. */
	void StashRunner(APawn* Pawn, APlayerController* Controller);

	TWeakObjectPtr<ACameraActor> TitleCamera;
	/** 타이틀 동안 숨겨 둔, 아직 빙의하지 않은 캐릭터. 레벨이 소유한다. */
	TWeakObjectPtr<APawn> ReservedRunner;
};
