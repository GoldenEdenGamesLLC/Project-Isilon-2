// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/EnemyInterface.h"
#include "Enemies/EnemyCharacterBase.h"
#include "EnemyRangedCharacter.generated.h"

class AController;
class AEnemySpawner;
class UEnemyAIStats;
class AEnemyRangedProjectile;
class UWidgetComponent;

UCLASS()
class PROJECT_ISILON_2_API AEnemyRangedCharacter : public AEnemyCharacterBase, public IEnemyInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AEnemyRangedCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void PossessedBy(AController* NewController) override;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="UI")
	TObjectPtr<UWidgetComponent> HealthBarWidgetComp;

	FTimerHandle DistanceCheckTimerHandle;
	void CheckHealthBarVisibility();

	UPROPERTY(EditDefaultsOnly, Category="UI")
	float MaxHealthBarDistance = 2000.0f;

	UPROPERTY(EditDefaultsOnly, Category="Health")
	float RangedEnemyBaseHealth = 45.0f;
	
	UPROPERTY(ReplicatedUsing = OnRep_RangedEnemyCurrentHealth, VisibleAnywhere, BlueprintReadOnly, Category="Health")
	float RangedEnemyCurrentHealth = 45.0f;

	UPROPERTY(EditDefaultsOnly, Category="Stats")
	float BaseDamage = 8.0f;

	// fly speed before EnemySpeedCoefficient
	UPROPERTY(EditDefaultsOnly, Category="Stats")
	float BaseFlySpeed = 200.0f;

	UPROPERTY(ReplicatedUsing = OnRep_MaxHealth, VisibleAnywhere, BlueprintReadOnly, Category="Stats")
	float MaxHealth;
	float Damage;

	void ApplyDifficulty(const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient);

	virtual void HandleHealthChanged(float OldHealth, float NewHealth) override;

	UFUNCTION()
	void OnRep_RangedEnemyCurrentHealth();
	
	UFUNCTION()
	void OnRep_MaxHealth();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ===========================================
	// Telegraph
	// ===========================================

	FTimerHandle TelegraphTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category="Combat|Telegraph")
	float TelegraphUpdateInterval = 0.05f;

	float TelegraphStartTime = 0.0f;
	bool bTelegraphActive = false;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastStartCastTelegraphVFX(AActor* Target);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastStopCastTelegraphVFX();

	void DrawCastTelegraph();

	// ===========================================
	// Ranged Cast Attack
	// ===========================================

	FTimerHandle RangedCastingTimerHandle;
	FTimerHandle RangedCastCooldownTimerHandle;

	TWeakObjectPtr<AActor> CastingTarget;
	TWeakObjectPtr<AActor> TelegraphTarget;

	UPROPERTY(EditDefaultsOnly, Category="Combat", meta = (ClampMin = "0.0"))
	float CastEnterDistance = 400.0f;

	UPROPERTY(EditDefaultsOnly, Category="Combat", meta = (ClampMin = "0.0"))
	float CastExitDistance = 650.0f;
	
	UPROPERTY(EditDefaultsOnly, Category="Combat")
	float CastingCooldown = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	float CastingTime = 1.0f;

	float CastStartTime = 0.0f;

	bool bCanCast = true;
	bool bIsCasting = false;

	void BeginCast(AActor* Target);
	void CompleteCast();
	void PerformCast(AActor* Target);

	void ResetCastCooldown();
	void CancelCast();

	// ===========================================
	// Projectile
	// ===========================================

	// swap in the Blueprint child that has the projectile mesh
	UPROPERTY(EditDefaultsOnly, Category="Combat|Projectile")
	TSubclassOf<AEnemyRangedProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category="Combat|Projectile", meta = (ClampMin = "1"))
	int32 ProjectilePoolSize = 3;

	// how far a projectile flies before going back to the pool
	UPROPERTY(EditDefaultsOnly, Category="Combat|Projectile", meta = (ClampMin = "0.0"))
	float ProjectileMaxRange = 1500.0f;

	// how far in front of the enemy the projectile leaves from
	UPROPERTY(EditDefaultsOnly, Category="Combat|Projectile")
	float ProjectileStartDistance = 60.0f;

	UPROPERTY()
	TArray<TObjectPtr<AEnemyRangedProjectile>> ProjectilePool;

	void FillProjectilePool();
	AEnemyRangedProjectile* GetPooledProjectile();
	AEnemyRangedProjectile* SpawnPooledProjectile();

	UPROPERTY(ReplicatedUsing = OnRep_PoolActive)
	bool bPoolActive = false;

	UFUNCTION()
	void OnRep_PoolActive();

	void ApplyPoolState();
public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// ===========================================
	// ATTACK
	// ===========================================
	
	void TryCast(AActor* Target);
	void ResetBasicCast();

	// Server only. One of this enemy's projectiles hit a hero
	void ProjectileHit(AActor* HitActor);
	
	float GetCastEnterDistance() const
	{
		return CastEnterDistance;
	}

	float GetCastExitDistance() const
	{
		return CastExitDistance;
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
