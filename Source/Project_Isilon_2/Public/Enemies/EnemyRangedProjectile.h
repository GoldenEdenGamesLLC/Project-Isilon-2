// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyRangedProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

// everything clients need to fly a projectile themselves
USTRUCT()
struct FEnemyRangedProjectileLaunch
{
	GENERATED_BODY()

	UPROPERTY()
	bool bActive = false;

	UPROPERTY()
	FVector_NetQuantize Start;

	UPROPERTY()
	FVector_NetQuantizeNormal Direction;

	// bumps every launch so reusing a projectile always replicates
	UPROPERTY()
	uint8 LaunchId = 0;
};

// Ranged enemy attack projectile, pooled by the ranged enemy.
// Server launches it, clients fly their own copy from the replicated launch.
UCLASS()
class PROJECT_ISILON_2_API AEnemyRangedProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEnemyRangedProjectile();

	virtual void Tick(float DeltaTime) override;

	// Server only
	void LaunchProjectile(const FVector& Start, const FVector& Direction, float MaxRange);
	void ReturnToPool();

	bool IsInUse() const { return Launch.bActive; }

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Enemy Projectile")
	TObjectPtr<USphereComponent> CollisionSphere;

	// visual only, plug the projectile mesh in on the Blueprint child
	UPROPERTY(VisibleAnywhere, Category = "Enemy Projectile")
	TObjectPtr<UStaticMeshComponent> ProjectileMesh;

	UPROPERTY(VisibleAnywhere, Category = "Enemy Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	// debug sphere while the projectile has no mesh / VFX of its own
	UPROPERTY(EditDefaultsOnly, Category = "Enemy Projectile")
	bool bDrawDebugProjectile = true;

	UPROPERTY(ReplicatedUsing = OnRep_Launch)
	FEnemyRangedProjectileLaunch Launch;

	FTimerHandle LifeTimerHandle;

	UFUNCTION()
	void OnRep_Launch();

	// hit land, the projectile is done
	UFUNCTION()
	void OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// flew into a pawn, damage heroes and pass through other enemies
	UFUNCTION()
	void OnProjectileOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
