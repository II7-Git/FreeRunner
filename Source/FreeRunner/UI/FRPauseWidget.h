// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/FRMenuWidget.h"
#include "FRPauseWidget.generated.h"

class UButton;

/** 일시정지 화면 (WBP_Pause의 부모). RESUME / RESTART / RECORDS / TITLE. */
UCLASS(Abstract)
class FREERUNNER_API UFRPauseWidget : public UFRMenuWidget
{
	GENERATED_BODY()

public:
	virtual UButton* GetDefaultFocusButton() const override { return ResumeButton; }

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RestartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> RecordsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> TitleButton;

private:
	UFUNCTION()
	void HandleResume();

	UFUNCTION()
	void HandleRestart();

	UFUNCTION()
	void HandleRecords();

	UFUNCTION()
	void HandleTitle();
};
