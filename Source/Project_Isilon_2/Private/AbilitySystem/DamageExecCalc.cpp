// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/DamageExecCalc.h"

#include "AbilitySystem/TagAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Data/GameplayTags.h"
#include "Enemies/EnemyCharacterBase.h"
#include "Heros/HeroCharacterBase.h"

namespace
{
	struct FDamageStatics
	{
		// AttackPower / SpellPower are added to the base amount in AHeroCharacterBase::DealDamage
		// MultiHit is rolled in AHeroCharacterBase::DealDamage, each extra hit is its own effect
		FGameplayEffectAttributeCaptureDefinition CritChanceDef;
		FGameplayEffectAttributeCaptureDefinition CritMultiplierDef;

		// Target
		FGameplayEffectAttributeCaptureDefinition DamageNegationDef;
		// FGameplayEffectAttributeCaptureDefinition LightningResistanceDef;
		// FGameplayEffectAttributeCaptureDefinition FireResistanceDef;
		// FGameplayEffectAttributeCaptureDefinition FrostResistanceDef;
		// FGameplayEffectAttributeCaptureDefinition CelestialResistanceDef;
		// FGameplayEffectAttributeCaptureDefinition PoisonResistanceDef;

		// Elemental damage type tag -> target resistance it is reduced by
		// TMap<FGameplayTag, FGameplayEffectAttributeCaptureDefinition> ElementalResistances;

		FDamageStatics()
		{
			CritChanceDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetCritChanceAttribute(), EGameplayEffectAttributeCaptureSource::Source, false);
			CritMultiplierDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetCritMultiplierAttribute(), EGameplayEffectAttributeCaptureSource::Source, false);

			DamageNegationDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetDamageNegationAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
			// LightningResistanceDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetLightningResistanceAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
			// FireResistanceDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetFireResistanceAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
			// FrostResistanceDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetFrostResistanceAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
			// CelestialResistanceDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetCelestialResistanceAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
			// PoisonResistanceDef = FGameplayEffectAttributeCaptureDefinition(UTagAttributeSet::GetPoisonResistanceAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);

			using namespace GameplayTags::Combat::DamageTypes;
			// ElementalResistances.Add(Lightning, LightningResistanceDef);
			// ElementalResistances.Add(Fire, FireResistanceDef);
			// ElementalResistances.Add(Frost, FrostResistanceDef);
			// ElementalResistances.Add(Celestial, CelestialResistanceDef);
			// ElementalResistances.Add(Poison, PoisonResistanceDef);
		}
	};

	const FDamageStatics& DamageStatics()
	{
		static FDamageStatics Statics;
		return Statics;
	}

	float GetCapturedValue(const FGameplayEffectCustomExecutionParameters& ExecutionParams, const FGameplayEffectAttributeCaptureDefinition& Def, const FAggregatorEvaluateParameters& EvalParams)
	{
		float Value = 0.0f;
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(Def, EvalParams, Value);
		return Value;
	}
}

UDamageExecCalc::UDamageExecCalc()
{
	const FDamageStatics& Statics = DamageStatics();

	RelevantAttributesToCapture.Add(Statics.CritChanceDef);
	RelevantAttributesToCapture.Add(Statics.CritMultiplierDef);
	RelevantAttributesToCapture.Add(Statics.DamageNegationDef);
	// RelevantAttributesToCapture.Add(Statics.LightningResistanceDef);
	// RelevantAttributesToCapture.Add(Statics.FireResistanceDef);
	// RelevantAttributesToCapture.Add(Statics.FrostResistanceDef);
	// RelevantAttributesToCapture.Add(Statics.CelestialResistanceDef);
	// RelevantAttributesToCapture.Add(Statics.PoisonResistanceDef);
}

void UDamageExecCalc::Execute_Implementation(const FGameplayEffectCustomExecutionParameters &ExecutionParams, FGameplayEffectCustomExecutionOutput &OutExecutionOutput) const
{
	const FDamageStatics& Statics = DamageStatics();
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	FAggregatorEvaluateParameters EvalParams;
	EvalParams.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvalParams.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	// Sum every damage type on the spec (Physical, Elemental and any Elemental.* subtype)
	float TotalDamage = 0.0f;
	for(const TPair<FGameplayTag, float>& Pair : Spec.SetByCallerTagMagnitudes)
	{
		if(Pair.Value > 0.0f && Pair.Key.MatchesTag(GameplayTags::Combat::DamageTypes::DamageTypeParent))
		{
			TotalDamage += Pair.Value;
		}
	}

	if(TotalDamage <= 0.0f)
	{
		return;
	}

	// Enemies take the full amount, only heroes reduce incoming damage
	const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	const AActor* TargetActor = TargetASC ? TargetASC->GetAvatarActor() : nullptr;
	const bool bTargetIsEnemy = TargetActor && TargetActor->IsA<AEnemyCharacterBase>();

	if(!bTargetIsEnemy)
	{
		const float DamageNegation = FMath::Max(GetCapturedValue(ExecutionParams, Statics.DamageNegationDef, EvalParams), 0.0f);
		const float DamageNegationReduction = DamageNegation / (DamageNegation + FMath::Max(DamageNegationConstant, 1.0f));

		TotalDamage *= (1.0f - DamageNegationReduction);
	}

	// Crit, only heroes can crit. SourceASC == TargetASC is self-applied (environmental) damage
	const UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	const AActor* SourceActor = SourceASC ? SourceASC->GetAvatarActor() : nullptr;
	const bool bSourceIsHero = SourceASC != TargetASC && SourceActor && SourceActor->IsA<AHeroCharacterBase>();

	const float CritChance = bSourceIsHero ? FMath::Clamp(GetCapturedValue(ExecutionParams, Statics.CritChanceDef, EvalParams), 0.0f, 1.0f) : 0.0f;
	if(CritChance > 0.0f && FMath::FRand() < CritChance)
	{
		const float CritMultiplier = FMath::Max(GetCapturedValue(ExecutionParams, Statics.CritMultiplierDef, EvalParams), 1.0f);
		TotalDamage *= CritMultiplier;
		// TODO: add a crit tag to the effect context so UI / cues can show crit numbers
	}

	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UTagAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, TotalDamage));
}
