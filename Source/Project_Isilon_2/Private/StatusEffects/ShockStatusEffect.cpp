// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/ShockStatusEffect.h"

#include "StatusEffects/StunStatusEffect.h"
#include "StatusEffects/StatusEffectComponent.h"
#include "Data/GameplayTags.h"
#include "TimerManager.h"

UShockStatusEffect::UShockStatusEffect()
{
	DamageType = GameplayTags::Combat::DamageTypes::Lightning;
	StunEffectClass = UStunStatusEffect::StaticClass();
}

void UShockStatusEffect::AddStack(int32 AmountOfStacksToAdd)
{
	UStatusEffectComponent* Component = GetOwnerComponent();
	if(!Component)
	{
		return;
	}

	//no building stacks while already stunned
	if(Component->HasStatusEffect(UStunStatusEffect::StaticClass()))
	{
		if(Stacks <= 0)
		{
			RemoveSelf();
		}
		return;
	}

	//stacks past max are lost, one overload per application
	Stacks += AmountOfStacksToAdd;

	UE_LOG(LogTemp, Warning, TEXT("[SHOCK] %s stacks = %d"), *GetNameSafe(GetTarget()), Stacks);

	if(Stacks >= MaxStacks)
	{
		Stacks = 1;
		//read before RemoveSelf, this effect is done after that
		const float DamageAmount = OverloadDamage + GetInstigatorPowerBonus(SpellPowerScaling, AttackPowerScaling);
		const FGameplayTag OverloadDamageType = DamageType;
		const TSubclassOf<UStunStatusEffect> StunClass = StunEffectClass;

		DealStatusDamage(DamageAmount, OverloadDamageType);
		RemoveSelf();

		//overload damage might have killed it
		if(StunClass && IsTargetActive())
		{
			Component->ApplyStatusEffect(StunClass, nullptr, Stacks);
		}
		return;
	}

	//refresh stack duration
	if(FTimerManager* TimerManager = GetTimerManager())
	{
		TimerManager->SetTimer(TimerHandle, this, &UShockStatusEffect::RemoveSelf, StackDuration, false);
	}
}
