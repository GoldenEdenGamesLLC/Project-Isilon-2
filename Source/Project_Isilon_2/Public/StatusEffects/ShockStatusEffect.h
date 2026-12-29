// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StatusEffects/StatusEffect.h"
#include "ShockStatusEffect.generated.h"

class UStunStatusEffect;

/**
 * Lightning - builds stacks, at max stacks overloads for damage and stuns.
 * Stacks fall off if not reapplied within StackDuration.
 */
UCLASS(Blueprintable)
class PROJECT_ISILON_2_API UShockStatusEffect : public UStatusEffect
{
	GENERATED_BODY()

public:
	UShockStatusEffect();

	virtual void AddStack(int32 AmountOfStacksToAdd) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Shock", meta = (ClampMin = "1"))
	int32 MaxStacks = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Shock")
	float StackDuration = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Shock")
	float OverloadDamage = 50.0f;

	// 1.5 = the Wizard's old SpellPower * 1.5 DamageCoefficient
	UPROPERTY(EditDefaultsOnly, Category = "Shock|Scaling")
	float SpellPowerScaling = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Shock|Scaling")
	float AttackPowerScaling = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Shock", meta = (Categories = "Combat.DamageType"))
	FGameplayTag DamageType;

	// applied on overload, leave empty for damage only
	UPROPERTY(EditDefaultsOnly, Category = "Shock")
	TSubclassOf<UStunStatusEffect> StunEffectClass;
};
