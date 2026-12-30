// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "StatusEffectComponent.generated.h"

class UStatusEffect;

/**
 * Holds every status effect active on its owner (one instance per effect class).
 * Lives on AEnemyCharacterBase. Also owns the enemy's move speed / stun state,
 * so overlapping effects (chilled + rooted, rooted + stunned) restore correctly. Server only.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class PROJECT_ISILON_2_API UStatusEffectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStatusEffectComponent();

	static UStatusEffectComponent* FindOn(const AActor* Actor);

	// Adds AmountOfStacksToAdd stacks of EffectClass, creating it if it isn't active yet
	UStatusEffect* ApplyStatusEffect(TSubclassOf<UStatusEffect> EffectClass, AActor* Instigator, int32 AmountOfStacksToAdd);

	void RemoveStatusEffect(TSubclassOf<UStatusEffect> EffectClass);

	// True if any active effect is EffectClass or a child of it
	bool HasStatusEffect(TSubclassOf<UStatusEffect> EffectClass) const;

	// Ends everything, used when the enemy dies / goes back to the pool
	void ClearAllStatusEffects();

	// Re-reads every effect's move speed / stun, call after an effect changes them
	void RefreshMovement();

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UStatusEffect>> ActiveEffects;

	// Speeds before any slow/root, restored once nothing is slowing
	bool bHasSavedSpeed = false;
	float SavedMaxWalkSpeed = 0.0f;
	float SavedMaxFlySpeed = 0.0f;

	// Movement mode before a stun, walking for melee enemies, flying for ranged
	bool bActionsBlocked = false;
	TEnumAsByte<EMovementMode> SavedMovementMode = MOVE_Walking;
};
