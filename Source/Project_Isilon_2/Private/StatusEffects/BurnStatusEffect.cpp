// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/BurnStatusEffect.h"

#include "Data/GameplayTags.h"
#include "TimerManager.h"

UBurnStatusEffect::UBurnStatusEffect()
{
	DamageType = GameplayTags::Combat::DamageTypes::Fire;
}

void UBurnStatusEffect::AddStack(int32 AmountOfStacksToAdd)
{
	Stacks = FMath::Min(Stacks + AmountOfStacksToAdd, MaxStacks);
	TicksRemaining = TickCount;

	UE_LOG(LogTemp, Warning, TEXT("[BURN] %s stacks = %d"), *GetNameSafe(GetTarget()), Stacks);

	FTimerManager* TimerManager = GetTimerManager();
	if(TimerManager && !TimerManager->IsTimerActive(TimerHandle))
	{
		TimerManager->SetTimer(TimerHandle, this, &UBurnStatusEffect::TickBurn, TickInterval, true);
	}
}

void UBurnStatusEffect::TickBurn()
{
	//burn ran out or the enemy died / went back to the pool, stacks are lost
	if(!IsTargetActive() || TicksRemaining <= 0)
	{
		RemoveSelf();
		return;
	}

	TicksRemaining--;

	const float DamageAmount = (DamagePerStack * Stacks) + GetInstigatorPowerBonus(SpellPowerScaling, AttackPowerScaling);
	DealStatusDamage(DamageAmount, DamageType);
}
