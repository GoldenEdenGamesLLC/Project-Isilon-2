// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StatusEffects/StatusEffect.h"
#include "BurnStatusEffect.generated.h"

/**
 * Fire - every application adds a stack and refreshes the duration.
 * Damage per tick = Stacks * DamagePerStack + applier's power bonus.
 * Stacks are lost when the burn runs out.
 */
UCLASS(Blueprintable)
class PROJECT_ISILON_2_API UBurnStatusEffect : public UStatusEffect
{
	GENERATED_BODY()

public:
	UBurnStatusEffect();

	virtual void AddStack(int32 AmountOfStacksToAdd) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Burn", meta = (ClampMin = "1", ClampMax = "255"))
	int32 MaxStacks = 255;

	UPROPERTY(EditDefaultsOnly, Category = "Burn")
	float DamagePerStack = 3.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Burn")
	float TickInterval = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Burn", meta = (ClampMin = "1"))
	int32 TickCount = 4;

	UPROPERTY(EditDefaultsOnly, Category = "Burn|Scaling")
	float SpellPowerScaling = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Burn|Scaling")
	float AttackPowerScaling = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Burn", meta = (Categories = "Combat.DamageType"))
	FGameplayTag DamageType;

private:
	void TickBurn();

	int32 TicksRemaining = 0;
};
