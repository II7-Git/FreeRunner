// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FRDebugTeleportSubsystem.generated.h"

class AFRDebugTeleportPoint;
class APlayerController;

/**
 * 레벨의 개발용 순간이동 지점을 관리한다. 지점은 BeginPlay/EndPlay에서 스스로 등록·해제하므로
 * 액터를 매번 검색하지 않는다. (지점은 최대 10개라 배열 선형 검색으로 충분하다)
 */
UCLASS()
class FREERUNNER_API UFRDebugTeleportSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterPoint(AFRDebugTeleportPoint* Point);
	void UnregisterPoint(AFRDebugTeleportPoint* Point);

	/**
	 * 컨트롤러가 조종 중인 폰을 슬롯 번호의 지점으로 옮긴다.
	 * 파쿠르 동작 중이어도 몽타주와 이동 상태를 끊고 옮긴다.
	 * @return 지점을 찾아 이동했으면 true
	 */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Debug")
	bool TeleportToSlot(APlayerController* Controller, int32 SlotIndex);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AFRDebugTeleportPoint* FindPoint(int32 SlotIndex) const;

	TArray<TWeakObjectPtr<AFRDebugTeleportPoint>, TInlineAllocator<10>> Points;
};
