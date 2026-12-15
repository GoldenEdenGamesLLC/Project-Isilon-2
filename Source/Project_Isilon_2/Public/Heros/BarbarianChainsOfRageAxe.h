// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BarbarianChainsOfRageAxe.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;


// everything clients need to fly the axe themselves
USTRUCT()
struct FChainsOfRageAxeLaunch
{
	GENERATED_BODY()

	UPROPERTY()
	bool bActive = false;

	// server decided where the axe landed, clients snap to it
	UPROPERTY()
	bool bLanded = false;

	UPROPERTY()
	FVector_NetQuantize Start;

	UPROPERTY()
	FVector_NetQuantizeNormal Direction;

	UPROPERTY()
	FVector_NetQuantize LandedLocation;

	// bumps every throw so reusing the axe always replicates
	UPROPERTY()
	uint8 LaunchId = 0;
};

UCLASS()
class PROJECT_ISILON_2_API ABarbarianChainsOfRageAxe : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ABarbarianChainsOfRageAxe();

	virtual void Tick(float DeltaTime) override;

	// Server only. Throws the axe, the owning Barbarian is told where it lands
	void ThrowAxe(const FVector& Start, const FVector& Direction);
	// Server only. Hides the axe until the next throw
	void ReturnToBarbarian();

	bool IsInUse() const { return Launch.bActive; }
	bool HasLanded() const { return Launch.bLanded; }

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Chains of Rage")
	TObjectPtr<USphereComponent> CollisionSphere;

	// visual only, plug the axe mesh in on the Blueprint child
	UPROPERTY(VisibleAnywhere, Category = "Chains of Rage")
	TObjectPtr<UStaticMeshComponent> AxeMesh;

	UPROPERTY(VisibleAnywhere, Category = "Chains of Rage")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	// degrees per second the mesh tumbles while flying
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage")
	float AxeSpinRate = 1080.0f;

	// safety net, an axe still flying after this never found land and comes back with no chains
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage")
	float MaxFlightTime = 10.0f;

	// debug sphere while the axe has no mesh / VFX of its own
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage")
	bool bDrawDebugAxe = true;

	UPROPERTY(ReplicatedUsing = OnRep_Launch)
	FChainsOfRageAxeLaunch Launch;

	FTimerHandle FlightTimerHandle;

	// enemies already cut this throw, server only
	UPROPERTY()
	TSet<TObjectPtr<AActor>> DamagedEnemies;

	UFUNCTION()
	void OnRep_Launch();

	// flew for MaxFlightTime without hitting land
	void FlightExpired();
	void Land(const FVector& LandedLocation);

	UFUNCTION()
	void OnAxeHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// flew through an enemy, damage it and keep flying
	UFUNCTION()
	void OnAxeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
