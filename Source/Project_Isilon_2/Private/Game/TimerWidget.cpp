// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/TimerWidget.h"
#include "Game/TimerGameState.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

void UTimerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    const UWorld* World = GetWorld();
    const ATimerGameState* GS = World ? World->GetGameState<ATimerGameState>() : nullptr;
    if(!GS || !TimerText)
    {
        return;
    }

    const int32 Seconds = GS->GetElapsedSeconds();
    if(Seconds != LastShownSeconds)
    {
        LastShownSeconds = Seconds;
        TimerText->SetText(FText::FromString(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60)));
    }
}