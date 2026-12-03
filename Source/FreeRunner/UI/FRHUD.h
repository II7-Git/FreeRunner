// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Core/FRTypes.h"
#include "FRHUD.generated.h"

class UFRRunHUDWidget;
class UFRFinishWidget;
class UFRRunSubsystem;

/**
 * 게임 HUD. 주행 화면과 도착 화면 위젯을 만들어 띄우고, 도착 선택 창이 열린 동안의 입력 모드를 맡는다.
 * BP_FRHUD가 위젯 클래스를 지정하고, GM_FR이 HUD 클래스로 쓴다 (게임플레이 코드는 이 클래스를 모른다).
 */
UCLASS(Abstract)
class FREERUNNER_API AFRHUD : public AHUD
{
	GENERATED_BODY()

public:
	AFRHUD();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRRunHUDWidget> RunHUDClass;

	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	TSubclassOf<UFRFinishWidget> FinishClass;

	/** "FINISH!"가 뜬 뒤 결과 선택 창이 뜨기까지 (초). */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI", meta = (ClampMin = "0"))
	float FinishChoiceDelay = 1.5f;

	/** 도착 화면은 주행 화면 위에 그린다. */
	UPROPERTY(EditDefaultsOnly, Category = "FreeRunner|UI")
	int32 FinishZOrder = 10;

private:
	UFUNCTION()
	void HandleRunStateChanged(EFRRunState NewState);

	UFUNCTION()
	void HandleRunFinished(const FFRRunResult& Result);

	void ShowFinishChoice();
	void HideFinish();
	void HandleRestartChosen();
	void HandleStayChosen();
	/** 선택 창이 열린 동안 커서·UI 입력을 켜고 캐릭터 입력을 막는다. */
	void SetChoiceInputMode(bool bChoiceOpen);

	UPROPERTY(Transient)
	TObjectPtr<UFRRunHUDWidget> RunHUD;

	UPROPERTY(Transient)
	TObjectPtr<UFRFinishWidget> Finish;

	TWeakObjectPtr<UFRRunSubsystem> RunSubsystem;
	FTimerHandle FinishChoiceTimer;
	bool bChoiceInputActive = false;
};
