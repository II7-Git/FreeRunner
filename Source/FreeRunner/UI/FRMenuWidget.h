// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FRMenuWidget.generated.h"

class UButton;
class UWidgetAnimation;

/** 메뉴 버튼이 고른 행동. AFRHUD가 받아 화면을 바꾼다. */
enum class EFRMenuAction : uint8
{
	Start,
	Resume,
	Restart,
	Records,
	Back,
	Title,
	Quit,
};

DECLARE_MULTICAST_DELEGATE_OneParam(FFRMenuActionSignature, EFRMenuAction);

/**
 * 타이틀·일시정지·기록 화면의 공통 부모.
 * 버튼 선택은 OnMenuAction으로 AFRHUD에 알리고, 화면 전환·입력 모드·일시정지는 HUD가 맡는다.
 */
UCLASS(Abstract)
class FREERUNNER_API UFRMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 화면이 열릴 때 HUD가 부른다. 등장 애니메이션을 틀고 기본 버튼에 포커스를 준다. */
	void OpenMenu();

	/** 열렸을 때 키보드·패드 포커스를 받을 버튼. */
	virtual UButton* GetDefaultFocusButton() const PURE_VIRTUAL(UFRMenuWidget::GetDefaultFocusButton, return nullptr;);

	FFRMenuActionSignature OnMenuAction;

protected:
	virtual void NativeDestruct() override;

	void BroadcastAction(EFRMenuAction Action) { OnMenuAction.Broadcast(Action); }

	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> OpenAnim;
};
