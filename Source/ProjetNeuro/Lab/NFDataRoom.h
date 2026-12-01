// Neuron Forge - ENSIM

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lab/NFPiece.h"
#include "NeuralNetwork/NFExperimentSet.h"
#include "NFDataRoom.generated.h"

class ANFDataCapsule;
class ANFDataRecycler;
class UMaterialInterface;
class USoundBase;
class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNFOnDataChanged);

/** Une ligne de la fiche d'une capsule, affichée au HUD. */
struct FNFCardLine
{
	FString Text;
	FLinearColor Color = FLinearColor::White;
};

/**
 * La salle des données : les expériences de la serre en 3D, sous forme de capsules dans un nuage
 * de points (eau sur X, lumière sur Y). Le joueur repère les données défectueuses et les jette
 * dans le recycleur. Les défauts oubliés partent tels quels dans l'entraînement.
 *
 * Placement du nuage (repère de l'acteur) : la valeur v d'un axe est à v * CellSize du point
 * « eau 0 / lumière 0 » (l'acteur lui-même). Une valeur hors échelle flotte au-delà des axes,
 * une valeur manquante est posée sur la rangée « ? » avant l'axe.
 */
UCLASS()
class PROJETNEURO_API ANFDataRoom : public AActor
{
	GENERATED_BODY()

public:
	ANFDataRoom();

	virtual void BeginPlay() override;

	const FNFExperimentSet& GetExperiments() const { return Experiments; }
	const FNFExperiment& GetExperiment(int32 Index) const { return Experiments.Experiments[Index]; }
	const TArray<TObjectPtr<ANFDataCapsule>>& GetCapsules() const { return Capsules; }
	ANFDataCapsule* GetCapsule(int32 Index) const { return Capsules.IsValidIndex(Index) ? Capsules[Index].Get() : nullptr; }

	/** Position du nuage pour cette expérience (repère monde). */
	FVector GetCloudLocation(int32 Index) const;

	/** Jette l'expérience au recycleur (met à jour les compteurs). Faux si déjà jetée. */
	bool Recycle(int32 Index);

	bool IsRecycled(int32 Index) const { return Recycled.IsValidIndex(Index) && Recycled[Index]; }

	/** Expériences encore présentes (non jetées). */
	TArray<int32> GetKeptIndices() const;

	/** Défaut encore présent dans les données ? (un doublon dont l'original a été jeté ne compte plus) */
	bool IsDefectRemaining(int32 Index) const;

	/** Nombre de défauts encore présents, au total ou d'un type. */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Data")
	int32 GetRemainingDefects(ENFDataDefect Type = ENFDataDefect::None) const;

	/** Bonnes expériences jetées par erreur. */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Data")
	int32 GetGoodDataThrown() const;

	/** Défauts retirés par le joueur. */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Data")
	int32 GetDefectsRemoved() const { return Experiments.CountDefects(Experiments.AllIndices()) - GetRemainingDefects(); }

	/** Les données sont-elles assez propres pour passer au découpage ? */
	UFUNCTION(BlueprintPure, Category = "Neuron Forge|Data")
	bool IsCleanEnough() const { return GetRemainingDefects() <= MaxRemainingDefects; }

	/**
	 * Scanner : signale (fait clignoter) les capsules du cône dont le résultat contredit leurs voisines.
	 * Renvoie le nombre de capsules signalées.
	 */
	int32 Scan(const FVector& Origin, const FVector& Direction, float HalfAngleDegrees, float Range);

	/** Fiche d'une expérience (numéro, eau, lumière, résultat, remarques). */
	TArray<FNFCardLine> GetCardLines(int32 Index) const;

	/** Au plus ce nombre de défauts restants pour passer au découpage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Data", meta = (ClampMin = "0"))
	int32 MaxRemainingDefects = 3;

	/** Taille d'une unité d'eau ou de lumière dans le nuage, en cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Data", meta = (ClampMin = "10"))
	float CellSize = 100.f;

	/** Hauteurs entre lesquelles flottent les capsules. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Data")
	FVector2D HeightRange = FVector2D(85.f, 175.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Data")
	TObjectPtr<UMaterialInterface> CapsuleMaterial;

	/** Son joué quand un défaut est jeté, et quand une bonne expérience est jetée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Audio")
	TObjectPtr<USoundBase> DefectRemovedSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Audio")
	TObjectPtr<USoundBase> GoodDataThrownSound;

	/** Après ce nombre de bonnes données jetées, un conseil s'affiche. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Data", meta = (ClampMin = "1"))
	int32 GoodDataWarningThreshold = 3;

	UPROPERTY(BlueprintAssignable, Category = "Neuron Forge|Data")
	FNFOnDataChanged OnDataChanged;

	/** Valeur d'un axe -> position dans le nuage, en unités (hors échelle et manquantes à part). */
	static float AxisPosition(float Value, bool bMissing);

	/** Conseil quand le joueur jette trop de bonnes données. */
	static FString GetGoodDataAdvice();

protected:
	void SpawnCapsules();
	void RefreshBoard();
	void NotifyPlayer(const FString& Text, const FLinearColor& Color, float Duration) const;

	/** Panneau des compteurs (à placer dans le niveau via son décalage relatif). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> BoardTitle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> BoardCounters;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> BoardDetail;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ANFDataCapsule>> Capsules;

private:
	FNFExperimentSet Experiments;
	TArray<bool> Recycled;
	int32 LastWarnedGoodThrown = 0;
};

/** Capsule d'une expérience : flotte dans le nuage, se prend en main et se jette au recycleur. */
UCLASS()
class PROJETNEURO_API ANFDataCapsule : public ANFPiece
{
	GENERATED_BODY()

public:
	ANFDataCapsule();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnReleased() override;
	virtual FText GetDisplayName() const override;

	/** Relie la capsule à son expérience (avant FinishSpawning). */
	void Setup(ANFDataRoom* InRoom, int32 InIndex);

	int32 GetExperimentIndex() const { return ExperimentIndex; }
	ANFDataRoom* GetRoom() const { return Room.Get(); }
	const FNFExperiment* GetExperiment() const;

	/** Fait clignoter la capsule (signalée par le scanner). */
	void Flag(float Duration);
	bool IsFlagged() const { return FlagTimeRemaining > 0.f; }

	/** Retire la capsule du nuage (jetée au recycleur). */
	void MarkRecycled();
	bool IsRecycled() const { return bRecycled; }

	/** Recycleur à portée de la capsule (ou nullptr). */
	ANFDataRecycler* FindRecyclerInRange() const;

	/** Couleur de la capsule : vert si la plante a survécu, rouge si elle est morte, gris si une valeur manque. */
	FLinearColor GetBaseColor() const;

protected:
	virtual void ApplyAppearance() override;
	virtual void SetFree() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> TopCap;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> BottomCap;

	/** « ? » au-dessus d'une capsule dont une valeur manque. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> MissingMark;

private:
	TWeakObjectPtr<ANFDataRoom> Room;
	int32 ExperimentIndex = INDEX_NONE;
	float FlagTimeRemaining = 0.f;
	bool bRecycled = false;
};

/** Le recycleur : on y jette les capsules défectueuses (relâchées à portée). */
UCLASS()
class PROJETNEURO_API ANFDataRecycler : public AActor
{
	GENERATED_BODY()

public:
	ANFDataRecycler();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Avale la capsule. Faux si elle était déjà jetée. */
	bool Accept(ANFDataCapsule* Capsule);

	/** Recycleur dont la bouche est à portée de ce point (ou nullptr). */
	static ANFDataRecycler* FindInRange(const UWorld* World, const FVector& Location);

	/** Une capsule relâchée à moins de cette distance (horizontale) est avalée. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Recycler")
	float IntakeRadius = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Recycler")
	TObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Recycler")
	TObjectPtr<UMaterialInterface> GlowMaterial;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UTextRenderComponent> Label;

private:
	float PulseTime = 0.f;
};

/**
 * Scanner d'étiquettes : le joueur le prend en main et le pointe vers une zone du nuage ;
 * les capsules dont le résultat contredit leurs voisines clignotent.
 */
UCLASS()
class PROJETNEURO_API ANFDataScanner : public ANFPiece
{
	GENERATED_BODY()

public:
	ANFDataScanner();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnGrabbed(UNFGrabberComponent* Grabber) override;
	virtual void OnReleased() override;
	virtual FText GetDisplayName() const override;

	/** Demi-angle du cône de détection, en degrés. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Scanner")
	float HalfAngle = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Scanner")
	float Range = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neuron Forge|Scanner")
	TObjectPtr<UMaterialInterface> BeamMaterial;

	/** Capsules signalées lors du dernier balayage. */
	int32 GetLastFlaggedCount() const { return LastFlagged; }

protected:
	virtual void SetFree() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Neuron Forge|Components")
	TObjectPtr<UStaticMeshComponent> Beam;

private:
	TWeakObjectPtr<UNFGrabberComponent> HeldBy;
	float ScanTimer = 0.f;
	int32 LastFlagged = 0;
};
