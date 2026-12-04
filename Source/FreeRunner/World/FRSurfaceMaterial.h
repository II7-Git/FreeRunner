// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ChildActorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

/**
 * 건물·옥상 오브젝트 키트가 조각(자식 액터)의 겉모습 재질을 바꿀 때 쓰는 도우미 (2026-12-01, 아트 분위기 확인 1단계).
 * 자식 액터는 로드·PIE 때 템플릿에서 다시 만들어져 재질이 사라지므로, 키트가 조립·등록·게임 시작 때마다 다시 씌운다.
 * 충돌·파쿠르 판정은 건드리지 않고 보이는 재질만 바꾼다.
 */
namespace FRSurfaceMaterial
{
	/** 자식 액터의 모든 스태틱 메시 슬롯에 재질을 씌운다. 재질이 비어 있으면 원래(샘플 격자) 재질을 그대로 둔다. */
	inline void ApplyToChild(const UChildActorComponent* Component, UMaterialInterface* Material)
	{
		if (!IsValid(Component) || !IsValid(Material))
		{
			return;
		}
		AActor* Child = Component->GetChildActor();
		if (!IsValid(Child))
		{
			return;
		}
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Child);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (Mesh->GetMaterial(Slot) != Material)
				{
					Mesh->SetMaterial(Slot, Material);
				}
			}
		}
		// 샘플 블록은 치수 글자("1.3 M")를 띄운다. 겉모습을 입힌 조각에서는 숨긴다.
		TInlineComponentArray<UTextRenderComponent*> Texts(Child);
		for (UTextRenderComponent* Text : Texts)
		{
			if (Text->IsVisible())
			{
				Text->SetVisibility(false);
			}
		}
	}
}
