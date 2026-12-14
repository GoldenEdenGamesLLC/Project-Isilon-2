// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "WizardChaosBolt.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

// everything clients need to fly a bolt themselves
USTRUCT()
struct FChaosBoltLaunch
{
	GENERATED_BODY()

	UPROPERTY()
	bool bActive = false;

	UPROPERTY()
	FVector_NetQuantize Start;

	UPROPERTY()
	FVector_NetQuantizeNormal Direction;

	UPROPERTY()
	FColor Color = FColor::White;

	// bumps every launch so reusing a bolt always replicates
	UPROPERTY()
	uint8 LaunchId = 0;
};

// Wizard basic attack projectile, pooled by the wizard.
// Server launches it, clients fly their own copy from the replicated launch.
UCLASS()
class PROJECT_ISILON_2_API AWizardChaosBolt : public AActor
{
	GENERATED_BODY()

public:
	AWizardChaosBolt();

	virtual void Tick(float DeltaTime) override;

	// Server only
	void LaunchBolt(const FVector& Start, const FVector& Direction, const FGameplayTag& InDamageType, FColor Color, float MaxRange);
	void ReturnToPool();

	bool IsInUse() const { return Launch.bActive; }

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Chaos Bolt")
	TObjectPtr<USphereComponent> CollisionSphere;

	// visual only, plug the axe mesh in on the Blueprint child
	UPROPERTY(VisibleAnywhere, Category = "Chaos Bolt")
	TObjectPtr<UStaticMeshComponent> ChaosBoltMesh;

	UPROPERTY(VisibleAnywhere, Category = "Chaos Bolt")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	// debug sphere while the bolt has no mesh / VFX of its own
	UPROPERTY(EditDefaultsOnly, Category = "Chaos Bolt")
	bool bDrawDebugBolt = true;

	UPROPERTY(ReplicatedUsing = OnRep_Launch)
	FChaosBoltLaunch Launch;

	FGameplayTag DamageType;
	FTimerHandle LifeTimerHandle;

	UFUNCTION()
	void OnRep_Launch();

	UFUNCTION()
	void OnBoltHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
};
