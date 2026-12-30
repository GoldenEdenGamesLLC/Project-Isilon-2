// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/BleedStatusEffect.h"

#include "Data/GameplayTags.h"
#include "TimerManager.h"

UBleedStatusEffect::UBleedStatusEffect()
{
	DamageType = GameplayTags::Combat::DamageTypes::Bleed;
}

void UBleedStatusEffect::AddStack(int32 AmountOfStacksToAdd)
{
	Stacks = FMath::Min(Stacks + AmountOfStacksToAdd, MaxStacks);
	TicksRemaining = TickCount;

	UE_LOG(LogTemp, Warning, TEXT("[Bleed] %s stacks = %d"), *GetNameSafe(GetTarget()), Stacks);

	FTimerManager* TimerManager = GetTimerManager();
	if(TimerManager && !TimerManager->IsTimerActive(TimerHandle))
	{
		TimerManager->SetTimer(TimerHandle, this, &UBleedStatusEffect::TickBleed, TickInterval, true);
	}
}

void UBleedStatusEffect::TickBleed()
{
	//Bleed ran out or the enemy died / went back to the pool, stacks are lost
	if(!IsTargetActive() || TicksRemaining <= 0)
	{
		RemoveSelf();
		return;
	}

	TicksRemaining--;

	const float DamageAmount = (DamagePerStack * Stacks) + GetInstigatorAttackPowerBonus(AttackPowerScaling);

    UE_LOG(LogTemp, Error, TEXT("[BLEED] %s (%s) stacks = %d, ticks left = %d, dealing %f damage."), *GetNameSafe(GetTarget()), *GetName(), Stacks, TicksRemaining, DamageAmount);
    DealStatusDamage(DamageAmount, DamageType);
}
