// Neuron Forge - ENSIM

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/NFInteractable.h"
#include "NFSplitMachine.generated.h"

class ANFDataRoom;
class ANFLabDoor;
class ANFNetworkBuilder;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNFOnSplitDone);

/**
 * Machine de découpage : mélange les expériences gardées et les répartit, sur deux tapis roulants,
 * entre le bac Entraînement (le modèle apprend dessus) et le bac Validation (on vérifie sur des
 * expériences jamais vues). Le levier choisit la proportion ou l'expérience « petit lot ».
 * Une fois les données propres et découpées, la porte vers la Forge s'ouvre.
 */
UCLASS()
class PROJETNEURO_API ANFSplitMachine : public AActor, public INFInteractable
{
	GENERATED_BODY()

public:
	ANFSplitMachine();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Lance le découpage animé. Faux si les données ne sont pas assez propres ou si la machine tourne déjà. */
	UFUNCTION(BlueprintCallable, Category = "Neuron Forge|Split")
	bool StartSplit();

	/** Découpe immédiatement, sans animation (tests). */
	bool SplitNow();

	/** Passe à la proportion suivante (60/40, 70/30, 80/20, 90/10, petit lot). */
	UFUNCTION(BlueprintCallable, Category = "Neuron Forge|Split")
	void NextMode();

	/** Pourquoi le découpage est impossible maintenant (vide s'il est possible). */
	FString GetBlockReason() const;

	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Split")
	bool IsRunning() const { return bRunning; }

	/** Découpage fait et à jour avec les données actuelles. */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Split")
	bool IsSplitDone() const { return bSplitDone && !bStale; }

	/** Un découpage a déjà été envoyé à la Forge (même si les données ont changé depuis). */
	bool HasEverSplit() const { return bSplitDone; }

	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Split")
	int32 GetTrainCount() const { return TrainIndices.Num(); }

	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Split")
	int32 GetValidationCount() const { return ValidationIndices.Num(); }

	/** Mode « petit lot » : 20 expériences d'entraînement seulement. */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Split")
	bool IsSmallBatchMode() const;

	/** Proportion d'entraînement du mode courant (0,6 à 0,9). */
	float GetTrainFraction() const;

	/** Libellé du mode courant : « 70 / 30 » ou « petit lot (20) ». */
	FString GetModeLabel() const;

	/** Libellé du découpage envoyé à la Forge (vide s'il n'y en a pas). */
	const FString& GetAppliedModeLabel() const { return AppliedModeLabel; }

	/** La validation est-elle trop petite pour que sa note soit fiable ? */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Split")
	bool IsValidationTooSmall() const { return bSplitDone && ValidationIndices.Num() < MinValidation; }

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<ANFDataRoom> DataRoom;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<ANFNetworkBuilder> Builder;

	/** Porte vers la Forge, ouverte quand les données sont propres et découpées. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<ANFLabDoor> ForgeDoor;

	/** Mode au départ : 0 = 60/40, 1 = 70/30, 2 = 80/20, 3 = 90/10, 4 = petit lot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split", meta = (ClampMin = "0", ClampMax = "4"))
	int32 ModeIndex = 1;

	/** En dessous, la validation est jugée trop petite (avertissement). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split", meta = (ClampMin = "1"))
	int32 MinValidation = 25;

	/** Nombre d'expériences d'entraînement du petit lot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split", meta = (ClampMin = "5"))
	int32 SmallBatchSize = 20;

	/** Durée de l'animation du découpage, en secondes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split", meta = (ClampMin = "0.5"))
	float SplitDuration = 5.f;

	/** Graine du mélange (la même que celle des mesures de calibrage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split")
	int32 SplitSeed = 7;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<UMaterialInterface> BeltMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<UMaterialInterface> ItemMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Audio")
	TObjectPtr<USoundBase> StartSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Audio")
	TObjectPtr<USoundBase> DoneSound;

	UPROPERTY(BlueprintAssignable, Category = "Neuron Forge|Split")
	FNFOnSplitDone OnSplitDone;

protected:
	// --- INFInteractable ---
	virtual bool CanInteract_Implementation(AActor* InstigatorActor) const override;
	virtual void Interact_Implementation(AActor* InstigatorActor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	UFUNCTION()
	void HandleDataChanged();

	void ComputeSplit();
	void FinishSplit();
	void RefreshTexts();
	void NotifyPlayer(const FString& Text, const FLinearColor& Color, float Duration) const;
	FVector GetItemLocation(int32 Order, float Time) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Hopper;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> TrainBelt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> ValidationBelt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> TrainBin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> ValidationBin;

	/** Capsules en route sur les tapis. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UInstancedStaticMeshComponent> Items;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> Title;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> Status;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> TrainLabel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> ValidationLabel;

private:
	TArray<int32> TrainIndices;
	TArray<int32> ValidationIndices;
	/** Ordre de passage sur les tapis : (expérience, vrai si bac Entraînement). */
	TArray<TPair<int32, bool>> Queue;
	FString AppliedModeLabel;
	float RunTime = 0.f;
	int32 ArrivedTrain = 0;
	int32 ArrivedValidation = 0;
	bool bRunning = false;
	bool bSplitDone = false;
	bool bStale = false;
};

/** Levier de la machine de découpage : change la proportion entraînement / validation. */
UCLASS()
class PROJETNEURO_API ANFSplitLever : public AActor, public INFInteractable
{
	GENERATED_BODY()

public:
	ANFSplitLever();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<ANFSplitMachine> Machine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Split")
	TObjectPtr<UMaterialInterface> HandleMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Audio")
	TObjectPtr<USoundBase> PullSound;

protected:
	virtual bool CanInteract_Implementation(AActor* InstigatorActor) const override;
	virtual void Interact_Implementation(AActor* InstigatorActor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<USceneComponent> HandlePivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Handle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> Label;

private:
	float PullTime = 0.f;
};
