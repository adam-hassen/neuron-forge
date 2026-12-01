// Neuron Forge - ENSIM

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NFLearningCurves.generated.h"

class ANFNetworkBuilder;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;
class UTextRenderComponent;
class UTexture2D;

/**
 * Courbes d'apprentissage, tracées en direct pendant l'entraînement :
 * précision sur le bac Entraînement (bleu) et sur le bac Validation (orange), objectif en vert.
 * Une phrase de bilan explique simplement ce que montrent les courbes.
 */
UCLASS()
class PROJETNEURO_API ANFLearningCurves : public AActor
{
	GENERATED_BODY()

public:
	ANFLearningCurves();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Redessine les courbes avec l'historique actuel de l'entraînement. */
	void Redraw();

	/** Phrase de bilan affichée sous les courbes. */
	FString GetVerdictText() const;

	UTexture2D* GetChartTexture() const { return ChartTexture; }

	/** Couleur d'un pixel du graphique, en coordonnées logiques (u : temps, v : précision). Tests. */
	FColor GetPixel(float U, float V) const;

	/** Position verticale (0 à 1) d'une précision sur le graphique. */
	float AccuracyToV(float Accuracy) const;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Neuron Forge|Curves")
	TObjectPtr<ANFNetworkBuilder> Builder;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Curves")
	TObjectPtr<UMaterialInterface> ChartMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Curves")
	TObjectPtr<UMaterialInterface> BoardMaterial;

	/** Précision au bas du graphique (le haut est à 100 %). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Curves", meta = (ClampMin = "0", ClampMax = "0.9"))
	float MinAccuracy = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Curves", meta = (ClampMin = "64", ClampMax = "1024"))
	int32 TextureSize = 256;

	static const FColor TrainColor;
	static const FColor ValidationColor;
	static const FColor TargetColor;

protected:
	UFUNCTION()
	void HandleNetworkChanged();

	void EnsureTexture();
	void UploadTexture();
	int32 PixelIndex(float U, float V) const;
	void PlotDot(float U, float V, int32 Radius, const FColor& Color);
	void PlotCurve(const TArray<float>& History, int32 MaxEpochs, const FColor& Color);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Board;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Chart;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> Title;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TArray<TObjectPtr<UTextRenderComponent>> Labels;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> Verdict;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ChartTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ChartInstance;

private:
	TArray<FColor> Pixels;
	int32 DrawnEpochs = -1;
	int32 DrawnState = -1;
};
