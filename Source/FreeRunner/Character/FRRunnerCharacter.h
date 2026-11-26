// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FRRunnerCharacter.generated.h"

class UFRCharacterMovementComponent;

/**
 * FreeRunner 플레이어 캐릭터의 C++ 기반 클래스.
 * GASP의 SandboxCharacter_CMC 복제본(BP_FRRunner)이 이 클래스를 부모로 쓴다.
 * 이동 컴포넌트를 UFRCharacterMovementComponent로 교체하고, 게임 루프(착지·낙하·리스폰)를 UFRRunSubsystem에 연결한다.
 * 입력·속도 계산 등 샘플 로직은 BP에 그대로 두고, 새 기능만 C++로 추가한다.
 */
UCLASS(Abstract)
class FREERUNNER_API AFRRunnerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFRRunnerCharacter(const FObjectInitializer& ObjectInitializer);

	/** FreeRunner 이동 컴포넌트. 생성자에서 교체하므로 항상 유효하다. */
	UFUNCTION(BlueprintPure, Category = "FreeRunner|Character")
	UFRCharacterMovementComponent* GetFRMovementComponent() const;

	/**
	 * 진행 중인 파쿠르 동작(몽타주)과 이동 상태를 끊고 지정한 위치·방향으로 옮긴다.
	 * @param FeetTransform 캐릭터 발이 놓일 위치와 바라볼 방향 (Yaw만 쓴다)
	 */
	UFUNCTION(BlueprintCallable, Category = "FreeRunner|Character")
	void ResetForRespawn(const FTransform& FeetTransform);

	/** 월드 KillZ 아래로 떨어지면 액터를 지우는 대신 낙하로 처리해 리스폰한다. */
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;

	/**
	 * 샘플 BP는 Traversal이 안 될 때만 Jump를 부른다.
	 * 그때 앞에 2~3.5m 벽이 있으면 일반 점프 대신 벽 차고 오르기를 시작한다.
	 */
	virtual void Jump() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	/**
	 * 샘플 Traversal(AC_TraversalLogic의 TryTraversalAction)을 한 번 시도한다. BP_FRRunner가 구현한다.
	 * 벽 차고 오르기로 손이 가장자리에 닿았을 때 잡기·올라서기 동작으로 넘기는 데 쓴다.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "FreeRunner|Character")
	void RequestSampleTraversal();

private:
	void HandleWallRunUpReachedLedge();

	FDelegateHandle WallRunUpLedgeHandle;
};
