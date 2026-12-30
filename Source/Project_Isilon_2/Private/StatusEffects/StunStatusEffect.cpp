// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/StunStatusEffect.h"

#include "TimerManager.h"

void UStunStatusEffect::AddStack(int32 AmountOfStacksToAdd)
{
	Stacks = 1;

	UE_LOG(LogTemp, Warning, TEXT("[STUN] Stunned %s"), *GetNameSafe(GetTarget()));

	if(FTimerManager* TimerManager = GetTimerManager())
	{
		TimerManager->SetTimer(TimerHandle, this, &UStunStatusEffect::RemoveSelf, Duration, false);
	}
}
