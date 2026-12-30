// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StatusEffects/StatusEffect.h"
#include "ChillStatusEffect.generated.h"

class URootStatusEffect;

/**
 * Frost - each stack slows more, at max stacks the target is rooted.
 * Stacks fall off if not reapplied within StackDuration.
 */
UCLASS(Blueprintable)
class PROJECT_ISILON_2_API UChillStatusEffect : public UStatusEffect
{
	GENERATED_BODY()

public:
	UChillStatusEffect();

	virtual void AddStack(int32 AmountOfStacksToAdd) override;
	virtual float GetMoveSpeedMultiplier() const override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Chill", meta = (ClampMin = "1"))
	int32 MaxStacks = 20;

	// move speed lost per stack (0.04 = 4% per stack)
	UPROPERTY(EditDefaultsOnly, Category = "Chill", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlowPerStack = 0.04f;

	// slow never goes past this before the root kicks in
	UPROPERTY(EditDefaultsOnly, Category = "Chill", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxSlow = 0.9f;

	UPROPERTY(EditDefaultsOnly, Category = "Chill")
	float StackDuration = 10.0f;

	// applied at max stacks, leave empty for a slow that never roots
	UPROPERTY(EditDefaultsOnly, Category = "Chill")
	TSubclassOf<URootStatusEffect> RootEffectClass;
};
