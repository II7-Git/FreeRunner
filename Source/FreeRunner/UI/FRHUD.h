// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Core/FRTypes.h"
#include "UI/FRMenuWidget.h"
#include "FRHUD.generated.h"

class AFRPlayerController;
class UFRFinishWidget;
class UFRMusicSubsystem;
class UFRPresentationSubsystem;
class UFRPauseWidget;
class UFRRecordsWidget;
class UFRRunHUDWidget;
class UFRRunSubsystem;
class UFRSoundSet;
class UFRTitleWidget;

/** 지금 열린 메뉴 화면. 한 번에 하나만 열린다. */
enum class EFRMenuScreen : uint8
{
	None,
	Title,
	Pause,
	Records,
};

/**
 * 게임 HUD. 주행·도착 화면과 메뉴(타이틀·일시정지·기록)를 만들어 띄우고, 화면 전환·일시정지·입력 모드를 맡는다.
 * BP_FRHUD가 위젯 클래스를 지정하고, GM_FR이 HUD 클래스로 쓴다 (게임플레이 코드는 이 클래스를 모른다).
 */
UCLASS(Abstract)
class FREERUNNER_API AFRHUD : public AHUD
{
	GENERATED_BODY()

public:
	AFRHUD();

	/** 지금 열린 메뉴 화면 (테스트·디버그용). */
	EFRMenuScreen GetMenuScreen() const { return Screen; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRRunHUDWidget> RunHUDClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRFinishWidget> FinishClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRTitleWidget> TitleClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRPauseWidget> PauseClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRRecordsWidget> RecordsClass;

	/** 시작할 때 타이틀을 띄운다. 끄면 바로 주행 화면으로 시작한다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	bool bShowTitleOnStart = true;

	/** "FINISH!"가 뜬 뒤 결과 선택 창이 뜨기까지 (초). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI", meta = (ClampMin = "0"))
	float FinishChoiceDelay = 1.5f;

	/** 도착 화면은 주행 화면 위에 그린다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	int32 FinishZOrder = 10;

	/** 메뉴는 도착 화면보다 위에 그린다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	int32 MenuZOrder = 20;

	/** 주행 효과음(출발·보너스·낙하·도착) 목록. 비어 있으면 소리를 내지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|Sound")
	TSoftObjectPtr<UFRSoundSet> SoundSet;

	/** 보너스를 연달아 먹어도 이 간격(실제 초) 안에서는 한 번만 소리를 낸다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI|Sound", meta = (ClampMin = "0"))
	float BonusSoundCooldown = 0.08f;

private:
	UFUNCTION()
	void HandleRunStateChanged(EFRRunState NewState);

	UFUNCTION()
	void HandleRunFinished(const FFRRunResult& Result);

	UFUNCTION()
	void HandleBonusCollected(float Seconds);

	UFUNCTION()
	void HandleFallPresentationChanged(bool bActive);

	/** 시작·엔딩 연출 단계: 주행 화면을 숨기고, 엔딩이 원경에 닿으면 미뤄 둔 기록 창을 띄운다. */
	void HandlePresentationPhaseChanged(EFRPresentationPhase Phase);

	/** "FINISH!"·기록을 띄우고 잠시 뒤 선택 창을 연다. */
	void ShowFinishResult(const FFRRunResult& Result);

	/** 주행 화면은 타이틀(과 거기서 연 기록 화면)·연출 동안 숨긴다. */
	void RefreshRunHUDVisibility();

	/** HUD가 폰 빙의보다 먼저 시작하므로, 메뉴가 열린 채 빙의한 폰의 입력도 막는다. */
	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	void ShowFinishChoice();
	void HideFinish();
	void HandleRestartChosen();
	void HandleStayChosen();

	/** 일시정지 키: 주행 중이면 일시정지, 일시정지면 계속, 기록 화면이면 뒤로. 타이틀·도착 화면에서는 무시. */
	void HandlePauseRequested();
	void HandleMenuAction(EFRMenuAction Action);

	/** 메뉴 화면을 바꾸고 일시정지·주행 화면 표시·입력 모드를 맞춘다. */
	void SetScreen(EFRMenuScreen NewScreen);

	/** 이 코스 기록을 읽는다 (기록 저장과 같은 코스 이름 규칙: UFRRunSubsystem::FinishRun). */
	TArray<FFRRunRecord> GetCourseRecords() const;
	/** 이 코스 최고 기록 1건만 읽는다 (전체 배열 복사 방지). 기록이 없으면 false. */
	bool GetBestCourseRecord(FFRRunRecord& OutRecord) const;

	/** 화면·주행 상태에 맞춰 배경 음악 곡(타이틀·주행·도착)과 분위기(일시정지·낙하)를 고른다. */
	void RefreshMusic();

	/** 메뉴나 도착 선택 창이 열려 있으면 커서·UI 입력을 켜고 캐릭터 입력을 막는다. */
	void RefreshInputMode();

	template <typename TWidget> TWidget* CreateMenu(TSubclassOf<TWidget> Class, const TCHAR* ClassPropertyName);

	UPROPERTY(Transient)
	TObjectPtr<UFRRunHUDWidget> RunHUD;

	UPROPERTY(Transient)
	TObjectPtr<UFRFinishWidget> Finish;

	UPROPERTY(Transient)
	TObjectPtr<UFRTitleWidget> Title;

	UPROPERTY(Transient)
	TObjectPtr<UFRPauseWidget> Pause;

	UPROPERTY(Transient)
	TObjectPtr<UFRRecordsWidget> Records;

	TWeakObjectPtr<UFRRunSubsystem> RunSubsystem;
	TWeakObjectPtr<UFRPresentationSubsystem> PresentationSubsystem;
	TWeakObjectPtr<UFRMusicSubsystem> MusicSubsystem;
	/** 엔딩 연출이 끝나면 띄울 결과. */
	FFRRunResult PendingFinishResult;
	bool bFinishPending = false;
	TWeakObjectPtr<AFRPlayerController> FRController;

	UPROPERTY(Transient)
	TObjectPtr<UFRSoundSet> Sounds;
	/** 직전 주행 상태 (Ready → Running 전환에서만 출발 소리). */
	EFRRunState LastRunState = EFRRunState::Ready;
	/** 마지막 보너스 소리를 낸 실제 시간. */
	double LastBonusSoundTime = -1.0;
	FTimerHandle FinishChoiceTimer;

	EFRMenuScreen Screen = EFRMenuScreen::None;
	/** 기록 화면에서 뒤로 가면 돌아갈 화면. */
	EFRMenuScreen RecordsReturnScreen = EFRMenuScreen::None;
	bool bFinishChoiceOpen = false;
	bool bUIInputActive = false;
};
