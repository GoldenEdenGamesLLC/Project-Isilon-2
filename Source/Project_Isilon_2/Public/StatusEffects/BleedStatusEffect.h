// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StatusEffects/StatusEffect.h"
#include "BleedStatusEffect.generated.h"

/**
 * Fire - every application adds a stack and refreshes the duration.
 * Damage per tick = Stacks * DamagePerStack + applier's power bonus.
 * Stacks are lost when the Bleed runs out.
 */
UCLASS(Blueprintable)
class PROJECT_ISILON_2_API UBleedStatusEffect : public UStatusEffect
{
	GENERATED_BODY()

public:
	UBleedStatusEffect();

	virtual void AddStack(int32 AmountOfStacksToAdd) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Bleed", meta = (ClampMin = "1", ClampMax = "255"))
	int32 MaxStacks = 255;

	UPROPERTY(EditDefaultsOnly, Category = "Bleed")
	float DamagePerStack = 3.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Bleed")
	float TickInterval = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Bleed", meta = (ClampMin = "1"))
	int32 TickCount = 6;

	UPROPERTY(EditDefaultsOnly, Category = "Bleed|Scaling")
	float AttackPowerScaling = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Bleed", meta = (Categories = "Combat.DamageType"))
	FGameplayTag DamageType;

private:
	void TickBleed();

	int32 TicksRemaining = 0;
};
