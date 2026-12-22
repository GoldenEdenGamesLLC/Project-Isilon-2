// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CharSelectionPlayerController.generated.h"

/**
 * 
 */

class UUserWidget;
class UTimerWidget;

UENUM(BlueprintType)
enum class EPlayableCharacter : uint8
{
	Barbarian UMETA(DisplayName = "Barbarian"),
	Wizard UMETA(DisplayName = "Wizard"),
	Ranger UMETA(DisplayName = "Ranger")
};

UCLASS()
class PROJECT_ISILON_2_API ACharSelectionPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;	

	UFUNCTION(BlueprintCallable, Category = "Character Selection")
	void SelectCharacter(EPlayableCharacter PlayerChar);

	UFUNCTION(Server, Reliable)
	void ServerSelectCharacter(EPlayableCharacter PlayerChar);

	// runs on the owning player's machine, closes the selection screen and shows the HUD
	UFUNCTION(Client, Reliable)
	void ClientFinishCharacterSelection();

	EPlayableCharacter SelectedCharacter = EPlayableCharacter::Barbarian;

	bool bHasSelectedCharacter = false;
	
	// local player only, each machine shows its own copy reading the shared game state clock
	void ShowTimer();

protected:
	UPROPERTY(EditDefaultsOnly, Category="Character Selection")
	TSubclassOf<UUserWidget> CharacterSelectionWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> CharacterSelectionWidget;

	void ShowCharacterSelection();

	// match clock in the corner, pick the WBP child of UTimerWidget
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UTimerWidget> TimerWidgetClass;

	UPROPERTY()
	TObjectPtr<UTimerWidget> TimerWidget;

};
