// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/RootStatusEffect.h"

#include "TimerManager.h"

void URootStatusEffect::AddStack(int32 AmountOfStacksToAdd)
{
	UE_LOG(LogTemp, Warning, TEXT("[ROOT] Rooted %s"), *GetNameSafe(GetTarget()));

	if(FTimerManager* TimerManager = GetTimerManager())
	{
		TimerManager->SetTimer(TimerHandle, this, &URootStatusEffect::RemoveSelf, Duration, false);
	}
}
