// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemies/EnemyCharacter.h"

#include "Data/EnemySpawner.h"
#include "Data/EnemyAIStats.h"
#include "Enemies/EnemyAIController.h"
#include "Enemies/EnemyHealthBarWidget.h"
#include "StatusEffects/StatusEffectComponent.h"
#include "Libraries/GameplayAbilitySystemLibrary.h"
#include "Data/GameplayTags.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"

// Sets default values
AEnemyCharacter::AEnemyCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	bReplicates = true;
	SetReplicateMovement(true);

	HealthBarWidgetComp = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBarWidget"));
	HealthBarWidgetComp->SetupAttachment(RootComponent);

	HealthBarWidgetComp->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	HealthBarWidgetComp->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBarWidgetComp->SetDrawSize(FVector2D(150.f, 15.f));

	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 400.0f, 0.0f);

	GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
}

// Called when the game starts or when spawned
void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Health bar visibility is purely cosmetic, so a dedicated server has nothing to check
	if(GetNetMode() != NM_DedicatedServer)
	{
		CheckHealthBarVisibility();
		GetWorldTimerManager().SetTimer(DistanceCheckTimerHandle, this, &AEnemyCharacter::CheckHealthBarVisibility, 0.15f, true);
	}
}

// Called every frame
void AEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called to bind functionality to input
void AEnemyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

//START ENEMY INTERFACING
AActor* AEnemyCharacter::GetEnemyActor_Implementation()
{
	return this;
}

bool AEnemyCharacter::IsEnemyActive_Implementation()
{
	return bPoolActive;
}

FVector AEnemyCharacter::GetEnemyTargetLocation_Implementation()
{
	return GetActorLocation();
}
//END ENEMY INTERFACING

//Start Damage Taking Section
float AEnemyCharacter::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if(!HasAuthority())
	{
		return 0.0f;
	}

	if(!bPoolActive)
	{
		return 0.0f;
	}

	float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	// Health now lives in GAS; HandleHealthChanged mirrors it back and handles death
	TMap<FGameplayTag, float> DamageByType;
	DamageByType.Add(GameplayTags::Combat::DamageTypes::Physical, ActualDamage);
	UGameplayAbilitySystemLibrary::ApplyGASDamage(this, DamageCauser, EventInstigator, DamageByType);

	return ActualDamage;
}

void AEnemyCharacter::HandleHealthChanged(float OldHealth, float NewHealth)
{
	MeleeEnemyCurrentHealth = NewHealth;
	//UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s took %.1f damage. Health: %.1f"), *GetName(), OldHealth - NewHealth, MeleeEnemyCurrentHealth);
	
	if(UEnemyHealthBarWidget* HealthWidget = Cast<UEnemyHealthBarWidget>(HealthBarWidgetComp->GetUserWidgetObject()))
	{
		if(NewHealth > 0.0f)
		{
			HealthWidget->UpdateHealthBar(MeleeEnemyCurrentHealth, MaxHealth);
		}
	}

	if(bPoolActive && OldHealth > 0.0f && NewHealth <= 0.0f)
	{
		if(IsValid(OwningSpawner.Get()))
		{
			OwningSpawner.Get()->ReturnMeleeEnemyToPool(this);
		}
	}
}

void AEnemyCharacter::CheckHealthBarVisibility()
{
	if(!HealthBarWidgetComp)
	{
		return;
	}

	// Runs on every machine against that machine's own player (the host on a listen server),
	// so each player only sees the bars of enemies near them. Nothing here is replicated.
	const APlayerController* LocalPC = GEngine->GetFirstLocalPlayerController(GetWorld());
	const APawn* LocalPawn = LocalPC ? LocalPC->GetPawn() : nullptr;

	bool bShowBar = LocalPawn && FVector::DistSquared(LocalPawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(MaxHealthBarDistance);

	// Only trace once in range. WorldStatic only, so other enemies and players don't hide the bar.
	if(bShowBar)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HealthBarSight), false);
		Params.AddIgnoredActor(this);
		Params.AddIgnoredActor(LocalPawn);

		bShowBar = !GetWorld()->LineTraceTestByObjectType(LocalPawn->GetPawnViewLocation(), HealthBarWidgetComp->GetComponentLocation(), FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	}

	if(HealthBarWidgetComp->IsVisible() != bShowBar)
	{
		HealthBarWidgetComp->SetVisibility(bShowBar);
	}
}

void AEnemyCharacter::OnRep_MeleeEnemyCurrentHealth()
{
	//UE_LOG(LogTemp, Warning, TEXT("[CLIENT] MeleeEnemyCurrentHealth = %s health Updated: %.1f"), *GetName(), MeleeEnemyCurrentHealth);

	// HandleHealthChanged only runs on the server, so clients refresh their bar here
	if(UEnemyHealthBarWidget* HealthWidget = Cast<UEnemyHealthBarWidget>(HealthBarWidgetComp->GetUserWidgetObject()))
	{
		HealthWidget->UpdateHealthBar(MeleeEnemyCurrentHealth, MaxHealth);
	}

	//TODO:
	//1. Hit Reaction (Knockback, hit reaction)
}

void AEnemyCharacter::OnRep_MaxHealth()
{
	//UE_LOG(LogTemp, Warning, TEXT("[CLIENT] MaxHealth = %s health Updated: %.1f"), *GetName(), MaxHealth);
}

void AEnemyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEnemyCharacter, MeleeEnemyCurrentHealth);
	DOREPLIFETIME(AEnemyCharacter, bPoolActive);
	DOREPLIFETIME(AEnemyCharacter, MaxHealth);
}

//End Damage Taking Section

//Begin Enemy Object Pooling
void AEnemyCharacter::ApplyPoolState()
{
	SetActorHiddenInGame(!bPoolActive);
	SetActorEnableCollision(bPoolActive);
	SetActorTickEnabled(bPoolActive);

	if(bPoolActive)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	else
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
}

void AEnemyCharacter::OnRep_PoolActive()
{
	ApplyPoolState();
}

void AEnemyCharacter::ActivateFromPool(const FVector& SpawnLocation, const FRotator& SpawnRotation, const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient)
{
	if(!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(AttackCooldownTimerHandle);
	bCanAttack = true;

	// Get health and damage based off of damage coefficient.
	ApplyDifficulty(DifficultyStats, RuntimeCoefficient);

	SetActorLocationAndRotation(SpawnLocation, SpawnRotation, false, nullptr, ETeleportType::TeleportPhysics);

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	bPoolActive = true;

	ApplyPoolState();

	if(AEnemyAIController* EC = Cast<AEnemyAIController>(GetController()))
	{
		EC->ResumeFromPooling();
	}

	ForceNetUpdate();
}

void AEnemyCharacter::DeactivateForPool()
{
	if(!HasAuthority())
	{
		return;
	}
	
	bPoolActive = false;

	//before DisableMovement, clearing a stun/root restores movement
	StatusEffectComponent->ClearAllStatusEffects();

	GetWorldTimerManager().ClearTimer(AttackCooldownTimerHandle);
	bCanAttack = true;

	//stop movement
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	if(AEnemyAIController* EnemyController = Cast<AEnemyAIController>(GetController()))
	{
		EnemyController->StopMovement();
		EnemyController->ClearFocus(EAIFocusPriority::Gameplay);
		EnemyController->PauseForPooling();
	}

	ApplyPoolState();
	ForceNetUpdate();
}
//End Enemy Object Pooling

//Enemy Scaling
void AEnemyCharacter::ApplyDifficulty(const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient)
{
	if(!DifficultyStats)
	{
		UE_LOG(LogTemp, Error, TEXT("[DIFFICULTY ERROR]: %s received NULL DifficultyStats! RuntimeCoefficient = %.3f"), *GetName(), RuntimeCoefficient);
		
		MaxHealth = MeleeEnemyBaseHealth;
		MeleeEnemyCurrentHealth = MaxHealth;
		Damage = BaseDamage;
		GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
		InitHealthAttributes(MaxHealth);

		return;
	}

	const float HealthScaling = FMath::Pow(RuntimeCoefficient, 1.0f);
	const float DamageScaling = FMath::Pow(RuntimeCoefficient, 0.6f);

	const float currentHealthCoefficient = DifficultyStats->GetEnemyHealthCoefficient() * HealthScaling;
	const float currentDamageCoefficient = DifficultyStats->GetEnemyDamageCoefficient() * DamageScaling;

	//speed only scales with difficulty, not runtime growth
	GetCharacterMovement()->MaxWalkSpeed = MovementSpeed * DifficultyStats->GetEnemySpeedCoefficient();
	
	MaxHealth = MeleeEnemyBaseHealth * currentHealthCoefficient;
	MeleeEnemyCurrentHealth = MaxHealth;
	Damage = BaseDamage * currentDamageCoefficient;
	InitHealthAttributes(MaxHealth);

	UE_LOG(LogTemp, Warning, TEXT("[MELEE ENEMY] Spawning new enemy from pool = %s."), *GetNameSafe(this));
	UE_LOG(LogTemp, Warning, TEXT("[MELEE ENEMY] Spawning Enemy health set to = %f."), MaxHealth);

	if(UEnemyHealthBarWidget* HealthWidget = Cast<UEnemyHealthBarWidget>(HealthBarWidgetComp->GetUserWidgetObject()))
	{
		HealthWidget->UpdateHealthBar(MeleeEnemyCurrentHealth, MaxHealth);
	}

	// UE_LOG(LogTemp, Warning, TEXT("[DIFFICULTY] %s | RuntimeCoefficient: %.3f | HealthScale: %.3f | DamageScale: %.3f"),*GetName(), RuntimeCoefficient, HealthScaling, DamageScaling);
	// UE_LOG(LogTemp, Warning, TEXT("[MELEE RANGED SCALING] CurrentHealthCoefficient = %f, CurrentDamageCoefficient = %f."), currentHealthCoefficient, currentDamageCoefficient);
	// UE_LOG(LogTemp, Warning, TEXT("[MELEE RANGED SCALING] CurrentHealth = %f, CurrentDamage = %f."), MeleeEnemyCurrentHealth, Damage);
}
//End Enemy Scaling

//Start Attack
void AEnemyCharacter::PerformAttack(AActor* Target)
{
	if(!HasAuthority())
	{
		return;
	}

	if(!IsValid(Target))
	{
		return;
	}

	const float DistanceSquared = FVector::DistSquared2D(GetActorLocation(), Target->GetActorLocation());

	if(DistanceSquared > FMath::Square(AttackRange))
	{
		return;
	}

	const FVector Start = GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	const FVector End = Target->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);

	//UE_LOG(LogTemp, Warning, TEXT("[MELEE ENEMY ATTACK] %s attacked %s for %.1f damage."), *GetName(), *Target->GetName(), Damage);
	UGameplayStatics::ApplyDamage(Target, Damage, GetController(), this, UDamageType::StaticClass());
	MulticastAttackVFX(Start, End, true);
}

void AEnemyCharacter::ResetAttackCooldown()
{
	bCanAttack = true;
}

void AEnemyCharacter::MulticastAttackVFX_Implementation(FVector Start, FVector End, bool bHit)
{
	const FColor LineColor = bHit ? FColor::Red : FColor::Green;
	DrawDebugLine(GetWorld(), Start, End, LineColor, false, 1.0f, 0, 5.0f);

	DrawDebugSphere(GetWorld(), End, 15.0f, 12, LineColor, false, 1.0f);
}

void AEnemyCharacter::TryAttack(AActor* Target)
{
	if(!HasAuthority())
	{
		return;
	}

	if(!bPoolActive)
	{
		return;
	}

	if(!bCanAttack)
	{
		return;
	}

	if(!IsValid(Target))
	{
		return;
	}

	const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Target->GetActorLocation());
	
	if(DistanceSquared > FMath::Square(AttackRange))
	{
		return;
	}

	bCanAttack = false;
	PerformAttack(Target);
	GetWorldTimerManager().SetTimer(AttackCooldownTimerHandle, this, &AEnemyCharacter::ResetAttackCooldown, AttackCooldown, false);
}
//End Attack