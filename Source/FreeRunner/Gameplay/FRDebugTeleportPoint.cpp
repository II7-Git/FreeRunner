// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gameplay/FRDebugTeleportPoint.h"
#include "Gameplay/FRDebugTeleportSubsystem.h"
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"

namespace FRDebugTeleportPoint
{
	constexpr float LabelHeight = 150.f;
	constexpr float LabelWorldSize = 40.f;
}

AFRDebugTeleportPoint::AFRDebugTeleportPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(Root);
	Arrow->ArrowColor = FColor::Cyan;
	Arrow->bIsScreenSizeScaled = true;

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(Root);
	}

	EditorLabel = CreateEditorOnlyDefaultSubobject<UTextRenderComponent>(TEXT("EditorLabel"));
	if (EditorLabel)
	{
		EditorLabel->SetupAttachment(Root);
		EditorLabel->SetRelativeLocation(FVector(0.f, 0.f, FRDebugTeleportPoint::LabelHeight));
		EditorLabel->SetHorizontalAlignment(EHTA_Center);
		EditorLabel->SetWorldSize(FRDebugTeleportPoint::LabelWorldSize);
		EditorLabel->SetTextRenderColor(FColor::Cyan);
		EditorLabel->SetHiddenInGame(true);
	}
#endif
}

#if WITH_EDITOR
void AFRDebugTeleportPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (EditorLabel)
	{
		EditorLabel->SetText(FText::FromString(FString::Printf(TEXT("[%d] %s"), SlotIndex, *Label)));
	}
}
#endif

void AFRDebugTeleportPoint::BeginPlay()
{
	Super::BeginPlay();

	if (UFRDebugTeleportSubsystem* Subsystem = GetWorld()->GetSubsystem<UFRDebugTeleportSubsystem>())
	{
		Subsystem->RegisterPoint(this);
	}
}

void AFRDebugTeleportPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UFRDebugTeleportSubsystem* Subsystem = World->GetSubsystem<UFRDebugTeleportSubsystem>())
		{
			Subsystem->UnregisterPoint(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}
