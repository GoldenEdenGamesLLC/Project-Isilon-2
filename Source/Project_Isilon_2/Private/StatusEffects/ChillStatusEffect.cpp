// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/ChillStatusEffect.h"

#include "StatusEffects/RootStatusEffect.h"
#include "StatusEffects/StatusEffectComponent.h"
#include "TimerManager.h"

UChillStatusEffect::UChillStatusEffect()
{
	RootEffectClass = URootStatusEffect::StaticClass();
}

void UChillStatusEffect::AddStack(int32 AmountOfStacksToAdd)
{
	UStatusEffectComponent* Component = GetOwnerComponent();
	if(!Component)
	{
		return;
	}

	//already rooted, don't start stacking again until it ends
	if(Component->HasStatusEffect(URootStatusEffect::StaticClass()))
	{
		if(Stacks <= 0)
		{
			RemoveSelf();
		}
		return;
	}

	//stacks past max are lost, the root takes over
	Stacks += AmountOfStacksToAdd;

	UE_LOG(LogTemp, Warning, TEXT("[CHILL] %s stacks = %d"), *GetNameSafe(GetTarget()), Stacks);

	if(Stacks >= MaxStacks && RootEffectClass)
	{
		Stacks = 1;
		const TSubclassOf<URootStatusEffect> RootClass = RootEffectClass;
		RemoveSelf();
		Component->ApplyStatusEffect(RootClass, nullptr, Stacks);
		return;
	}

	//refresh stack duration
	if(FTimerManager* TimerManager = GetTimerManager())
	{
		TimerManager->SetTimer(TimerHandle, this, &UChillStatusEffect::RemoveSelf, StackDuration, false);
	}
}

float UChillStatusEffect::GetMoveSpeedMultiplier() const
{
	return 1.0f - FMath::Min(Stacks * SlowPerStack, MaxSlow);
}
