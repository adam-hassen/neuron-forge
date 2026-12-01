// Neuron Forge - ENSIM

#include "Lab/NFDataRoom.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/NFGrabberComponent.h"
#include "Interaction/NFInteractableActor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Player/NFPlayerController.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "NeuronForgeData"

namespace NFDataRoomLook
{
	const FLinearColor Alive(0.15f, 1.f, 0.35f);
	const FLinearColor Dead(1.f, 0.18f, 0.12f);
	const FLinearColor Missing(0.55f, 0.56f, 0.6f);
	const FLinearColor Title(0.55f, 0.85f, 1.f);
	const FLinearColor Warning(1.f, 0.65f, 0.2f);
	const FLinearColor Flag(1.f, 0.95f, 0.2f);

	FString FormatValue(float Value)
	{
		return FString::Printf(TEXT("%.1f"), Value).Replace(TEXT("."), TEXT(","));
	}

	UTextRenderComponent* MakeBoardText(AActor* Owner, const FName Name, float Size, const FVector& Location, const FColor& Color)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Owner->GetRootComponent());
		Text->SetRelativeLocationAndRotation(Location, FRotator(0.f, 180.f, 0.f));	// lisible depuis -X
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetTextRenderColor(Color);
		return Text;
	}
}

// ===========================================================================
// Salle des données

ANFDataRoom::ANFDataRoom()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CloudOrigin"));

	using namespace NFDataRoomLook;
	BoardTitle = MakeBoardText(this, TEXT("BoardTitle"), 34.f, FVector(1300.f, 500.f, 470.f), FColor(140, 220, 255));
	BoardTitle->SetText(LOCTEXT("BoardTitle", "SALLE DES DONNÉES"));
	BoardCounters = MakeBoardText(this, TEXT("BoardCounters"), 24.f, FVector(1300.f, 500.f, 415.f), FColor(255, 235, 200));
	BoardDetail = MakeBoardText(this, TEXT("BoardDetail"), 14.f, FVector(1300.f, 500.f, 360.f), FColor(200, 215, 230));
}

void ANFDataRoom::BeginPlay()
{
	Super::BeginPlay();
	Experiments = FNFExperimentSet::MakeGreenhouse();
	Recycled.Init(false, Experiments.Num());
	SpawnCapsules();
	RefreshBoard();
}

float ANFDataRoom::AxisPosition(float Value, bool bMissing)
{
	if (bMissing)
	{
		return -2.4f;	// rangée « ? », avant l'axe
	}
	if (Value > 10.f)
	{
		return 10.7f + FMath::Min(Value - 10.f, 9.f) * 0.12f;	// au-delà de l'axe : hors échelle
	}
	if (Value < 0.f)
	{
		return -0.7f - FMath::Min(-Value, 9.f) * 0.12f;
	}
	return Value;
}

FVector ANFDataRoom::GetCloudLocation(int32 Index) const
{
	const FNFExperiment& E = Experiments.Experiments[Index];
	// Hauteur propre à chaque expérience ; un doublon se pose juste au-dessus de son original
	const FNFExperiment& Base = (E.Defect == ENFDataDefect::Duplicate && E.DuplicateOf != INDEX_NONE) ? Experiments.Experiments[E.DuplicateOf] : E;
	FRandomStream Rng(Base.Id * 7919 + 13);
	float Height = Rng.FRandRange(HeightRange.X, HeightRange.Y);
	if (&Base != &E)
	{
		Height += 24.f;
	}
	const FVector Local(AxisPosition(E.Water, E.bWaterMissing) * CellSize, AxisPosition(E.Light, E.bLightMissing) * CellSize, Height);
	return GetActorTransform().TransformPosition(Local);
}

void ANFDataRoom::SpawnCapsules()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	Capsules.Reset();
	for (int32 i = 0; i < Experiments.Num(); ++i)
	{
		const FTransform Transform(GetActorRotation(), GetCloudLocation(i));
		ANFDataCapsule* Capsule = World->SpawnActorDeferred<ANFDataCapsule>(ANFDataCapsule::StaticClass(), Transform, this);
		Capsule->Setup(this, i);
		if (CapsuleMaterial)
		{
			Capsule->BodyMaterial = CapsuleMaterial;
		}
		Capsule->FinishSpawning(Transform);
		Capsules.Add(Capsule);
	}
}

TArray<int32> ANFDataRoom::GetKeptIndices() const
{
	TArray<int32> Kept;
	for (int32 i = 0; i < Experiments.Num(); ++i)
	{
		if (!IsRecycled(i))
		{
			Kept.Add(i);
		}
	}
	return Kept;
}

bool ANFDataRoom::IsDefectRemaining(int32 Index) const
{
	const FNFExperiment& E = Experiments.Experiments[Index];
	if (IsRecycled(Index) || !E.IsDefective())
	{
		return false;
	}
	// Doublon : si l'original a été jeté, la copie restante n'est plus en double
	return !(E.Defect == ENFDataDefect::Duplicate && IsRecycled(E.DuplicateOf));
}

int32 ANFDataRoom::GetRemainingDefects(ENFDataDefect Type) const
{
	int32 Count = 0;
	for (int32 i = 0; i < Experiments.Num(); ++i)
	{
		if (IsDefectRemaining(i) && (Type == ENFDataDefect::None || Experiments.Experiments[i].Defect == Type))
		{
			++Count;
		}
	}
	return Count;
}

int32 ANFDataRoom::GetGoodDataThrown() const
{
	int32 Count = 0;
	for (int32 i = 0; i < Experiments.Num(); ++i)
	{
		if (!IsRecycled(i) || Experiments.Experiments[i].IsDefective())
		{
			continue;
		}
		// Jeter l'original d'un doublon (dont la copie reste) revient à retirer le doublon
		bool bCopyKept = false;
		for (int32 j = 0; j < Experiments.Num(); ++j)
		{
			if (Experiments.Experiments[j].DuplicateOf == i && !IsRecycled(j))
			{
				bCopyKept = true;
				break;
			}
		}
		Count += bCopyKept ? 0 : 1;
	}
	return Count;
}

FString ANFDataRoom::GetGoodDataAdvice()
{
	return TEXT("Attention : vous jetez de bonnes expériences ! Ne jetez que les capsules hors des axes, les capsules grises « ? », "
		"les capsules en double, et celles qui clignotent au scanner.");
}

bool ANFDataRoom::Recycle(int32 Index)
{
	if (!Recycled.IsValidIndex(Index) || Recycled[Index])
	{
		return false;
	}
	const int32 DefectsBefore = GetRemainingDefects();
	const int32 GoodBefore = GetGoodDataThrown();
	const ENFDataDefect Type = Experiments.Experiments[Index].Defect;

	Recycled[Index] = true;
	if (ANFDataCapsule* Capsule = GetCapsule(Index))
	{
		Capsule->MarkRecycled();
	}

	const int32 DefectsAfter = GetRemainingDefects();
	const int32 GoodAfter = GetGoodDataThrown();
	if (DefectsAfter < DefectsBefore)
	{
		const UEnum* Enum = StaticEnum<ENFDataDefect>();
		const FString Name = Type == ENFDataDefect::None ? TEXT("doublon") : Enum->GetDisplayNameTextByValue(static_cast<int64>(Type)).ToString().ToLower();
		NotifyPlayer(FString::Printf(TEXT("Défaut retiré : %s. Il en reste %d."), *Name, DefectsAfter), FLinearColor(0.4f, 1.f, 0.5f), 3.f);
		if (DefectRemovedSound)
		{
			UGameplayStatics::PlaySound2D(this, DefectRemovedSound, 0.7f);
		}
		if (IsCleanEnough() && DefectsBefore > MaxRemainingDefects)
		{
			NotifyPlayer(TEXT("Les données sont assez propres ! Direction la machine de découpage."), FLinearColor(0.4f, 1.f, 0.5f), 6.f);
		}
	}
	else if (GoodAfter > GoodBefore)
	{
		NotifyPlayer(FString::Printf(TEXT("Oups : cette expérience était correcte (bonnes données jetées : %d)."), GoodAfter),
			NFDataRoomLook::Warning, 3.5f);
		if (GoodDataThrownSound)
		{
			UGameplayStatics::PlaySound2D(this, GoodDataThrownSound, 0.7f);
		}
		if (GoodAfter >= GoodDataWarningThreshold && GoodAfter - LastWarnedGoodThrown >= GoodDataWarningThreshold)
		{
			LastWarnedGoodThrown = GoodAfter;
			NotifyPlayer(GetGoodDataAdvice(), NFDataRoomLook::Warning, 9.f);
		}
	}
	RefreshBoard();
	OnDataChanged.Broadcast();
	return true;
}

int32 ANFDataRoom::Scan(const FVector& Origin, const FVector& Direction, float HalfAngleDegrees, float Range)
{
	const TArray<int32> Kept = GetKeptIndices();
	const float CosHalf = FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));
	const FVector Dir = Direction.GetSafeNormal();
	int32 Flagged = 0;
	for (int32 Index : Kept)
	{
		ANFDataCapsule* Capsule = GetCapsule(Index);
		if (!Capsule || Capsule->IsHeld())
		{
			continue;
		}
		const FVector ToCapsule = Capsule->GetActorLocation() - Origin;
		const float Distance = ToCapsule.Size();
		if (Distance > Range || Distance < KINDA_SMALL_NUMBER || FVector::DotProduct(ToCapsule / Distance, Dir) < CosHalf)
		{
			continue;
		}
		if (Experiments.ContradictsNeighbors(Index, Kept))
		{
			Capsule->Flag(4.f);
			++Flagged;
		}
	}
	return Flagged;
}

TArray<FNFCardLine> ANFDataRoom::GetCardLines(int32 Index) const
{
	using namespace NFDataRoomLook;
	TArray<FNFCardLine> Lines;
	const FNFExperiment& E = Experiments.Experiments[Index];
	Lines.Add({ FString::Printf(TEXT("EXPÉRIENCE N° %d"), E.Id), Title });

	auto ValueLine = [&Lines](const TCHAR* Name, float Value, bool bMissing)
	{
		if (bMissing)
		{
			Lines.Add({ FString::Printf(TEXT("%s : manquante (remplacée par 0)"), Name), Warning });
		}
		else if (Value < 0.f || Value > 10.f)
		{
			Lines.Add({ FString::Printf(TEXT("%s : %s  (impossible : l'échelle va de 0 à 10)"), Name, *FormatValue(Value)), Warning });
		}
		else
		{
			Lines.Add({ FString::Printf(TEXT("%s : %s"), Name, *FormatValue(Value)), FLinearColor::White });
		}
	};
	ValueLine(TEXT("Eau"), E.Water, E.bWaterMissing);
	ValueLine(TEXT("Lumière"), E.Light, E.bLightMissing);
	Lines.Add(E.bSurvived ? FNFCardLine{ TEXT("Résultat : la plante a survécu"), Alive } : FNFCardLine{ TEXT("Résultat : la plante est morte"), Dead });

	// Doublon : même mesures qu'une autre expérience encore présente
	for (int32 j = 0; j < Experiments.Num(); ++j)
	{
		const FNFExperiment& Other = Experiments.Experiments[j];
		if (j != Index && !IsRecycled(j) && !E.HasMissingValue() && !Other.HasMissingValue()
			&& Other.Water == E.Water && Other.Light == E.Light && Other.bSurvived == E.bSurvived)
		{
			Lines.Add({ FString::Printf(TEXT("Mêmes valeurs que l'expérience n° %d : doublon"), Other.Id), Warning });
			break;
		}
	}
	if (const ANFDataCapsule* Capsule = GetCapsule(Index))
	{
		if (Capsule->IsFlagged())
		{
			Lines.Add({ TEXT("Scanner : ce résultat contredit ses voisines"), Flag });
		}
	}
	return Lines;
}

void ANFDataRoom::RefreshBoard()
{
	BoardCounters->SetText(FText::FromString(FString::Printf(TEXT("Défauts restants : %d   (objectif : %d au plus)"),
		GetRemainingDefects(), MaxRemainingDefects)));
	BoardCounters->SetTextRenderColor(IsCleanEnough() ? FColor(120, 255, 150) : FColor(255, 235, 200));
	BoardDetail->SetText(FText::FromString(FString::Printf(
		TEXT("Valeurs impossibles : %d   ·   Valeurs manquantes : %d   ·   Doublons : %d   ·   Étiquettes fausses : %d\nBonnes données jetées par erreur : %d"),
		GetRemainingDefects(ENFDataDefect::Impossible), GetRemainingDefects(ENFDataDefect::Missing),
		GetRemainingDefects(ENFDataDefect::Duplicate), GetRemainingDefects(ENFDataDefect::WrongLabel), GetGoodDataThrown())));
}

void ANFDataRoom::NotifyPlayer(const FString& Text, const FLinearColor& Color, float Duration) const
{
	if (ANFPlayerController* PC = Cast<ANFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->ShowMessage(Text, Color, Duration);
	}
}

// ===========================================================================
// Capsule

ANFDataCapsule::ANFDataCapsule()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));

	PieceType = ENFPieceType::DataCapsule;
	bReturnHomeOnRelease = true;
	CloseHoldOffset = FVector(62.f, 2.f, -20.f);

	// Capsule de 14 cm de diamètre et ~30 cm de haut ; elle flotte, sans physique
	Mesh->SetStaticMesh(CylinderMesh.Object);
	Mesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.16f));
	Mesh->SetSimulatePhysics(false);
	SetFree();

	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* Cap = CreateDefaultSubobject<UStaticMeshComponent>(i == 0 ? TEXT("TopCap") : TEXT("BottomCap"));
		Cap->SetupAttachment(Mesh);
		Cap->SetStaticMesh(SphereMesh.Object);
		Cap->SetRelativeLocation(FVector(0.f, 0.f, i == 0 ? 50.f : -50.f));
		Cap->SetRelativeScale3D(FVector(1.f, 1.f, 0.875f));
		Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(i == 0 ? TopCap : BottomCap) = Cap;
	}

	MissingMark = CreateDefaultSubobject<UTextRenderComponent>(TEXT("MissingMark"));
	MissingMark->SetupAttachment(Mesh);
	MissingMark->SetUsingAbsoluteScale(true);
	MissingMark->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	MissingMark->SetHorizontalAlignment(EHTA_Center);
	MissingMark->SetVerticalAlignment(EVRTA_TextCenter);
	MissingMark->SetWorldSize(26.f);
	MissingMark->SetText(FText::FromString(TEXT("?")));
	MissingMark->SetTextRenderColor(FColor(255, 200, 90));
	MissingMark->SetVisibility(false);
}

void ANFDataCapsule::Setup(ANFDataRoom* InRoom, int32 InIndex)
{
	Room = InRoom;
	ExperimentIndex = InIndex;
}

const FNFExperiment* ANFDataCapsule::GetExperiment() const
{
	return Room.IsValid() && ExperimentIndex != INDEX_NONE ? &Room->GetExperiment(ExperimentIndex) : nullptr;
}

void ANFDataCapsule::BeginPlay()
{
	Super::BeginPlay();
	const FNFExperiment* E = GetExperiment();
	MissingMark->SetVisibility(E && E->HasMissingValue());
	ApplyAppearance();
}

FLinearColor ANFDataCapsule::GetBaseColor() const
{
	const FNFExperiment* E = GetExperiment();
	if (!E)
	{
		return NFDataRoomLook::Missing;
	}
	if (E->HasMissingValue())
	{
		return NFDataRoomLook::Missing;
	}
	return E->bSurvived ? NFDataRoomLook::Alive : NFDataRoomLook::Dead;
}

void ANFDataCapsule::ApplyAppearance()
{
	Super::ApplyAppearance();
	if (!Mesh || !TopCap || !BottomCap)
	{
		return;
	}
	FLinearColor Glow = GetBaseColor();
	if (IsFlagged())
	{
		// Clignotement jaune quand le scanner l'a signalée
		const float Blink = 0.5f + 0.5f * FMath::Sin(GetWorld() ? GetWorld()->GetTimeSeconds() * 12.f : 0.f);
		Glow = FMath::Lerp(Glow, NFDataRoomLook::Flag * 2.5f, Blink);
	}
	const float Highlight = (IsFocused() || IsHeld()) ? 1.f : 0.f;
	for (UStaticMeshComponent* Part : { Mesh.Get(), TopCap.Get(), BottomCap.Get() })
	{
		if (BodyMaterial)
		{
			Part->SetMaterial(0, BodyMaterial);
		}
		Part->SetVectorParameterValueOnMaterials(TEXT("BaseColor"), FVector(GetBaseColor() * 0.4f));
		Part->SetVectorParameterValueOnMaterials(TEXT("EmissiveColor"), FVector(Glow));
		Part->SetScalarParameterValueOnMaterials(ANFInteractableActor::HighlightParameterName, Highlight);
		Part->SetRenderCustomDepth(Highlight > 0.f);
	}
}

void ANFDataCapsule::SetFree()
{
	// Capsule au repos : visable (Visibility) mais traversable par le joueur
	Mesh->SetSimulatePhysics(false);
	Mesh->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void ANFDataCapsule::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlagTimeRemaining > 0.f)
	{
		FlagTimeRemaining -= DeltaSeconds;
		ApplyAppearance();
	}
	// Le « ? » se tourne vers le joueur
	if (MissingMark->IsVisible())
	{
		if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			const FVector ToCamera = Camera->GetCameraLocation() - MissingMark->GetComponentLocation();
			MissingMark->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
		}
	}
}

void ANFDataCapsule::Flag(float Duration)
{
	FlagTimeRemaining = FMath::Max(FlagTimeRemaining, Duration);
}

FText ANFDataCapsule::GetDisplayName() const
{
	const FNFExperiment* E = GetExperiment();
	return FText::Format(LOCTEXT("Capsule", "l'expérience n° {0}"), FText::AsNumber(E ? E->Id : 0));
}

ANFDataRecycler* ANFDataCapsule::FindRecyclerInRange() const
{
	return ANFDataRecycler::FindInRange(GetWorld(), GetActorLocation());
}

ANFDataRecycler* ANFDataRecycler::FindInRange(const UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ANFDataRecycler> It(World); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Location) <= It->IntakeRadius)
		{
			return *It;
		}
	}
	return nullptr;
}

void ANFDataCapsule::OnReleased()
{
	ANFDataRecycler* Recycler = FindRecyclerInRange();
	Super::OnReleased();
	if (Recycler)
	{
		Recycler->Accept(this);
	}
}

void ANFDataCapsule::MarkRecycled()
{
	bRecycled = true;
	FlagTimeRemaining = 0.f;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
}

// ===========================================================================
// Recycleur

ANFDataRecycler::ANFDataRecycler()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(CylinderMesh.Object);
	Body->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	Body->SetRelativeScale3D(FVector(1.6f, 1.6f, 1.f));

	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(RootComponent);
	Ring->SetStaticMesh(CylinderMesh.Object);
	Ring->SetRelativeLocation(FVector(0.f, 0.f, 101.f));
	Ring->SetRelativeScale3D(FVector(1.45f, 1.45f, 0.03f));
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocationAndRotation(FVector(-90.f, 0.f, 180.f), FRotator(0.f, 180.f, 0.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(20.f);
	Label->SetText(LOCTEXT("RecyclerLabel", "RECYCLEUR\nJetez ici les données défectueuses"));
	Label->SetTextRenderColor(FColor(255, 170, 90));
}

void ANFDataRecycler::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMaterial)
	{
		Body->SetMaterial(0, BodyMaterial);
	}
	if (GlowMaterial)
	{
		Ring->SetMaterial(0, GlowMaterial);
	}
}

void ANFDataRecycler::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PulseTime = FMath::Max(0.f, PulseTime - DeltaSeconds);
	const float Pulse = 1.f + 0.25f * PulseTime / 0.4f;
	Ring->SetRelativeScale3D(FVector(1.45f * Pulse, 1.45f * Pulse, 0.03f));
}

bool ANFDataRecycler::Accept(ANFDataCapsule* Capsule)
{
	ANFDataRoom* Room = Capsule ? Capsule->GetRoom() : nullptr;
	if (!Room || !Room->Recycle(Capsule->GetExperimentIndex()))
	{
		return false;
	}
	PulseTime = 0.4f;
	return true;
}

// ===========================================================================
// Scanner

ANFDataScanner::ANFDataScanner()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));

	PieceType = ENFPieceType::Scanner;
	bReturnHomeOnRelease = true;
	bHeldInLeftHand = true;
	GlowColor = FLinearColor(1.f, 0.85f, 0.2f);

	Mesh->SetStaticMesh(CubeMesh.Object);
	Mesh->SetRelativeScale3D(FVector(0.22f, 0.07f, 0.08f));	// appareil de poche : 22 x 7 x 8 cm
	Mesh->SetSimulatePhysics(false);
	SetFree();

	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Mesh);
	Beam->SetStaticMesh(CylinderMesh.Object);
	Beam->SetUsingAbsoluteLocation(true);
	Beam->SetUsingAbsoluteRotation(true);
	Beam->SetUsingAbsoluteScale(true);
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beam->SetCastShadow(false);
	Beam->SetVisibility(false);
}

void ANFDataScanner::SetFree()
{
	Mesh->SetSimulatePhysics(false);
	Mesh->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

FText ANFDataScanner::GetDisplayName() const
{
	return LOCTEXT("Scanner", "le scanner d'étiquettes");
}

void ANFDataScanner::OnGrabbed(UNFGrabberComponent* Grabber)
{
	Super::OnGrabbed(Grabber);
	HeldBy = Grabber;
	ScanTimer = 0.f;
	if (BeamMaterial)
	{
		Beam->SetMaterial(0, BeamMaterial);
	}
	Beam->SetVisibility(true);
}

void ANFDataScanner::OnReleased()
{
	HeldBy.Reset();
	Beam->SetVisibility(false);
	// Jeté dans le recycleur par erreur : le scanner n'est pas une donnée, il retourne sur son socle
	if (ANFDataRecycler::FindInRange(GetWorld(), GetActorLocation()))
	{
		if (ANFPlayerController* PC = Cast<ANFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->ShowMessage(TEXT("Le scanner n'est pas une donnée : il retourne sur son socle."), FLinearColor(1.f, 0.85f, 0.35f), 4.f);
		}
	}
	Super::OnReleased();	// retour à sa place (bReturnHomeOnRelease)
}

void ANFDataScanner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Pawn = HeldBy.IsValid() ? Cast<APawn>(HeldBy->GetOwner()) : nullptr;
	if (!IsHeld() || !Pawn || !Pawn->GetController())
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	Pawn->GetController()->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector Direction = ViewRotation.Vector();

	// Faisceau visible : du scanner vers la zone visée
	const FVector Start = GetActorLocation();
	const FVector End = ViewLocation + Direction * Range;
	const FVector Axis = End - Start;
	Beam->SetWorldLocationAndRotation(Start + Axis * 0.5f, FRotationMatrix::MakeFromZ(Axis.GetSafeNormal()).Rotator());
	Beam->SetWorldScale3D(FVector(0.025f, 0.025f, Axis.Size() / 100.f));

	ScanTimer -= DeltaSeconds;
	if (ScanTimer <= 0.f)
	{
		ScanTimer = 0.25f;
		for (TActorIterator<ANFDataRoom> It(GetWorld()); It; ++It)
		{
			LastFlagged = It->Scan(ViewLocation, Direction, HalfAngle, Range);
			break;
		}
	}
}

#undef LOCTEXT_NAMESPACE
