// Neuron Forge - ENSIM

#include "Lab/NFLearningCurves.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Lab/NFNetworkBuilder.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

const FColor ANFLearningCurves::TrainColor(70, 170, 255);
const FColor ANFLearningCurves::ValidationColor(255, 150, 40);
const FColor ANFLearningCurves::TargetColor(80, 230, 110);

namespace NFCurvesLayout
{
	constexpr float CurvesBoardWidth = 900.f;
	constexpr float CurvesBoardHeight = 560.f;
	constexpr float CurvesChartSize = 360.f;
	constexpr float CurvesChartCenterY = 160.f;		// à gauche vu de face
	constexpr float CurvesChartCenterZ = 0.f;
	constexpr float CurvesLegendLeftY = -60.f;		// colonne de droite vu de face
	const FColor Background(10, 16, 26);
	const FColor Grid(40, 55, 75);

	UTextRenderComponent* MakeText(AActor* Owner, const FName Name, float Size, EHorizTextAligment Align = EHTA_Center)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Owner->GetRootComponent());
		Text->SetHorizontalAlignment(Align);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		return Text;
	}
}

ANFLearningCurves::ANFLearningCurves()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane"));

	Board = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Board"));
	Board->SetupAttachment(RootComponent);
	Board->SetStaticMesh(CubeMesh.Object);
	Board->SetRelativeLocation(FVector(-4.f, 0.f, 0.f));
	Board->SetRelativeScale3D(FVector(0.06f, NFCurvesLayout::CurvesBoardWidth / 100.f, NFCurvesLayout::CurvesBoardHeight / 100.f));

	// Plan redressé face à +X, comme le carnet du labo
	Chart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chart"));
	Chart->SetupAttachment(RootComponent);
	Chart->SetStaticMesh(PlaneMesh.Object);
	Chart->SetRelativeLocationAndRotation(FVector(1.f, NFCurvesLayout::CurvesChartCenterY, NFCurvesLayout::CurvesChartCenterZ), FRotator(-90.f, 0.f, 0.f));
	Chart->SetRelativeScale3D(FVector(NFCurvesLayout::CurvesChartSize / 100.f, NFCurvesLayout::CurvesChartSize / 100.f, 1.f));
	Chart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Chart->SetCastShadow(false);

	Title = NFCurvesLayout::MakeText(this, TEXT("Title"), 28.f);
	Title->SetRelativeLocation(FVector(2.f, 0.f, NFCurvesLayout::CurvesBoardHeight * 0.5f - 32.f));
	Title->SetText(FText::FromString(TEXT("COURBES D'APPRENTISSAGE")));
	Title->SetTextRenderColor(FColor(140, 220, 255));

	const float Half = NFCurvesLayout::CurvesChartSize * 0.5f;
	const float LeftY = NFCurvesLayout::CurvesChartCenterY + Half;
	struct FLabel { const TCHAR* Text; FVector Location; float Size; FColor Color; EHorizTextAligment Align; };
	const FLabel Specs[] = {
		{ TEXT("100 %"), FVector(2.f, LeftY + 30.f, NFCurvesLayout::CurvesChartCenterZ + Half - 6.f), 12.f, FColor(170, 185, 200), EHTA_Center },
		{ TEXT("70 %"), FVector(2.f, LeftY + 30.f, NFCurvesLayout::CurvesChartCenterZ + Half - (0.3f / 0.6f) * NFCurvesLayout::CurvesChartSize), 12.f, FColor(170, 185, 200), EHTA_Center },
		{ TEXT("40 %"), FVector(2.f, LeftY + 30.f, NFCurvesLayout::CurvesChartCenterZ - Half + 6.f), 12.f, FColor(170, 185, 200), EHTA_Center },
		{ TEXT("temps d'entraînement"), FVector(2.f, NFCurvesLayout::CurvesChartCenterY, NFCurvesLayout::CurvesChartCenterZ - Half - 16.f), 13.f, FColor(170, 185, 200), EHTA_Center },
		{ TEXT("Bleu : réussite sur l'entraînement"), FVector(2.f, NFCurvesLayout::CurvesLegendLeftY, 150.f), 15.f, TrainColor, EHTA_Left },
		{ TEXT("(les exemples que le modèle voit)"), FVector(2.f, NFCurvesLayout::CurvesLegendLeftY, 125.f), 12.f, FColor(190, 205, 220), EHTA_Left },
		{ TEXT("Orange : réussite sur la validation"), FVector(2.f, NFCurvesLayout::CurvesLegendLeftY, 90.f), 15.f, ValidationColor, EHTA_Left },
		{ TEXT("(des plantes jamais vues : la vraie note)"), FVector(2.f, NFCurvesLayout::CurvesLegendLeftY, 65.f), 12.f, FColor(190, 205, 220), EHTA_Left },
		{ TEXT("Vert : objectif sur la validation"), FVector(2.f, NFCurvesLayout::CurvesLegendLeftY, 30.f), 15.f, TargetColor, EHTA_Left },
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Specs); ++i)
	{
		UTextRenderComponent* Label = NFCurvesLayout::MakeText(this, *FString::Printf(TEXT("Label%d"), i), Specs[i].Size, Specs[i].Align);
		Label->SetRelativeLocation(Specs[i].Location);
		Label->SetText(FText::FromString(Specs[i].Text));
		Label->SetTextRenderColor(Specs[i].Color);
		Labels.Add(Label);
	}

	Verdict = NFCurvesLayout::MakeText(this, TEXT("Verdict"), 14.f, EHTA_Left);
	Verdict->SetRelativeLocation(FVector(2.f, NFCurvesLayout::CurvesLegendLeftY, -60.f));
	Verdict->SetTextRenderColor(FColor(255, 235, 170));
}

void ANFLearningCurves::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BoardMaterial)
	{
		Board->SetMaterial(0, BoardMaterial);
	}
	if (ChartMaterial)
	{
		Chart->SetMaterial(0, ChartMaterial);
	}
}

void ANFLearningCurves::BeginPlay()
{
	Super::BeginPlay();
	if (!Builder)
	{
		for (TActorIterator<ANFNetworkBuilder> It(GetWorld()); It; ++It)
		{
			Builder = *It;
			break;
		}
	}
	if (Builder)
	{
		Builder->OnNetworkChanged.AddUniqueDynamic(this, &ANFLearningCurves::HandleNetworkChanged);
	}
	Redraw();
}

void ANFLearningCurves::HandleNetworkChanged()
{
	DrawnEpochs = -1;
	Redraw();
}

void ANFLearningCurves::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UNFTrainerComponent* Trainer = Builder ? Builder->GetTrainer() : nullptr;
	if (!Trainer)
	{
		return;
	}
	const int32 State = static_cast<int32>(Trainer->GetState());
	if (Trainer->GetAccuracyHistory().Num() != DrawnEpochs || State != DrawnState)
	{
		Redraw();
	}
}

void ANFLearningCurves::EnsureTexture()
{
	if (ChartTexture && ChartTexture->GetSizeX() == TextureSize)
	{
		return;
	}
	ChartTexture = UTexture2D::CreateTransient(TextureSize, TextureSize, PF_B8G8R8A8, TEXT("LearningCurves"));
	ChartTexture->SRGB = true;
	ChartTexture->Filter = TF_Bilinear;
	ChartTexture->AddressX = TA_Clamp;
	ChartTexture->AddressY = TA_Clamp;
	ChartTexture->UpdateResource();
	Pixels.Init(NFCurvesLayout::Background, TextureSize * TextureSize);

	if (ChartMaterial)
	{
		ChartInstance = UMaterialInstanceDynamic::Create(ChartMaterial, this);
		ChartInstance->SetTextureParameterValue(TEXT("Chart"), ChartTexture);
		Chart->SetMaterial(0, ChartInstance);
	}
}

int32 ANFLearningCurves::PixelIndex(float U, float V) const
{
	// u vers la droite (temps), v vers le haut (précision). Sur le plan redressé face à +X,
	// la colonne de la texture suit la verticale (de haut en bas) et la ligne suit l'horizontale
	// (de droite à gauche) : X = 1 - v, Y = 1 - u.
	const float X = 1.f - V;
	const float Y = 1.f - U;
	const int32 PX = FMath::Clamp(FMath::FloorToInt32(X * TextureSize), 0, TextureSize - 1);
	const int32 PY = FMath::Clamp(FMath::FloorToInt32(Y * TextureSize), 0, TextureSize - 1);
	return PY * TextureSize + PX;
}

FColor ANFLearningCurves::GetPixel(float U, float V) const
{
	return Pixels.IsValidIndex(PixelIndex(U, V)) ? Pixels[PixelIndex(U, V)] : FColor::Black;
}

float ANFLearningCurves::AccuracyToV(float Accuracy) const
{
	return FMath::Clamp((Accuracy - MinAccuracy) / FMath::Max(0.01f, 1.f - MinAccuracy), 0.f, 1.f);
}

void ANFLearningCurves::PlotDot(float U, float V, int32 Radius, const FColor& Color)
{
	const float Step = 1.f / TextureSize;
	for (int32 dx = -Radius; dx <= Radius; ++dx)
	{
		for (int32 dy = -Radius; dy <= Radius; ++dy)
		{
			if (dx * dx + dy * dy <= Radius * Radius)
			{
				const float PU = U + dx * Step;
				const float PV = V + dy * Step;
				if (PU >= 0.f && PU <= 1.f && PV >= 0.f && PV <= 1.f)
				{
					Pixels[PixelIndex(PU, PV)] = Color;
				}
			}
		}
	}
}

void ANFLearningCurves::PlotCurve(const TArray<float>& History, int32 MaxEpochs, const FColor& Color)
{
	// Le point 0 est le départ (précision avant entraînement inconnue : on part du premier point)
	for (int32 i = 0; i < History.Num(); ++i)
	{
		const float U1 = static_cast<float>(i + 1) / MaxEpochs;
		const float V1 = AccuracyToV(History[i]);
		const float U0 = static_cast<float>(i) / MaxEpochs;
		const float V0 = AccuracyToV(i > 0 ? History[i - 1] : History[i]);
		const int32 Steps = FMath::Max(2, FMath::CeilToInt32(FMath::Max(FMath::Abs(U1 - U0), FMath::Abs(V1 - V0)) * TextureSize * 2.f));
		for (int32 s = 0; s <= Steps; ++s)
		{
			const float Alpha = static_cast<float>(s) / Steps;
			PlotDot(FMath::Lerp(U0, U1, Alpha), FMath::Lerp(V0, V1, Alpha), 1, Color);
		}
	}
}

void ANFLearningCurves::Redraw()
{
	EnsureTexture();
	const UNFTrainerComponent* Trainer = Builder ? Builder->GetTrainer() : nullptr;
	Pixels.Init(NFCurvesLayout::Background, TextureSize * TextureSize);

	// Quadrillage : tous les 10 %
	for (float Accuracy = 0.5f; Accuracy < 1.f; Accuracy += 0.1f)
	{
		const float V = AccuracyToV(Accuracy);
		for (int32 x = 0; x < TextureSize; ++x)
		{
			Pixels[PixelIndex((x + 0.5f) / TextureSize, V)] = NFCurvesLayout::Grid;
		}
	}

	if (Trainer)
	{
		// Objectif de validation : ligne verte en pointillés
		const float TargetV = AccuracyToV(Trainer->TargetValidationAccuracy);
		for (int32 x = 0; x < TextureSize; ++x)
		{
			if ((x / 6) % 2 == 0)
			{
				PlotDot((x + 0.5f) / TextureSize, TargetV, 0, TargetColor);
			}
		}
		const int32 MaxEpochs = FMath::Max(1, Trainer->MaxEpochs);
		PlotCurve(Trainer->GetAccuracyHistory(), MaxEpochs, TrainColor);
		PlotCurve(Trainer->GetValidationHistory(), MaxEpochs, ValidationColor);
		DrawnEpochs = Trainer->GetAccuracyHistory().Num();
		DrawnState = static_cast<int32>(Trainer->GetState());
	}
	UploadTexture();
	Verdict->SetText(FText::FromString(GetVerdictText()));
}

FString ANFLearningCurves::GetVerdictText() const
{
	const UNFTrainerComponent* Trainer = Builder ? Builder->GetTrainer() : nullptr;
	if (!Trainer || !Trainer->HasValidation())
	{
		return TEXT("Découpez d'abord les données\ndans la salle des données.");
	}
	const float Train = Trainer->GetProgress().Accuracy * 100.f;
	const float Validation = Trainer->GetSmoothedValidationAccuracy() * 100.f;
	const float Target = Trainer->TargetValidationAccuracy * 100.f;
	switch (Trainer->GetState())
	{
	case ENFTrainingState::Training:
		return FString::Printf(TEXT("En cours : entraînement %.0f %%, validation %.0f %%\n(objectif : %.0f %% sur la validation)"), Train, Validation, Target);
	case ENFTrainingState::Succeeded:
		return FString::Printf(TEXT("Réussi : %.0f %% sur la validation !\nLe modèle sait répondre pour des plantes\nqu'il n'a jamais vues."), Validation);
	case ENFTrainingState::Failed:
		if (Builder->IsMemorizing())
		{
			return FString::Printf(TEXT("Appris par cœur : %.0f %% sur ses exemples,\nmais %.0f %% sur la validation.\nIl manque des exemples. Ici, un réseau\nplus gros n'y changerait presque rien."), Train, Validation);
		}
		if (Train < 85.f)
		{
			return FString::Printf(TEXT("Échec : %.0f %% sur la validation.\nLe modèle n'apprend même pas ses exemples :\nréseau trop simple ou données mal nettoyées ?"), Validation);
		}
		return FString::Printf(TEXT("Échec : %.0f %% sur la validation\n(objectif %.0f %%). Réessayez !"), Validation, Target);
	case ENFTrainingState::Idle:
	default:
		return FString::Printf(TEXT("Lancez l'entraînement :\nles deux courbes se tracent en direct.\nBac Entraînement : %d · Validation : %d"),
			Trainer->GetDataset().Num(), Trainer->GetValidationDataset().Num());
	}
}

void ANFLearningCurves::UploadTexture()
{
	if (!ChartTexture || Pixels.Num() != TextureSize * TextureSize)
	{
		return;
	}
	const int32 Bytes = Pixels.Num() * sizeof(FColor);
	uint8* Data = new uint8[Bytes];
	FMemory::Memcpy(Data, Pixels.GetData(), Bytes);
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, TextureSize, TextureSize);
	ChartTexture->UpdateTextureRegions(0, 1, Region, TextureSize * sizeof(FColor), sizeof(FColor), Data,
		[](uint8* SrcData, const FUpdateTextureRegion2D* Regions)
		{
			delete[] SrcData;
			delete Regions;
		});
}
