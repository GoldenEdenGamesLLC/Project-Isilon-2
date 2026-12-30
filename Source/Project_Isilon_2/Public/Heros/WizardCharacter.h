// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Heros/HeroCharacterBase.h"
#include "Logging/LogMacros.h"
#include "WizardCharacter.generated.h"

class UInputMappingContext;
class UInteractionComponent;
class UInputAction;
class UUserWidget;
class ACharacter;
class UNiagaraSystem;
class USoundBase;
class AWizardChaosBolt;
class AWizardMeteor;

class UStatusEffect;

struct FInputActionInstance;
struct FInputActionValue;

UCLASS()
class PROJECT_ISILON_2_API AWizardCharacter : public AHeroCharacterBase
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AWizardCharacter();
	// Called every frame
	virtual void Tick(float DeltaTime) override;
	
	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// Server only. A Chaos Bolt hit something, explode in a circle around the impact point
	void ChaosBoltExploded(const FVector& ImpactPoint, AActor* DirectHitActor, const FGameplayTag& DamageType);

	// Server only. A pooled meteor landed, Target is null for ground meteors, those are just for show
	void MeteorImpact(FVector ImpactLocation, TWeakObjectPtr<AActor> Target, FGameplayTag DamageType);

	// every machine, a pooled meteor started falling
	void NotifyMeteorFalling(const FVector& SkyLocation, const FVector& ImpactLocation, float FallTime);

protected:
	
	/** Movement Speeds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float WalkSpeed = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float SprintSpeed = 700.0f;

	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void PawnClientRestart() override;

	//Jump overrides
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//replicated overrides
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//Dash FX hooks for the Blueprint, called on every machine
	UFUNCTION(BlueprintImplementableEvent, Category = "Dashing")
	void OnDashStart(FVector Location);

	UFUNCTION(BlueprintImplementableEvent, Category = "Dashing")
	void OnDashEnd(FVector Location);

	//Meteor Shower FX hooks for the Blueprint, called on every machine
	UFUNCTION(BlueprintImplementableEvent, Category = "Meteor Shower")
	void OnMeteorShowerStarted(float Duration, float Radius);

	UFUNCTION(BlueprintImplementableEvent, Category = "Meteor Shower")
	void OnMeteorShowerEnded();

	// a meteor starts falling from SkyLocation, lands on ImpactLocation after FallTime
	UFUNCTION(BlueprintImplementableEvent, Category = "Meteor Shower")
	void OnMeteorFalling(FVector SkyLocation, FVector ImpactLocation, float FallTime);

	UFUNCTION(BlueprintImplementableEvent, Category = "Meteor Shower")
	void OnMeteorImpact(FVector ImpactLocation);

private:
	// ===========================================
	// Jump
	// ===========================================

	int32 JumpTotals = 0;
	bool bCanJumpCooldown = true;
	FTimerHandle JumpCooldownTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category = "Jumping")
	float JumpCooldownTime = 0.15f;
	
	void JumpPressed();
	void ResetJumpCooldown();

	// ===========================================
	// Dash
	// ===========================================

	bool bCanDash = true;
	bool bIsDashing = false;
	float LastServerDashTime = -1000.0f;

	FTimerHandle DashCooldownTimerHandle;
	FTimerHandle DashDurationTimerHandle;

	//capsule responses we swap out while dashing, put back after
	ECollisionResponse PreviousPawnCollisionResponse = ECR_Block;
	ECollisionResponse PreviousProjectileCollisionResponse = ECR_Block;

	//components we hid on dash start, so only those get shown again
	TArray<TWeakObjectPtr<USceneComponent>> DashHiddenComponents;

	//owner hides itself locally, everyone else follows this
	UPROPERTY(ReplicatedUsing = OnRep_DashHidden)
	bool bDashHidden = false;

	//server only, TakeDamage ignores every hit while this is set
	bool bDashInvincible = false;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashStrength = 8000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashDuration = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashCooldownTime = 4.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing|FX")
	TObjectPtr<UNiagaraSystem> DashStartVFX;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing|FX")
	TObjectPtr<UNiagaraSystem> DashEndVFX;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing|FX")
	TObjectPtr<USoundBase> DashStartSound;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing|FX")
	TObjectPtr<USoundBase> DashEndSound;

	void DashPressed();
	void StartDash(const FVector& DashDirection);
	void StopDash();
	void ResetDashCooldown();
	void SetDashHidden(bool bShouldHide);
	void EnterGhostMode();
	void ExitGhostMode();
	void PlayDashFX(const FVector& Location, bool bStart);

	UFUNCTION()
	void OnRep_DashHidden();

	UFUNCTION(Server, Reliable)
	void ServerDash(FVector_NetQuantizeNormal DashDirection);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastDashFX(FVector_NetQuantize Location, bool bStart);

	// ===========================================
	// Wizard Chaos Bolt - Basic Attack
	// ===========================================

	float OneSecond = 1.0f;
	bool bCanBasicAttack = true;
	bool bFaceAimWhileAttacking = false;
	
	FTimerHandle BasicAttackCooldownTimerHandle;
	FTimerHandle BasicAttackWindupTimerHandle;
	FTimerHandle BasicAttackFacingTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float BaseAttackSpeed = 1.0f; //Beginning attack speed

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float AttackSpeedRatio = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float MaxAttackSpeed = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt", meta=(ClampMin="0.0", ClampMax="1.0"))
	float WindupPercent = 0.125f;

	float GetAttackSpeed() const;
	void ApplyBasicAttackHit();
	void CancelBasicAttackWindup();
	
	// one bolt per element, pick the Blueprint child for each
	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	TSubclassOf<AWizardChaosBolt> LightningChaosBoltClass;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	TSubclassOf<AWizardChaosBolt> FireChaosBoltClass;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	TSubclassOf<AWizardChaosBolt> FrostChaosBoltClass;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	TSubclassOf<AWizardChaosBolt> CelestialChaosBoltClass;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float BasicAttackDamage = 20.0f; //base damage

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	int32 ChaosBoltElementalStacks = 1;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt", meta = (Categories = "Combat.DamageType"))
	FGameplayTagContainer ElementalBasicAttackDamageTypes;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt", meta = (ClampMin = "1"))
	int32 ChaosBoltPoolSize = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float BasicAttackStartDistance = 40.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float BasicAttackEndDistance = 10000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack - Chaos Bolt Ability|Bolt")
	float ChaosBoltExplosionRadius = 100.0f;

	// server only
	UPROPERTY()
	TArray<TObjectPtr<AWizardChaosBolt>> ChaosBoltPool;

	void FillChaosBoltPool();
	TSubclassOf<AWizardChaosBolt> GetChaosBoltClass(const FGameplayTag& DamageType) const;
	AWizardChaosBolt* GetPooledChaosBolt(const FGameplayTag& DamageType);
	AWizardChaosBolt* SpawnPooledChaosBolt(TSubclassOf<AWizardChaosBolt> BoltClass);

	void BasicAttackPressed();
	void PerformBasicAttack();

	UFUNCTION(Server, Reliable)
	void ServerBasicAttack();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastChaosBoltExplosionFX(FVector Origin, FColor ElementColor);

	void BasicAttackCompleted();
	
	// ===========================================
	// Wizard Controlled Chaos Blast
	// ===========================================

	bool bCanControlChaosBlast = true;
	
	bool bCurrentlySelecting = false;
	bool bElementSelected = false;
	uint8 CurrentElement = 0;
	float ControlledChaosBlastNextElementTime = 0.55f;

	FTimerHandle ResetControlledChaosCooldown;
	FTimerHandle ControlledChaosChooseElementTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category = "Controlled Chaos Blast")
	uint8 ControlledChaosBlastElementalDamageType = 0;

	UPROPERTY(EditDefaultsOnly, Category = "Controlled Chaos Blast")
	float ControlledChaosBlastCooldown = 8.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Controlled Chaos Blast")
	float ControlledChaosBlastEndDistance = 1000.0f;

	void ControlledChaosBlastPressed();

	void SelectingElement();

	//UFUNCTION(Server, Reliable)
	void ConeExplosion(const FVector& AimDirection);

	// client sends where the camera is aiming, the cone fires that way
	UFUNCTION(Server, Reliable)
	void ServerPerformControlledChaosBlast(FVector_NetQuantizeNormal AimDirection);

	void ResetControlledChaosBlastCompleted();

	// ===========================================
	// Wizard Cone Explosion
	// ===========================================

	UPROPERTY(EditDefaultsOnly, Category = "Cone Explosion")
	float ConeExplosionDamage = 45.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "1"))
	int32 ConeExplosionElementalStacks = 5;

	// circle around the wizard where the cone starts, hits enemies hugging you
	UPROPERTY(EditDefaultsOnly, Category = "Cone Explosion")
	float ConeExplosionInnerRadius = 150.0f;

	// full width of the cone in degrees
	UPROPERTY(EditDefaultsOnly, Category = "Cone Explosion", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float ConeExplosionAngle = 60.0f;

	// Element -> status effect added per hit (Fire = Burn, Frost = Chill, Lightning = Shock).
	// Tune the effects on their own classes / Blueprint children, see Source/.../StatusEffects
	UPROPERTY(EditDefaultsOnly, Category = "Cone Explosion|Status Effects", meta = (Categories = "Combat.DamageType"))
	TMap<FGameplayTag, TSubclassOf<UStatusEffect>> ElementStatusEffects;
	void ApplyElementalStacks(AActor* EnemyActor, const FGameplayTag& DamageType, int32 AmountOfStacksToAdd);

	// Celestial
	UPROPERTY(EditDefaultsOnly, Category = "Cone Explosion|Celestial", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CelestialDamageMultiplicationStrength = 2.0f;

	bool IsInConeExplosion(const FVector& Origin, const FVector& ConeDirection, const FVector& EnemyLocation) const;
	void GetEnemiesInRadius(const FVector& Origin, float Radius, TSet<AActor*>& OutEnemies) const;
	static FColor GetElementColor(const FGameplayTag& DamageType);
	void ApplyConeExplosionEffect(AActor* EnemyActor, const FGameplayTag& DamageType);

	void ConeExplosionCelestialDamage(AActor* EnemyActor);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastConeExplosionFX(FVector Origin, FVector ConeDirection, FColor ElementColor);

	// ===========================================
	// Meteor Shower - Ultimate - Wizard
	// ===========================================

	bool bCanMeteorShower = true;
	bool bMeteorShowerActive = false;

	FTimerHandle MeteorShowerCooldownTimerHandle;
	FTimerHandle MeteorShowerDurationTimerHandle;
	FTimerHandle MeteorShowerSpawnTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorShowerCooldown = 20.0f;

	// how long meteors keep falling
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorShowerDuration = 8.0f;

	// circle around the wizard meteors fall in, it moves with the wizard
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorShowerRadius = 2500.0f;

	// one meteor every this many seconds (8s / 0.16s = 50 meteors), they take turns going through the enemies in the circle
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "0.05"))
	float MeteorSpawnInterval = 0.16f;

	// pick the Blueprint child with the meteor mesh / VFX
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	TSubclassOf<AWizardMeteor> MeteorClass;

	// meteors spawned up front, more get added if they ever run out
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "1"))
	int32 MeteorPoolSize = 45;

	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorDamage = 60.0f;

	// damage percent scaling with spellpower and then with damage coefficient
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "1"))
	float MeteorDamageModifier = 2.0f;

	// blast around each impact, every enemy inside takes the hit (the meteor's own target always does)
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorImpactRadius = 250.0f;

	// how far a meteor can land from the enemy it picked, so they don't all land dead center
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorTargetScatter = 75.0f;

	// time from spawning in the sky to hitting the ground, gives players something to see
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "0.0"))
	float MeteorFallTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower")
	float MeteorSpawnHeight = 1500.0f;

	// how far off straight down the meteors come in, 0 = straight down, 45 = as far sideways as down
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "0.0", ClampMax = "80.0"))
	float MeteorFallAngle = 35.0f;

	// every shower picks one random side for its meteors to come from, each meteor wanders this many degrees off that side
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float MeteorFallYawVariance = 15.0f;

	// side the current shower's meteors come from, picked when the shower starts
	float MeteorShowerFallYaw = 0.0f;

	// each meteor picks one of these at random for its damage type
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (Categories = "Combat.DamageType"))
	FGameplayTagContainer MeteorDamageTypes;

	// Frost/Lightning/Fire stacks added per hit, Celestial has no stacks and hits a second time instead
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower", meta = (ClampMin = "0"))
	int32 MeteorElementStacks = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower|FX")
	TObjectPtr<UNiagaraSystem> MeteorImpactVFX;

	// impact VFX gets turned off after this long, otherwise a looping system never goes away
	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower|FX", meta = (ClampMin = "0.0"))
	float MeteorImpactVFXLifetime = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Meteor Shower|FX")
	TObjectPtr<USoundBase> MeteorImpactSound;

	// server only
	UPROPERTY()
	TArray<TObjectPtr<AWizardMeteor>> MeteorPool;

	// enemies still waiting for their turn this round, refilled from the circle once it runs dry
	TArray<TWeakObjectPtr<AActor>> MeteorTargetQueue;

	void FillMeteorPool();
	AWizardMeteor* GetPooledMeteor();
	AWizardMeteor* SpawnPooledMeteor();

	void MeteorShowerPressed();
	// every tick drops one meteor on the next enemy in the circle, or on the ground when there are none
	void SpawnMeteor();
	void DropMeteor(const FVector& ImpactLocation, AActor* Target);
	AActor* PickNextMeteorTarget();
	void EndMeteorShower();
	void ResetMeteorShowerCooldown();
	// random spot on the ground in the circle
	bool PickMeteorGroundSpot(FVector& OutImpactLocation) const;

	UFUNCTION(Server, Reliable)
	void ServerMeteorShower();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastMeteorShowerStateFX(bool bStarted);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastMeteorImpactFX(FVector_NetQuantize ImpactLocation, FColor ElementColor);

	// ===========================================
	// Stats
	// ===========================================
	
	UPROPERTY(ReplicatedUsing = OnRep_CurrentHealth, EditDefaultsOnly, Category = "Defense")
	float CurrentHealth = 96.0f;
	
	float BaseHealth = 96.0f;
	float MaxHealth = 96.0f;

	float DamageCoefficient = 1.5f;

	float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser);
	virtual void HandleHealthChanged(float OldHealth, float NewHealth) override;
	virtual void GetDefaultHealth(float& OutHealth, float& OutMaxHealth) const override;

	UFUNCTION()
	void OnRep_CurrentHealth();

	// ===========================================
	// Inputs
	// ===========================================
	
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Move;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Sprint;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Jump;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Look;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Dash;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_BasicAttack;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Interact;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_Ultimate;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> IA_ControlledChaos;

	void Move(const FInputActionValue& val);
	void MoveCompleted(const FInputActionValue& val);
	void Look(const FInputActionValue& val);

	// ===========================================
	// Sprint
	// ===========================================

	// locally controlled only, W (forward input) is being held right now
	bool bMovingForward = false;

	// owner sets it right away, server gets told so they agree on the walk speed
	bool bIsSprinting = false;

	// Ctrl while holding W starts it, letting go of W stops it
	void StartSprint();
	void StopSprint();
	void SetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	// ===========================================
	// Interaction
	// ===========================================

	// interaction range + interact logic lives here, IA_Interact just calls into it
	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<UInteractionComponent> InteractionComponent;

	void InteractWithObject(const FInputActionValue& val);

	// ===========================================
	// Camera
	// ===========================================

	UPROPERTY(VisibleAnywhere, Category=Camera)
	class USpringArmComponent* cameraBoom;

	UPROPERTY(VisibleAnywhere, Category=Camera)
	class UCameraComponent* followCamera;

	// ===========================================
	// Crosshairs
	// ===========================================

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UUserWidget> CrosshairWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> CrosshairWidget;
};
