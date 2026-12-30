// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/StatusEffect.h"

#include "StatusEffects/StatusEffectComponent.h"
#include "AbilitySystem/TagAttributeSet.h"
#include "Libraries/GameplayAbilitySystemLibrary.h"
#include "Interfaces/EnemyInterface.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

void UStatusEffect::Initialize(UStatusEffectComponent* InOwnerComponent, AActor* InInstigator)
{
	OwnerComponent = InOwnerComponent;

	//latest applier owns the damage
	if(IsValid(InInstigator))
	{
		InstigatorActor = InInstigator;
	}
}

void UStatusEffect::OnRemoved()
{
	if(FTimerManager* TimerManager = GetTimerManager())
	{
		TimerManager->ClearTimer(TimerHandle);
	}
}

UWorld* UStatusEffect::GetWorld() const
{
	const UStatusEffectComponent* Component = OwnerComponent.Get();
	return Component ? Component->GetWorld() : nullptr;
}

AActor* UStatusEffect::GetTarget() const
{
	const UStatusEffectComponent* Component = OwnerComponent.Get();
	return Component ? Component->GetOwner() : nullptr;
}

ACharacter* UStatusEffect::GetTargetCharacter() const
{
	return Cast<ACharacter>(GetTarget());
}

bool UStatusEffect::IsTargetActive() const
{
	AActor* Target = GetTarget();
	return IsValid(Target) && Target->Implements<UEnemyInterface>() && IEnemyInterface::Execute_IsEnemyActive(Target);
}

void UStatusEffect::RemoveSelf()
{
	if(UStatusEffectComponent* Component = OwnerComponent.Get())
	{
		Component->RemoveStatusEffect(GetClass());
	}
}

float UStatusEffect::GetInstigatorSpellPowerBonus(float SpellPowerScaling) const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(InstigatorActor.Get());
	if(!ASC)
	{
		return 0.0f;
	}

	const float SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);

	return (SpellPower * SpellPowerScaling);
}

float UStatusEffect::GetInstigatorAttackPowerBonus(float AttackPowerScaling) const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(InstigatorActor.Get());
	if(!ASC)
	{
		return 0.0f;
	}

	const float AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);

	UE_LOG(LogTemp, Error, TEXT("[ATTACK POWER PULL] Attack Power = %f, Attack Power Scaling = %f"), AttackPower, AttackPower * AttackPowerScaling);
	UE_LOG(LogTemp, Error, TEXT("[ATTACK POWER PULL] CurrentPlayer = %s"), *GetNameSafe(ASC->GetOwner()));
	return (AttackPower * AttackPowerScaling);
}

void UStatusEffect::DealStatusDamage(float Amount, const FGameplayTag& DamageType) const
{
	AActor* Target = GetTarget();
	if(!IsValid(Target) || Amount <= 0.0f)
	{
		return;
	}

	AActor* Instigator = InstigatorActor.Get();
	const APawn* InstigatorPawn = Cast<APawn>(Instigator);

	TMap<FGameplayTag, float> DamageByType;
	DamageByType.Add(DamageType, Amount);
	UGameplayAbilitySystemLibrary::ApplyGASDamage(Target, Instigator, InstigatorPawn ? InstigatorPawn->GetController() : nullptr, DamageByType);
}

FTimerManager* UStatusEffect::GetTimerManager() const
{
	const UWorld* World = GetWorld();
	return World ? &World->GetTimerManager() : nullptr;
}
