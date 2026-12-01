// Neuron Forge - ENSIM

#include "Lab/NFSplitMachine.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Lab/NFDataRoom.h"
#include "Lab/NFLabDoor.h"
#include "Lab/NFNetworkBuilder.h"
#include "Materials/MaterialInterface.h"
#include "Player/NFPlayerController.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "NeuronForgeSplit"

namespace NFSplitLayout
{
	// Repère local : le joueur regarde la machine depuis +X ; +Y est à sa gauche
	const FVector HopperOut(0.f, 0.f, 190.f);
	const FVector Pad(0.f, 0.f, 106.f);
	constexpr float BeltStart = 110.f;
	constexpr float BeltEnd = 310.f;
	constexpr float BeltZ = 101.f;
	constexpr float BinY = 390.f;
	constexpr float DropTime = 0.4f;
	constexpr float BeltTime = 1.0f;
	constexpr float FallTime = 0.3f;
	constexpr float TravelTime = DropTime + BeltTime + FallTime;
	const float Fractions[] = { 0.6f, 0.7f, 0.8f, 0.9f };
	constexpr int32 SmallBatchMode = 4;
	constexpr int32 NumModes = 5;

	UStaticMeshComponent* MakeMesh(AActor* Owner, const FName Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Owner->GetRootComponent());
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		return Part;
	}

	UTextRenderComponent* MakeText(AActor* Owner, const FName Name, const FVector& Location, float Size, const FColor& Color)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Owner->GetRootComponent());
		Text->SetRelativeLocation(Location);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetTextRenderColor(Color);
		return Text;
	}
}

// ===========================================================================
// Machine de découpage

ANFSplitMachine::ANFSplitMachine()
{
	using namespace NFSplitLayout;
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));

	Body = MakeMesh(this, TEXT("Body"), CubeMesh.Object, FVector(0.f, 0.f, 50.f), FVector(1.2f, 1.2f, 1.f));
	Hopper = MakeMesh(this, TEXT("Hopper"), CylinderMesh.Object, FVector(0.f, 0.f, 145.f), FVector(0.9f, 0.9f, 0.9f));
	const float BeltLength = (BeltEnd - BeltStart) / 100.f;
	TrainBelt = MakeMesh(this, TEXT("TrainBelt"), CubeMesh.Object, FVector(0.f, (BeltStart + BeltEnd) * 0.5f, BeltZ - 6.f), FVector(0.5f, BeltLength, 0.06f));
	ValidationBelt = MakeMesh(this, TEXT("ValidationBelt"), CubeMesh.Object, FVector(0.f, -(BeltStart + BeltEnd) * 0.5f, BeltZ - 6.f), FVector(0.5f, BeltLength, 0.06f));
	TrainBin = MakeMesh(this, TEXT("TrainBin"), CubeMesh.Object, FVector(0.f, BinY, 40.f), FVector(1.f, 0.8f, 0.8f));
	ValidationBin = MakeMesh(this, TEXT("ValidationBin"), CubeMesh.Object, FVector(0.f, -BinY, 40.f), FVector(1.f, 0.8f, 0.8f));
	for (UStaticMeshComponent* Part : { TrainBelt.Get(), ValidationBelt.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	Items = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Items"));
	Items->SetupAttachment(RootComponent);
	Items->SetStaticMesh(SphereMesh.Object);
	Items->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Items->SetCastShadow(false);
	Items->NumCustomDataFloats = 4;

	Title = MakeText(this, TEXT("Title"), FVector(70.f, 0.f, 335.f), 26.f, FColor(140, 220, 255));
	Title->SetText(LOCTEXT("Title", "MACHINE DE DÉCOUPAGE"));
	Status = MakeText(this, TEXT("Status"), FVector(70.f, 0.f, 270.f), 12.f, FColor(225, 230, 240));
	TrainLabel = MakeText(this, TEXT("TrainLabel"), FVector(60.f, BinY, 135.f), 15.f, FColor(120, 220, 255));
	ValidationLabel = MakeText(this, TEXT("ValidationLabel"), FVector(60.f, -BinY, 135.f), 15.f, FColor(255, 210, 120));
}

void ANFSplitMachine::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	for (UStaticMeshComponent* Part : { Body.Get(), Hopper.Get(), TrainBin.Get(), ValidationBin.Get() })
	{
		if (BodyMaterial)
		{
			Part->SetMaterial(0, BodyMaterial);
		}
	}
	for (UStaticMeshComponent* Part : { TrainBelt.Get(), ValidationBelt.Get() })
	{
		if (BeltMaterial)
		{
			Part->SetMaterial(0, BeltMaterial);
		}
	}
	if (ItemMaterial)
	{
		Items->SetMaterial(0, ItemMaterial);
	}
	RefreshTexts();
}

void ANFSplitMachine::BeginPlay()
{
	Super::BeginPlay();
	if (!DataRoom)
	{
		for (TActorIterator<ANFDataRoom> It(GetWorld()); It; ++It)
		{
			DataRoom = *It;
			break;
		}
	}
	if (!Builder)
	{
		for (TActorIterator<ANFNetworkBuilder> It(GetWorld()); It; ++It)
		{
			Builder = *It;
			break;
		}
	}
	if (DataRoom)
	{
		DataRoom->OnDataChanged.AddUniqueDynamic(this, &ANFSplitMachine::HandleDataChanged);
	}
	RefreshTexts();
}

bool ANFSplitMachine::IsSmallBatchMode() const
{
	return ModeIndex == NFSplitLayout::SmallBatchMode;
}

float ANFSplitMachine::GetTrainFraction() const
{
	return NFSplitLayout::Fractions[FMath::Clamp(ModeIndex, 0, 3)];
}

FString ANFSplitMachine::GetModeLabel() const
{
	if (IsSmallBatchMode())
	{
		return FString::Printf(TEXT("petit lot (%d expériences)"), SmallBatchSize);
	}
	const int32 Train = FMath::RoundToInt32(GetTrainFraction() * 100.f);
	return FString::Printf(TEXT("%d / %d"), Train, 100 - Train);
}

void ANFSplitMachine::NextMode()
{
	ModeIndex = (ModeIndex + 1) % NFSplitLayout::NumModes;
	if (bSplitDone && GetModeLabel() != AppliedModeLabel)
	{
		bStale = true;
	}
	else if (bSplitDone && GetModeLabel() == AppliedModeLabel && DataRoom && DataRoom->GetKeptIndices().Num() == TrainIndices.Num() + ValidationIndices.Num())
	{
		bStale = false;
	}
	RefreshTexts();
}

FString ANFSplitMachine::GetBlockReason() const
{
	if (!DataRoom)
	{
		return TEXT("Aucune donnée à découper");
	}
	if (bRunning)
	{
		return TEXT("Découpage en cours...");
	}
	if (Builder && Builder->GetTrainingState() == ENFTrainingState::Training)
	{
		return TEXT("Attendez la fin de l'entraînement");
	}
	if (!DataRoom->IsCleanEnough())
	{
		return FString::Printf(TEXT("Nettoyez d'abord les données : il reste %d défauts (%d au plus)"),
			DataRoom->GetRemainingDefects(), DataRoom->MaxRemainingDefects);
	}
	return FString();
}

void ANFSplitMachine::ComputeSplit()
{
	const TArray<int32> Kept = DataRoom->GetKeptIndices();
	FNFExperimentSet::Split(Kept, GetTrainFraction(), SplitSeed, TrainIndices, ValidationIndices, IsSmallBatchMode() ? SmallBatchSize : 0);

	// Ordre de passage : les deux bacs se remplissent en même temps, dans la bonne proportion
	Queue.Reset();
	int32 T = 0, V = 0;
	const float Fraction = static_cast<float>(TrainIndices.Num()) / FMath::Max(1, TrainIndices.Num() + ValidationIndices.Num());
	while (T < TrainIndices.Num() || V < ValidationIndices.Num())
	{
		const bool bTrain = V >= ValidationIndices.Num() || (T < TrainIndices.Num() && T <= Fraction * (T + V));
		Queue.Add({ bTrain ? TrainIndices[T++] : ValidationIndices[V++], bTrain });
	}
}

bool ANFSplitMachine::StartSplit()
{
	if (!GetBlockReason().IsEmpty())
	{
		return false;
	}
	ComputeSplit();
	bRunning = true;
	RunTime = 0.f;
	ArrivedTrain = ArrivedValidation = 0;

	Items->ClearInstances();
	const FNFExperimentSet& Set = DataRoom->GetExperiments();
	for (const TPair<int32, bool>& Entry : Queue)
	{
		const FNFExperiment& E = Set.Experiments[Entry.Key];
		const FLinearColor Color = E.HasMissingValue() ? FLinearColor(0.5f, 0.5f, 0.55f) : (E.bSurvived ? FLinearColor(0.15f, 1.f, 0.35f) : FLinearColor(1.f, 0.2f, 0.12f));
		const int32 Instance = Items->AddInstance(FTransform(FRotator::ZeroRotator, NFSplitLayout::HopperOut, FVector::ZeroVector));
		Items->SetCustomData(Instance, { Color.R, Color.G, Color.B, 3.f });
	}
	if (StartSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, StartSound, GetActorLocation());
	}
	RefreshTexts();
	return true;
}

bool ANFSplitMachine::SplitNow()
{
	if (!GetBlockReason().IsEmpty())
	{
		return false;
	}
	ComputeSplit();
	FinishSplit();
	return true;
}

FVector ANFSplitMachine::GetItemLocation(int32 Order, float Time) const
{
	using namespace NFSplitLayout;
	const float Side = Queue[Order].Value ? 1.f : -1.f;
	if (Time < DropTime)
	{
		return FMath::Lerp(HopperOut, Pad, Time / DropTime);
	}
	if (Time < DropTime + BeltTime)
	{
		const float Alpha = (Time - DropTime) / BeltTime;
		return FVector(0.f, Side * FMath::Lerp(BeltStart * 0.4f, BeltEnd, Alpha), BeltZ + 6.f);
	}
	const float Alpha = FMath::Clamp((Time - DropTime - BeltTime) / FallTime, 0.f, 1.f);
	return FVector(0.f, Side * FMath::Lerp(BeltEnd, BinY, Alpha), FMath::Lerp(BeltZ + 6.f, 82.f, Alpha * Alpha));
}

void ANFSplitMachine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bRunning)
	{
		return;
	}
	RunTime += DeltaSeconds;
	const float Interval = FMath::Max(0.01f, (SplitDuration - NFSplitLayout::TravelTime) / FMath::Max(1, Queue.Num()));
	ArrivedTrain = ArrivedValidation = 0;
	for (int32 k = 0; k < Queue.Num(); ++k)
	{
		const float Time = RunTime - k * Interval;
		const bool bVisible = Time >= 0.f && Time < NFSplitLayout::TravelTime;
		if (Time >= NFSplitLayout::TravelTime)
		{
			(Queue[k].Value ? ArrivedTrain : ArrivedValidation)++;
		}
		const FVector Location = bVisible ? GetItemLocation(k, Time) : NFSplitLayout::HopperOut;
		Items->UpdateInstanceTransform(k, FTransform(FRotator::ZeroRotator, Location, FVector(bVisible ? 0.1f : 0.f)), false, false, true);
	}
	Items->MarkRenderStateDirty();
	RefreshTexts();

	if (ArrivedTrain + ArrivedValidation >= Queue.Num())
	{
		FinishSplit();
	}
}

void ANFSplitMachine::FinishSplit()
{
	bRunning = false;
	bSplitDone = true;
	bStale = false;
	AppliedModeLabel = GetModeLabel();
	Items->ClearInstances();
	ArrivedTrain = TrainIndices.Num();
	ArrivedValidation = ValidationIndices.Num();

	const FNFExperimentSet& Set = DataRoom->GetExperiments();
	if (Builder)
	{
		Builder->SetTrainingData(Set.ToDataset(TrainIndices), Set.ToDataset(ValidationIndices));
	}
	if (ForgeDoor && !ForgeDoor->IsOpen())
	{
		ForgeDoor->Open();
	}
	if (DoneSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DoneSound, GetActorLocation());
	}

	NotifyPlayer(FString::Printf(TEXT("Découpage terminé : %d expériences pour apprendre, %d pour vérifier. La porte de la Forge est ouverte."),
		TrainIndices.Num(), ValidationIndices.Num()), FLinearColor(0.4f, 1.f, 0.5f), 7.f);
	if (IsSmallBatchMode())
	{
		NotifyPlayer(FString::Printf(TEXT("Petit lot : le modèle n'aura que %d exemples. Comparez les deux courbes dans la Forge !"), SmallBatchSize),
			FLinearColor(1.f, 0.8f, 0.3f), 9.f);
	}
	else if (IsValidationTooSmall())
	{
		NotifyPlayer(FString::Printf(TEXT("Attention : seulement %d expériences de validation. Sa note ne sera pas fiable."), ValidationIndices.Num()),
			FLinearColor(1.f, 0.65f, 0.2f), 9.f);
	}
	RefreshTexts();
	OnSplitDone.Broadcast();
}

void ANFSplitMachine::HandleDataChanged()
{
	if (bSplitDone)
	{
		bStale = true;
	}
	RefreshTexts();
}

void ANFSplitMachine::RefreshTexts()
{
	if (!Status)
	{
		return;
	}
	FString Text;
	if (bRunning)
	{
		Text = FString::Printf(TEXT("Découpage %s en cours : les expériences sont mélangées\npuis réparties entre les deux bacs..."), *GetModeLabel());
	}
	else if (!bSplitDone)
	{
		Text = FString::Printf(TEXT("1. Nettoyez les données (%d défauts au plus)\n2. Choisissez la proportion avec le levier : %s\n3. Visez la machine et appuyez sur E"),
			DataRoom ? DataRoom->MaxRemainingDefects : 3, *GetModeLabel());
	}
	else
	{
		Text = FString::Printf(TEXT("Découpage %s : %d pour apprendre, %d pour vérifier"), *AppliedModeLabel, TrainIndices.Num(), ValidationIndices.Num());
		if (bStale)
		{
			Text += FString::Printf(TEXT("\nLes données ou le réglage (%s) ont changé : relancez le découpage"), *GetModeLabel());
		}
		else if (IsSmallBatchMode())
		{
			Text += TEXT("\nPetit lot : le modèle risque d'apprendre ses exemples par cœur");
		}
		else if (IsValidationTooSmall())
		{
			Text += TEXT("\nAttention : validation trop petite, sa note ne sera pas fiable");
		}
	}
	Status->SetText(FText::FromString(Text));

	const int32 ShownTrain = bRunning ? ArrivedTrain : TrainIndices.Num();
	const int32 ShownValidation = bRunning ? ArrivedValidation : ValidationIndices.Num();
	TrainLabel->SetText(FText::FromString(FString::Printf(TEXT("ENTRAÎNEMENT\n%d expériences\nle modèle apprend dessus"), ShownTrain)));
	ValidationLabel->SetText(FText::FromString(FString::Printf(TEXT("VALIDATION\n%d expériences\njamais vues : on vérifie dessus"), ShownValidation)));
	ValidationLabel->SetTextRenderColor(bSplitDone && IsValidationTooSmall() ? FColor(255, 120, 80) : FColor(255, 210, 120));
}

void ANFSplitMachine::NotifyPlayer(const FString& Text, const FLinearColor& Color, float Duration) const
{
	if (ANFPlayerController* PC = Cast<ANFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->ShowMessage(Text, Color, Duration);
	}
}

bool ANFSplitMachine::CanInteract_Implementation(AActor* InstigatorActor) const
{
	return GetBlockReason().IsEmpty();
}

void ANFSplitMachine::Interact_Implementation(AActor* InstigatorActor)
{
	StartSplit();
}

FText ANFSplitMachine::GetInteractionPrompt_Implementation() const
{
	const FString Reason = GetBlockReason();
	if (!Reason.IsEmpty())
	{
		return FText::FromString(Reason);
	}
	return FText::FromString(FString::Printf(TEXT("%s le découpage (%s)"), bSplitDone ? TEXT("Relancer") : TEXT("Lancer"), *GetModeLabel()));
}

// ===========================================================================
// Levier

ANFSplitLever::ANFSplitLever()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));

	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	Base->SetupAttachment(RootComponent);
	Base->SetStaticMesh(CubeMesh.Object);
	Base->SetRelativeLocation(FVector(0.f, 0.f, 45.f));
	Base->SetRelativeScale3D(FVector(0.4f, 0.5f, 0.9f));

	HandlePivot = CreateDefaultSubobject<USceneComponent>(TEXT("HandlePivot"));
	HandlePivot->SetupAttachment(RootComponent);
	HandlePivot->SetRelativeLocation(FVector(0.f, 0.f, 90.f));

	Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Handle"));
	Handle->SetupAttachment(HandlePivot);
	Handle->SetStaticMesh(CylinderMesh.Object);
	Handle->SetRelativeLocation(FVector(0.f, 0.f, 35.f));
	Handle->SetRelativeScale3D(FVector(0.08f, 0.08f, 0.7f));

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(30.f, 0.f, 175.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(14.f);
	Label->SetTextRenderColor(FColor(255, 220, 140));
}

void ANFSplitLever::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMaterial)
	{
		Base->SetMaterial(0, BodyMaterial);
	}
	if (HandleMaterial)
	{
		Handle->SetMaterial(0, HandleMaterial);
	}
}

void ANFSplitLever::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PullTime = FMath::Max(0.f, PullTime - DeltaSeconds);
	HandlePivot->SetRelativeRotation(FRotator(0.f, 0.f, -40.f * FMath::Sin(PI * PullTime / 0.5f)));
	Label->SetText(FText::FromString(Machine ? FString::Printf(TEXT("PROPORTION\nEntraînement / Validation\n%s"), *Machine->GetModeLabel()) : FString()));
}

bool ANFSplitLever::CanInteract_Implementation(AActor* InstigatorActor) const
{
	return Machine && !Machine->IsRunning();
}

void ANFSplitLever::Interact_Implementation(AActor* InstigatorActor)
{
	if (!Machine)
	{
		return;
	}
	Machine->NextMode();
	PullTime = 0.5f;
	if (PullSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PullSound, GetActorLocation());
	}
}

FText ANFSplitLever::GetInteractionPrompt_Implementation() const
{
	return FText::FromString(Machine ? FString::Printf(TEXT("Changer la proportion (actuellement %s)"), *Machine->GetModeLabel()) : TEXT("Levier"));
}

#undef LOCTEXT_NAMESPACE
