// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/EnemyInterface.h"
#include "Enemies/EnemyCharacterBase.h"
#include "EnemyCharacter.generated.h"


class AEnemySpawner;
class UEnemyAIStats;
class UWidgetComponent;

UCLASS()
class PROJECT_ISILON_2_API AEnemyCharacter : public AEnemyCharacterBase, public IEnemyInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AEnemyCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	// ===========================================
	// Stats
	// ===========================================

	FTimerHandle DistanceCheckTimerHandle;
	void CheckHealthBarVisibility();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="UI")
	TObjectPtr<UWidgetComponent> HealthBarWidgetComp;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	float MaxHealthBarDistance = 2000.0f;
	
	UPROPERTY(EditDefaultsOnly, Category="Stats")
	// float MeleeEnemyBaseHealth = 85.0f;
	float MeleeEnemyBaseHealth = 1000.0f;

	UPROPERTY(ReplicatedUsing = OnRep_MeleeEnemyCurrentHealth, VisibleAnywhere, BlueprintReadOnly, Category="Stats")
	float MeleeEnemyCurrentHealth = 85.0f;

	UPROPERTY(EditDefaultsOnly, Category="Stats")
	float BaseDamage = 6.0f;

	UPROPERTY(ReplicatedUsing = OnRep_MaxHealth, VisibleAnywhere, BlueprintReadOnly, Category="Stats")
	float MaxHealth;
	float Damage;

	void ApplyDifficulty(const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient);

	virtual void HandleHealthChanged(float OldHealth, float NewHealth) override;

	UFUNCTION()
	void OnRep_MeleeEnemyCurrentHealth();

	UFUNCTION()
	void OnRep_MaxHealth();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ===========================================
	// Attack
	// ===========================================

	FTimerHandle AttackCooldownTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	float AttackRange = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	float AttackCooldown = 2.5f;

	bool bCanAttack = true;

	void PerformAttack(AActor* Target);
	void ResetAttackCooldown();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAttackVFX(FVector Start, FVector End, bool bHit);

	// ===========================================
	// Object Pooling
	// ===========================================

	UPROPERTY(ReplicatedUsing = OnRep_PoolActive)
	bool bPoolActive = false;

	UFUNCTION()
	void OnRep_PoolActive();

	void ApplyPoolState();

	// walk speed before EnemySpeedCoefficient
	UPROPERTY(EditDefaultsOnly, Category="Stats")
	float MovementSpeed = 350.0f;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// ===========================================
	// ATTACK
	// ===========================================
	
	void TryAttack(AActor* Target);

	float GetAttackRange() const
	{
		return AttackRange;
	}

	// ===========================================
	// OBJECT POOLING
	// ===========================================

	void ActivateFromPool(const FVector& SpawnLocation, const FRotator& SpawnRotation, const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient);

	void DeactivateForPool();

	bool IsPoolActive() const
	{
		return bPoolActive;
	}

	void SetOwningSpawner(AEnemySpawner* Spawner)
	{
		OwningSpawner = Spawner;
	}
	
	// ===========================================
	// ENEMY INTERFACE
	// ===========================================
	
	virtual AActor* GetEnemyActor_Implementation() override;

	virtual bool IsEnemyActive_Implementation() override;

	virtual FVector GetEnemyTargetLocation_Implementation() override;

private:
	UPROPERTY()
	TObjectPtr<AEnemySpawner> OwningSpawner;
};
