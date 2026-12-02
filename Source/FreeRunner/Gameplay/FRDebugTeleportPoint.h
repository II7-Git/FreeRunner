// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FRDebugTeleportPoint.generated.h"

class UArrowComponent;
class UBillboardComponent;
class UTextRenderComponent;

/**
 * 개발용 순간이동 지점. 레벨에 배치하고 슬롯 번호(1~9)를 지정하면,
 * 플레이 중 같은 숫자 키를 눌러 이 위치·방향으로 이동한다. (Shipping 빌드에서는 키가 바인딩되지 않는다)
 * 시작할 때 UFRDebugTeleportSubsystem에 스스로 등록한다.
 */
UCLASS()
class FREERUNNER_API AFRDebugTeleportPoint : public AActor
{
	GENERATED_BODY()

public:
	AFRDebugTeleportPoint();

	/** 이 지점을 부르는 숫자 키 (1~9, 10 = 0 키). 같은 번호가 여러 개면 먼저 등록된 지점이 쓰인다. */
	UPROPERTY(
		EditInstanceOnly, BlueprintReadOnly, Category = "FreeRunner|Debug", meta = (ClampMin = "1", ClampMax = "10"))
	int32 SlotIndex = 1;

	/** 이동할 때 화면에 표시할 구역 이름. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "FreeRunner|Debug")
	FString Label = TEXT("Zone");

#if WITH_EDITOR
	virtual void OnConstruction(const FTransform& Transform) override;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 캐릭터 발 위치 기준. 이동 시 캡슐 반높이만큼 올려서 놓는다. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Debug")
	TObjectPtr<USceneComponent> Root;

	/** 도착 후 바라볼 방향. */
	UPROPERTY(VisibleAnywhere, Category = "FreeRunner|Debug")
	TObjectPtr<UArrowComponent> Arrow;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Sprite;

	/** 에디터 뷰포트에서 "[번호] 이름"을 보여 준다. */
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> EditorLabel;
#endif
};
