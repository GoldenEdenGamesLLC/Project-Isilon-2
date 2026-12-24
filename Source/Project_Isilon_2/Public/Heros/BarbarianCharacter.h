// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Heros/HeroCharacterBase.h"
#include "Logging/LogMacros.h"
#include "Game/InteractionParams.h"
#include "BarbarianCharacter.generated.h"

class UInputMappingContext;
class AInteractableActor;
class USphereComponent;
class UInputAction;
class UUserWidget;
class ACharacter;
class ABarbarianChainsOfRageAxe;

struct FInputActionInstance;
struct FInputActionValue;

USTRUCT()
struct FChainsOfRageKnockbackData
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<ACharacter> Character = nullptr;

	FVector StartLocation = FVector::ZeroVector;
	FVector TargetLocation = FVector::ZeroVector;

	float StartTime = 0.0f;
	float ElapsedTime = 0.0f;
	float Duration = 0.6f;
	float ArcHeight = 300.0f;
};

UCLASS()
class PROJECT_ISILON_2_API ABarbarianCharacter : public AHeroCharacterBase
{
	GENERATED_BODY()
	
public:
	ABarbarianCharacter();
	
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// Server only. The thrown Chains of Rage axe hit land, chain enemies around it
	void ChainsOfRageAxeLanded(const FVector& ImpactPoint);
	// Server only. The thrown axe flew through an enemy
	void ChainsOfRageAxeHitEnemy(AActor* EnemyActor);

protected:
	
	/** Movement Speeds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float WalkSpeed = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float SprintSpeed = 700.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PawnClientRestart() override;

	//Jump overrides
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;
	
	//replicated overrides
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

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
	bool bDashStartedOnGround = false;

	FTimerHandle DashCooldownTimerHandle;
	FTimerHandle DashDurationTimerHandle;

	ECollisionResponse PreviousPawnCollisionResponse = ECR_Block;
	TSet<AActor*> damagedActorsByDash;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashStrength = 4000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashCapsuleHalfHeight = 40.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashDamageStartRadius = 40.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashDamageEndRadius = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashDamage = 40.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashCooldownTime = 4.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Dashing")
	float DashDuration = 0.20f;
	
	void DashPressed();
	void ResetDashCooldown();
	void StopDash();

	void HandleDashDamage();
	void EnterGhostMode();
	void ExitGhostMode();

	UFUNCTION(Server, Reliable)
	void ServerEnterGhostMode();

	UFUNCTION(Server, Reliable)
	void ServerExitGhostMode();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastDashHandlerFX(FVector Start, FVector End, bool bHit);

	// ===========================================
	// Basic Attack
	// ===========================================
	
	float OneSecond = 1.0f;
	bool bCanBasicAttack = true;
	FTimerHandle BasicAttackCooldownTimerHandle;
	FTimerHandle BasicAttackWindupTimerHandle;

	//local only, keeps the character facing the camera through the windup (rotation is client driven)
	bool bFaceAimWhileAttacking = false;
	FTimerHandle BasicAttackFacingTimerHandle;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float BaseAttackSpeed = 0.625f; //Beginning attack speed

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float AttackSpeedRatio = 0.625f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float MaxAttackSpeed = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack", meta=(ClampMin="0.0", ClampMax="1.0"))
	float WindupPercent = 0.25f;

	float GetAttackSpeed() const;
	void ApplyBasicAttackHit();
	void CancelBasicAttackWindup();

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float BasicAttackDamage = 20.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float BasicAttackHalfHeight = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float BasicAttackRadius = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float BasicAttackStartDistance = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Basic Attack")
	float BasicAttackEndDistance = 150.0f;

	void BasicAttackPressed();
	void PerformBasicAttack();

	UFUNCTION(Server, Reliable)
	void ServerBasicAttack();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBasicAttackFX(FVector Start, FVector End, bool bHit);

	void BasicAttackCompleted();

	// ===========================================
	// Chains of Rage - Ultimate - Barbarian
	// ===========================================
	
	bool bCanUltimate = true;
	bool bChainsOfRageActive = false;
	bool bChainsOfRageReactivationActive = false;

	FVector ChainsOfRageLeapStart = FVector::ZeroVector; 
	FVector ChainsOfRageLeapTarget = FVector::ZeroVector; 

	FTimerHandle UltimateCooldownTimerHandle;
	FTimerHandle ChainsOfRageTetherHandle;
	FTimerHandle ChainsOfRageDurationHandle;
	FTimerHandle ChainsOfRageKnockbackTimerHandle;
	FTimerHandle ChainsOfRageLeapTimerHandle;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> ChainsOfRageTargets;

	UPROPERTY()
	TArray<FChainsOfRageKnockbackData> ChainsOfRageKnockbackEnemies;

	FVector ChainsOfRageCenter;

	// how far the crosshair trace looks for an aim point, the axe itself flies until it hits land
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability")
	float ChainsOfRageThrowDistance = 2500.0f;

	// swap in the Blueprint child that has the axe mesh
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Axe")
	TSubclassOf<ABarbarianChainsOfRageAxe> ChainsOfRageAxeClass;

	// where on the Barbarian the axe leaves from
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Axe")
	FVector ChainsOfRageThrowOffset = FVector(50.0f, 0.0f, 50.0f);

	// one axe, spawned once on the server and reused every throw
	UPROPERTY()
	TObjectPtr<ABarbarianChainsOfRageAxe> ChainsOfRageAxe;

	void SpawnChainsOfRageAxe();

	// damage to each enemy the axe flies through
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Axe")
	float ChainsOfRageAxeLandingDamage = 35.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Axe")
	float ChainsOfRageAxeDamage = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability")
	float ChainsOfRageCooldownTime = 3.0f; //maybe lower time

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability")
	float ChainsOfRageLeapStartTime = 0.0f; //maybe lower time
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Tether")
	float ChainsOfRageTetherPullStrength = 5.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Tether")
	float ChainsOfRageMaxTetherDistance = 200.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Tether")
	float ChainsOfRageDuration = 3.0f; //maybe lower time

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Tether")
	float ChainsOfRageTetherGraceDistance = 50.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageReactivationBaseDamage = 55.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageReactivationLaunchSpeed = 1800.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageReactivationJumpZVelocity = 800.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageReactivationRadius = 3000.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageLeapDuration = 0.75f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageLeapArcHeight = 325.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Launch")
	float ChainsOfRageLeapUpdateRate = 0.016f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageEnemyLaunchStrength = 1600.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageEnemyLaunchZStrength = 450.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageSlamAffectedArea = 750.0f;
		
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageKnockbackDistance = 250.0f;	

	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageKnockbackArcHeight = 150.0f;	
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageKnockbackDuration = 0.8f;	
	
	UPROPERTY(EditDefaultsOnly, Category = "Chains of Rage Ability|Knockback")
	float ChainsOfRageKnockbackUpdateRate = 0.016f;

	void ChainsOfRagePressed();

	UFUNCTION(Server, Reliable)
	void ServerChainsOfRagePressed(FVector AimStart, FVector AimDirection);

	void ResetChainsOfRageCooldown();

	UFUNCTION(Server, Reliable)
	void ServerChainsOfRage(FVector AimStart, FVector AimDirection);

	void PostImpactChainsOfRage(const FVector& ImpactPoint);
	void UpdateChainsOfRageTethers();

	void ChainsOfRageReactivation();
	void UpdateChainsOfRageLeap();
	void ChainsOfRageSlam();
	
	void StartChainsOfRageKnockback(ACharacter* EnemyCharacter, const FVector& SlamCenter);
	void UpdateChainsOfRageKnockback();

	void EndChainsOfRage();

	// ===========================================
	// Massacre - Aggressive Ability - Barbarian
	// ===========================================

	bool bCanMassacre = true;
	int MaxMassacreAttackCount = 5;
	int MassacreAttackCount = 0;

	FTimerHandle MassacreCooldownTimerHandle;
	FTimerHandle MassacreAttackTimerHandle;
		
	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreAttackDamage = 45.0f; // * 5

	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreHalfHeight = 60.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreRadius = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreStartDistance = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreEndDistance = 150.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreCooldown = 3.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Massacre Ability")
	float MassacreAttackSpeed = 0.15f;

	void MassacrePressed();
	void ResetMassacreCooldown();

	void PerformMassacre();

	UFUNCTION(Server, Reliable)
	void ServerMassacre();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastMassacreFX(FVector Start, FVector End, bool bHit);
	
	// ===========================================
	// Stats
	// ===========================================
	
	UPROPERTY(ReplicatedUsing = OnRep_CurrentHealth, EditDefaultsOnly, Category = "Defense")
	float CurrentHealth = 144.0f;
	
	float BaseHealth = 144.0f;
	float MaxHealth = 144.0f;
	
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
	TObjectPtr<UInputAction> IA_Massacre;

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

	UPROPERTY(VisibleAnywhere, Category = "Interaction")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY()
	TObjectPtr<AInteractableActor> NearbyInteractable = nullptr;

	UFUNCTION()
	void OnInteractionSphereBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	void HandleInteractionOverlap(const FSphereInteractionParams& Params);

	UFUNCTION()
	void OnInteractionSphereEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	void InteractWithObject(const FInputActionValue& val);

	UFUNCTION(Server, Reliable)
	void ServerInteract(AInteractableActor* Interactable);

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
