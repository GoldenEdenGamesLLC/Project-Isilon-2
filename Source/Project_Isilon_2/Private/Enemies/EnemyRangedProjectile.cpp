// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemies/EnemyRangedProjectile.h"

#include "Enemies/EnemyRangedCharacter.h"
#include "Interfaces/EnemyInterface.h"
#include "Data/CollisionChannels.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

AEnemyRangedProjectile::AEnemyRangedProjectile()
{
	bReplicates = true;
	//pooled projectiles sit parked somewhere, keep them on every client
	bAlwaysRelevant = true;

	PrimaryActorTick.bCanEverTick = true;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(15.0f);
	//ignores ECC_Projectile, so it flies straight through other projectiles
	CollisionSphere->SetCollisionObjectType(ECC_Projectile);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);

	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	//overlap pawns so the projectile flies through other enemies instead of popping on them
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionSphere->SetGenerateOverlapEvents(true);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CollisionSphere->SetCanEverAffectNavigation(false);
	CollisionSphere->CanCharacterStepUpOn = ECB_No;
	RootComponent = CollisionSphere;

	ProjectileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProjectileMesh"));
	ProjectileMesh->SetupAttachment(CollisionSphere);
	ProjectileMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ProjectileMesh->SetCanEverAffectNavigation(false);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	//slower than the wizard's bolt so players can dodge it
	ProjectileMovement->InitialSpeed = 1500.0f;
	ProjectileMovement->MaxSpeed = 1500.0f;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bAutoActivate = false;

	SetActorHiddenInGame(true);
}

void AEnemyRangedProjectile::BeginPlay()
{
	Super::BeginPlay();

	CollisionSphere->OnComponentHit.AddDynamic(this, &AEnemyRangedProjectile::OnProjectileHit);
	CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &AEnemyRangedProjectile::OnProjectileOverlap);

	//don't pop on the enemy that owns the pool
	if(AActor* Enemy = GetOwner())
	{
		CollisionSphere->IgnoreActorWhenMoving(Enemy, true);
	}
}

void AEnemyRangedProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEnemyRangedProjectile, Launch);
}

void AEnemyRangedProjectile::LaunchProjectile(const FVector& Start, const FVector& Direction, float MaxRange)
{
	Launch.bActive = true;
	Launch.Start = Start;
	Launch.Direction = Direction.GetSafeNormal();
	Launch.LaunchId++;

	OnRep_Launch();

	GetWorldTimerManager().SetTimer(LifeTimerHandle, this, &AEnemyRangedProjectile::ReturnToPool, MaxRange / ProjectileMovement->InitialSpeed, false);
}

void AEnemyRangedProjectile::ReturnToPool()
{
	GetWorldTimerManager().ClearTimer(LifeTimerHandle);

	Launch.bActive = false;
	OnRep_Launch();
}

void AEnemyRangedProjectile::OnRep_Launch()
{
	if(!Launch.bActive)
	{
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetActorHiddenInGame(true);
		return;
	}

	SetActorLocationAndRotation(Launch.Start, Launch.Direction.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
	ProjectileMesh->SetRelativeRotation(FRotator::ZeroRotator);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetActorHiddenInGame(false);

	//a hit stops the movement and clears the updated component, so hook it back up every launch
	ProjectileMovement->SetUpdatedComponent(CollisionSphere);
	ProjectileMovement->Velocity = Launch.Direction * ProjectileMovement->InitialSpeed;
	ProjectileMovement->Activate(true);
}

void AEnemyRangedProjectile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if(bDrawDebugProjectile && !IsHidden())
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), CollisionSphere->GetScaledSphereRadius(), 8, FColor::Purple, false, -1.0f);
	}
}

void AEnemyRangedProjectile::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if(!HasAuthority())
	{
		SetActorHiddenInGame(true);
		return;
	}

	if(!Launch.bActive)
	{
		return;
	}

	ReturnToPool();
}

void AEnemyRangedProjectile::OnProjectileOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if(!HasAuthority())
	{
		return;
	}

	if(!Launch.bActive)
	{
		return;
	}

	if(!IsValid(OtherActor) || OtherActor == GetOwner())
	{
		return;
	}

	//only the body counts, heroes carry big WorldDynamic trigger spheres (interaction range) that would pop it early
	if(!OtherComp || OtherComp->GetCollisionObjectType() != ECC_Pawn)
	{
		return;
	}

	//no friendly fire, fly through other enemies
	if(OtherActor->Implements<UEnemyInterface>())
	{
		return;
	}

	if(AEnemyRangedCharacter* Enemy = Cast<AEnemyRangedCharacter>(GetOwner()))
	{
		Enemy->ProjectileHit(OtherActor);
	}

	ReturnToPool();
}
