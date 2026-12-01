// Neuron Forge - ENSIM
//
// Tests du cycle des données : expériences brutes et leurs défauts, découpage entraînement / validation,
// et mesures de calibrage (effet des défauts, du découpage, de la taille du réseau, du petit lot).

#include "Misc/AutomationTest.h"
#include "Interaction/NFInteractable.h"
#include "Lab/NFDataRoom.h"
#include "Lab/NFLabDoor.h"
#include "Lab/NFLearningCurves.h"
#include "Lab/NFNetworkBuilder.h"
#include "Lab/NFSplitMachine.h"
#include "NeuralNetwork/NFExperimentSet.h"
#include "Tests/NFTestWorld.h"
#include "Training/NFTrainerComponent.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NFDataTests
{
	struct FRun
	{
		bool bSucceeded = false;
		int32 Epochs = 0;
		float Seconds = 0.f;
		float TrainAccuracy = 0.f;
		float ValidationAccuracy = 0.f;
		float BestValidation = 0.f;
		int32 NumTrain = 0;
		int32 NumValidation = 0;
	};

	/** Entraîne exactement comme en jeu (vrai composant, profil de la serre), jusqu'à réussite ou échec. */
	FRun Train(const FNFExperimentSet& Set, const TArray<int32>& Kept, const TArray<FNFLayerConfig>& Hidden,
		float TrainFraction = 0.7f, int32 SmallBatch = 0, float LearningRate = 0.1f, int32 SplitSeed = 7)
	{
		TArray<int32> TrainIdx, ValIdx;
		FNFExperimentSet::Split(Kept, TrainFraction, SplitSeed, TrainIdx, ValIdx, SmallBatch);

		UNFTrainerComponent* Trainer = NewObject<UNFTrainerComponent>(GetTransientPackage());
		Trainer->ApplyProfile(FNFGreenhouseProfile());
		Trainer->SetDatasets(Set.ToDataset(TrainIdx), Set.ToDataset(ValIdx));
		Trainer->Configure(Hidden, LearningRate);
		Trainer->StartTraining();
		FRun Run;
		while (Trainer->IsTraining())
		{
			Trainer->Advance(1);
			Run.BestValidation = FMath::Max(Run.BestValidation, Trainer->GetProgress().ValidationAccuracy);
		}
		Run.bSucceeded = Trainer->GetState() == ENFTrainingState::Succeeded;
		Run.Epochs = Trainer->GetProgress().Epoch;
		Run.Seconds = Run.Epochs / Trainer->EpochsPerSecond;
		Run.TrainAccuracy = Trainer->GetProgress().Accuracy;
		Run.ValidationAccuracy = Trainer->GetSmoothedValidationAccuracy();
		Run.NumTrain = TrainIdx.Num();
		Run.NumValidation = ValIdx.Num();
		Trainer->MarkAsGarbage();
		return Run;
	}

	FString Describe(const TCHAR* Name, const FRun& R)
	{
		return FString::Printf(TEXT("%-34s %s en %3d epochs (%4.1f s) | entr. %3.0f %% / valid. %3.0f %% (max %3.0f %%) | %d / %d ex."),
			Name, R.bSucceeded ? TEXT("RÉUSSI") : TEXT("échec "), R.Epochs, R.Seconds, R.TrainAccuracy * 100.f,
			R.ValidationAccuracy * 100.f, R.BestValidation * 100.f, R.NumTrain, R.NumValidation);
	}

	/** Toutes les bonnes expériences + Keep défauts de chaque type (les premiers trouvés). */
	TArray<int32> KeepDefects(const FNFExperimentSet& Set, int32 KeepPerType, ENFDataDefect OnlyType = ENFDataDefect::None)
	{
		TArray<int32> Kept = Set.CleanIndices();
		TMap<ENFDataDefect, int32> Counts;
		for (int32 i = 0; i < Set.Num(); ++i)
		{
			const ENFDataDefect Type = Set.Experiments[i].Defect;
			if (Type == ENFDataDefect::None || (OnlyType != ENFDataDefect::None && Type != OnlyType))
			{
				continue;
			}
			int32& Count = Counts.FindOrAdd(Type);
			if (Count < KeepPerType)
			{
				Kept.Add(i);
				++Count;
			}
		}
		return Kept;
	}
}

// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNFDataExperimentsTest, "NeuronForge.Data.Experiments", NFTestUtils::Flags)

bool FNFDataExperimentsTest::RunTest(const FString& Parameters)
{
	const FNFExperimentSet Set = FNFExperimentSet::MakeGreenhouse();
	TestEqual(TEXT("200 expériences"), Set.Num(), 200);
	TestEqual(TEXT("40 défauts"), Set.CountDefects(Set.AllIndices()), 40);
	for (ENFDataDefect Type : { ENFDataDefect::Impossible, ENFDataDefect::Missing, ENFDataDefect::Duplicate, ENFDataDefect::WrongLabel })
	{
		TestEqual(FString::Printf(TEXT("10 défauts de type %d"), static_cast<int32>(Type)), Set.CountDefects(Set.AllIndices(), Type), 10);
	}
	TestEqual(TEXT("Reproductible"), FNFExperimentSet::MakeGreenhouse().Experiments[17].Water, Set.Experiments[17].Water);

	TSet<int32> Ids;
	for (int32 i = 0; i < Set.Num(); ++i)
	{
		const FNFExperiment& E = Set.Experiments[i];
		Ids.Add(E.Id);
		const bool bInRange = E.Water >= 0.f && E.Water <= 10.f && E.Light >= 0.f && E.Light <= 10.f;
		switch (E.Defect)
		{
		case ENFDataDefect::None:
			TestTrue(TEXT("Bonne expérience : valeurs dans 0..10"), bInRange && !E.HasMissingValue());
			break;
		case ENFDataDefect::Impossible:
			TestFalse(TEXT("Valeur impossible : hors de 0..10"), bInRange);
			break;
		case ENFDataDefect::Missing:
			TestTrue(TEXT("Valeur manquante signalée"), E.HasMissingValue());
			TestEqual(TEXT("Une valeur manquante est lue comme 0"), E.bWaterMissing ? E.GetTrainingWater() : E.GetTrainingLight(), 0.f);
			break;
		case ENFDataDefect::Duplicate:
		{
			const FNFExperiment& Original = Set.Experiments[E.DuplicateOf];
			TestTrue(TEXT("Doublon identique à l'original"), !Original.IsDefective() && Original.Water == E.Water
				&& Original.Light == E.Light && Original.bSurvived == E.bSurvived);
			break;
		}
		case ENFDataDefect::WrongLabel:
			TestNotEqual(TEXT("Étiquette fausse : contraire de la vraie serre"), E.bSurvived, FNFDataset::GreenhouseSurvives(E.Water, E.Light));
			break;
		}
	}
	TestEqual(TEXT("Numéros uniques"), Ids.Num(), 200);

	// Scanner : les étiquettes fausses contredisent leurs voisines, les bonnes expériences rarement
	int32 WrongFlagged = 0, CleanFlagged = 0;
	const TArray<int32> All = Set.AllIndices();
	for (int32 i = 0; i < Set.Num(); ++i)
	{
		if (Set.ContradictsNeighbors(i, All))
		{
			(Set.Experiments[i].Defect == ENFDataDefect::WrongLabel ? WrongFlagged : CleanFlagged)++;
		}
	}
	AddInfo(FString::Printf(TEXT("Scanner : %d étiquettes fausses sur 10 repérées, %d autres expériences signalées"), WrongFlagged, CleanFlagged));
	TestTrue(TEXT("Le scanner repère au moins 8 étiquettes fausses sur 10"), WrongFlagged >= 8);
	TestTrue(TEXT("Le scanner signale peu d'autres expériences"), CleanFlagged <= 8);
	return true;
}

// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNFDataSplitTest, "NeuronForge.Data.Split", NFTestUtils::Flags)

bool FNFDataSplitTest::RunTest(const FString& Parameters)
{
	const FNFExperimentSet Set = FNFExperimentSet::MakeGreenhouse();
	const TArray<int32> Kept = Set.CleanIndices();
	for (float Fraction : { 0.6f, 0.7f, 0.8f, 0.9f })
	{
		TArray<int32> Train, Val;
		FNFExperimentSet::Split(Kept, Fraction, 7, Train, Val);
		TestEqual(FString::Printf(TEXT("Entraînement %.0f %%"), Fraction * 100.f), Train.Num(), FMath::RoundToInt32(Kept.Num() * Fraction));
		TestEqual(TEXT("Rien de perdu"), Train.Num() + Val.Num(), Kept.Num());
		TSet<int32> Seen(Train);
		bool bDisjoint = true;
		for (int32 Index : Val)
		{
			bDisjoint &= !Seen.Contains(Index);
		}
		TestTrue(TEXT("Une expérience est soit en entraînement, soit en validation"), bDisjoint);
	}
	TArray<int32> TrainA, ValA, TrainB, ValB;
	FNFExperimentSet::Split(Kept, 0.7f, 7, TrainA, ValA);
	FNFExperimentSet::Split(Kept, 0.7f, 7, TrainB, ValB);
	TestTrue(TEXT("Découpage reproductible"), TrainA == TrainB);
	FNFExperimentSet::Split(Kept, 0.7f, 7, TrainA, ValA, 20);
	TestEqual(TEXT("Petit lot : 20 expériences d'entraînement"), TrainA.Num(), 20);
	TestEqual(TEXT("Petit lot : tout le reste en validation"), ValA.Num(), Kept.Num() - 20);
	return true;
}

// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNFDataCalibrationTest, "NeuronForge.Data.Calibration", NFTestUtils::Flags)

bool FNFDataCalibrationTest::RunTest(const FString& Parameters)
{
	using namespace NFDataTests;
	const FNFExperimentSet Set = FNFExperimentSet::MakeGreenhouse();
	const TArray<FNFLayerConfig> Small = { { 5, ENFActivation::ReLU } };
	const TArray<FNFLayerConfig> Big = { { 6, ENFActivation::ReLU }, { 6, ENFActivation::ReLU }, { 6, ENFActivation::ReLU } };
	const TArray<FNFLayerConfig> Tanh5 = { { 5, ENFActivation::Tanh } };

	const FRun Clean = Train(Set, Set.CleanIndices(), Small);
	const FRun CleanTanh = Train(Set, Set.CleanIndices(), Tanh5);
	const FRun Dirty = Train(Set, Set.AllIndices(), Small);
	const FRun Door = Train(Set, KeepDefects(Set, 2), Small);
	AddInfo(Describe(TEXT("Propre, 5 ReLU"), Clean));
	AddInfo(Describe(TEXT("Propre, 5 Tanh"), CleanTanh));
	AddInfo(Describe(TEXT("Tous les défauts, 5 ReLU"), Dirty));
	AddInfo(Describe(TEXT("8 défauts restants, 5 ReLU"), Door));
	AddInfo(Describe(TEXT("4 défauts restants (1/type), 5 ReLU"), Train(Set, KeepDefects(Set, 1), Small)));
	AddInfo(Describe(TEXT("4 défauts restants (1/type), 5 Tanh"), Train(Set, KeepDefects(Set, 1), Tanh5)));
	AddInfo(Describe(TEXT("2 impossibles restantes"), Train(Set, KeepDefects(Set, 2, ENFDataDefect::Impossible), Small)));
	AddInfo(Describe(TEXT("1 impossible restante"), Train(Set, KeepDefects(Set, 1, ENFDataDefect::Impossible), Small)));
	AddInfo(Describe(TEXT("4 étiquettes fausses restantes"), Train(Set, KeepDefects(Set, 4, ENFDataDefect::WrongLabel), Small)));
	AddInfo(Describe(TEXT("2 étiquettes fausses restantes"), Train(Set, KeepDefects(Set, 2, ENFDataDefect::WrongLabel), Small)));
	AddInfo(Describe(TEXT("3 manquantes restantes"), Train(Set, KeepDefects(Set, 3, ENFDataDefect::Missing), Small)));
	for (const TPair<ENFDataDefect, const TCHAR*>& Type : TArray<TPair<ENFDataDefect, const TCHAR*>>{
		{ ENFDataDefect::Impossible, TEXT("Seulement les valeurs impossibles") }, { ENFDataDefect::Missing, TEXT("Seulement les valeurs manquantes") },
		{ ENFDataDefect::Duplicate, TEXT("Seulement les doublons") }, { ENFDataDefect::WrongLabel, TEXT("Seulement les étiquettes fausses") } })
	{
		AddInfo(Describe(Type.Value, Train(Set, KeepDefects(Set, 10, Type.Key), Small)));
	}
	for (float Fraction : { 0.6f, 0.8f, 0.9f })
	{
		AddInfo(Describe(*FString::Printf(TEXT("Propre, découpage %.0f/%.0f"), Fraction * 100.f, 100.f - Fraction * 100.f),
			Train(Set, Set.CleanIndices(), Small, Fraction)));
	}
	// Robustesse : 8 découpages différents
	struct FCase { const TCHAR* Name; TArray<int32> Kept; TArray<FNFLayerConfig> Hidden; int32 SmallBatch; };
	const TArray<FCase> Cases = {
		{ TEXT("propre 5 ReLU"), Set.CleanIndices(), Small, 0 },
		{ TEXT("propre 5 Tanh"), Set.CleanIndices(), Tanh5, 0 },
		{ TEXT("propre 6-6-6"), Set.CleanIndices(), Big, 0 },
		{ TEXT("1 impossible"), KeepDefects(Set, 1, ENFDataDefect::Impossible), Small, 0 },
		{ TEXT("3 manquantes"), KeepDefects(Set, 3, ENFDataDefect::Missing), Small, 0 },
		{ TEXT("4 étiq. fausses"), KeepDefects(Set, 4, ENFDataDefect::WrongLabel), Small, 0 },
		{ TEXT("1 de chaque"), KeepDefects(Set, 1), Small, 0 },
		{ TEXT("3 restants"), KeepDefects(Set, 1, ENFDataDefect::None).FilterByPredicate([&Set](int32 i) { return Set.Experiments[i].Defect != ENFDataDefect::Duplicate; }), Small, 0 },
		{ TEXT("2 restants"), KeepDefects(Set, 1, ENFDataDefect::None).FilterByPredicate([&Set](int32 i) { return Set.Experiments[i].Defect != ENFDataDefect::Duplicate && Set.Experiments[i].Defect != ENFDataDefect::Impossible; }), Small, 0 },
		{ TEXT("tous les défauts"), Set.AllIndices(), Small, 0 },
		{ TEXT("petit lot 5 ReLU"), Set.CleanIndices(), Small, 20 },
		{ TEXT("petit lot 6-6-6"), Set.CleanIndices(), Big, 20 },
	};
	TMap<FString, TArray<FRun>> Runs;
	for (const FCase& Case : Cases)
	{
		FString Line = FString::Printf(TEXT("ROBUSTESSE %-18s"), Case.Name);
		int32 Wins = 0;
		TArray<FRun>& CaseRuns = Runs.Add(Case.Name);
		for (int32 SplitSeed = 1; SplitSeed <= 8; ++SplitSeed)
		{
			const FRun R = Train(Set, Case.Kept, Case.Hidden, 0.7f, Case.SmallBatch, 0.1f, SplitSeed);
			CaseRuns.Add(R);
			Wins += R.bSucceeded ? 1 : 0;
			Line += FString::Printf(TEXT(" %s%.0f/%.0f@%.0fs"), R.bSucceeded ? TEXT("+") : TEXT("-"), R.TrainAccuracy * 100.f, R.BestValidation * 100.f, R.Seconds);
		}
		AddInfo(FString::Printf(TEXT("%s | %d/8"), *Line, Wins));
	}
	auto Wins = [&Runs](const TCHAR* Name) { return Runs[Name].FilterByPredicate([](const FRun& R) { return R.bSucceeded; }).Num(); };

	// Un bon modèle sur des données propres réussit, en 10 à 30 secondes de jeu environ
	TestTrue(TEXT("Données propres, 5 ReLU : au moins 7 réussites sur 8"), Wins(TEXT("propre 5 ReLU")) >= 7);
	for (const FRun& R : Runs[TEXT("propre 5 ReLU")])
	{
		TestTrue(TEXT("Réussite en moins de 30 s de jeu"), !R.bSucceeded || R.Seconds <= 30.f);
	}
	// Honnêteté : sur ce problème simple, un gros réseau ne fait ni mieux ni pire
	TestTrue(TEXT("Gros réseau 6-6-6 : autant de réussites que le petit, à 2 près"),
		FMath::Abs(Wins(TEXT("propre 6-6-6")) - Wins(TEXT("propre 5 ReLU"))) <= 2);
	// Les défauts dégradent réellement l'entraînement
	TestEqual(TEXT("Avec tous les défauts, le modèle échoue toujours"), Wins(TEXT("tous les défauts")), 0);
	float MeanBest = 0.f;
	for (const FRun& R : Runs[TEXT("tous les défauts")])
	{
		TestTrue(TEXT("Avec tous les défauts, la validation n'atteint jamais la cible"), R.BestValidation < FNFGreenhouseProfile().TargetValidationAccuracy);
		MeanBest += R.BestValidation / 8.f;
	}
	TestTrue(TEXT("Avec tous les défauts, la meilleure validation est en moyenne sous 78 %"), MeanBest < 0.78f);
	TestTrue(TEXT("Un défaut de chaque type gêne déjà le modèle"), Wins(TEXT("1 de chaque")) < Wins(TEXT("propre 5 ReLU")));
	TestTrue(TEXT("Seuil de la porte (3 défauts restants) : le modèle réussit le plus souvent"), Wins(TEXT("3 restants")) >= 5);
	// Petit lot : le modèle apprend par cœur ses 20 exemples, la validation ne suit pas
	int32 Memorized = 0;
	for (const FRun& R : Runs[TEXT("petit lot 5 ReLU")])
	{
		Memorized += (R.TrainAccuracy >= 0.95f && R.TrainAccuracy - R.ValidationAccuracy >= 0.08f) ? 1 : 0;
	}
	TestTrue(TEXT("Petit lot : entraînement ≥ 95 % et validation au moins 8 points dessous, 6 fois sur 8"), Memorized >= 6);

	const FRun BigClean = Train(Set, Set.CleanIndices(), Big);
	const FRun SmallBatch = Train(Set, Set.CleanIndices(), Small, 0.7f, 20);
	const FRun BigSmallBatch = Train(Set, Set.CleanIndices(), Big, 0.7f, 20);
	AddInfo(Describe(TEXT("Propre, gros réseau 6-6-6"), BigClean));
	AddInfo(Describe(TEXT("Petit lot (20), 5 ReLU"), SmallBatch));
	AddInfo(Describe(TEXT("Petit lot (20), 6-6-6"), BigSmallBatch));
	return true;
}

// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNFDataRoomTest, "NeuronForge.Data.DataRoom", NFTestUtils::Flags)

bool FNFDataRoomTest::RunTest(const FString& Parameters)
{
	NFTestUtils::FScopedTestWorld TestWorld(TEXT("NFDataRoomWorld"));
	UWorld* World = TestWorld.World;
	ANFDataRoom* Room = World->SpawnActor<ANFDataRoom>(ANFDataRoom::StaticClass(), FTransform::Identity);
	const FNFExperimentSet& Set = Room->GetExperiments();
	TestEqual(TEXT("200 capsules dans le nuage"), Room->GetCapsules().Num(), 200);
	TestEqual(TEXT("40 défauts au départ"), Room->GetRemainingDefects(), 40);
	TestFalse(TEXT("Pas assez propre au départ"), Room->IsCleanEnough());

	// Placement : hors échelle au-delà des axes, manquantes sur la rangée « ? », doublons superposés
	const float Cell = Room->CellSize;
	int32 FirstImpossible = INDEX_NONE, FirstMissing = INDEX_NONE, FirstWrong = INDEX_NONE, FirstDuplicate = INDEX_NONE, FirstClean = INDEX_NONE;
	for (int32 i = 0; i < Set.Num(); ++i)
	{
		const FNFExperiment& E = Set.Experiments[i];
		const FVector P = Room->GetCapsule(i)->GetActorLocation();
		const bool bInsideAxes = P.X >= -1.f && P.X <= 10.f * Cell + 1.f && P.Y >= -1.f && P.Y <= 10.f * Cell + 1.f;
		switch (E.Defect)
		{
		case ENFDataDefect::Impossible:
			TestFalse(TEXT("Valeur impossible : la capsule flotte hors des axes"), bInsideAxes);
			FirstImpossible = FirstImpossible == INDEX_NONE ? i : FirstImpossible;
			break;
		case ENFDataDefect::Missing:
			TestTrue(TEXT("Valeur manquante : capsule sur la rangée « ? »"), FMath::IsNearlyEqual(E.bWaterMissing ? P.X : P.Y, -2.4f * Cell, 1.f));
			TestTrue(TEXT("Valeur manquante : capsule grise"), Room->GetCapsule(i)->GetBaseColor().Equals(FLinearColor(0.55f, 0.56f, 0.6f)));
			FirstMissing = FirstMissing == INDEX_NONE ? i : FirstMissing;
			break;
		case ENFDataDefect::Duplicate:
		{
			const FVector O = Room->GetCapsule(E.DuplicateOf)->GetActorLocation();
			TestTrue(TEXT("Doublon : posé juste au-dessus de son original"), FVector::Dist2D(P, O) < 1.f && P.Z > O.Z);
			FirstDuplicate = FirstDuplicate == INDEX_NONE ? i : FirstDuplicate;
			break;
		}
		case ENFDataDefect::WrongLabel:
			TestTrue(TEXT("Étiquette fausse : capsule dans les axes"), bInsideAxes);
			FirstWrong = FirstWrong == INDEX_NONE ? i : FirstWrong;
			break;
		default:
			TestTrue(TEXT("Bonne expérience : capsule dans les axes"), bInsideAxes);
			break;
		}
	}
	for (int32 i = 0; i < Set.Num() && FirstClean == INDEX_NONE; ++i)
	{
		const bool bHasCopy = Set.Experiments.ContainsByPredicate([i](const FNFExperiment& E) { return E.DuplicateOf == i; });
		if (!Set.Experiments[i].IsDefective() && !bHasCopy)
		{
			FirstClean = i;
		}
	}

	// Fiche
	const auto CardContains = [Room](int32 Index, const TCHAR* Text)
	{
		for (const FNFCardLine& Line : Room->GetCardLines(Index))
		{
			if (Line.Text.Contains(Text))
			{
				return true;
			}
		}
		return false;
	};
	TestTrue(TEXT("Fiche : numéro de l'expérience"), CardContains(FirstClean, *FString::Printf(TEXT("N° %d"), Set.Experiments[FirstClean].Id)));
	TestTrue(TEXT("Fiche : valeur manquante remplacée par 0"), CardContains(FirstMissing, TEXT("manquante (remplacée par 0)")));
	TestTrue(TEXT("Fiche : valeur impossible signalée"), CardContains(FirstImpossible, TEXT("impossible")));
	TestTrue(TEXT("Fiche : doublon signalé"), CardContains(FirstDuplicate, TEXT("doublon")));

	// Scanner : viser l'étiquette fausse depuis 3 m la fait clignoter
	ANFDataCapsule* Wrong = Room->GetCapsule(FirstWrong);
	const FVector Eye = Wrong->GetActorLocation() - FVector(300.f, 0.f, 0.f);
	TestTrue(TEXT("Le scanner signale au moins une capsule"), Room->Scan(Eye, FVector(1.f, 0.f, 0.f), 10.f, 1000.f) >= 1);
	TestTrue(TEXT("L'étiquette fausse visée clignote"), Wrong->IsFlagged());
	TestTrue(TEXT("Fiche : signalée par le scanner"), CardContains(FirstWrong, TEXT("contredit")));

	// Recycleur : une capsule relâchée à portée est avalée ; ailleurs, elle revient à sa place
	ANFDataRecycler* Recycler = World->SpawnActor<ANFDataRecycler>(ANFDataRecycler::StaticClass(), FTransform(FVector(-800.f, 1500.f, 0.f)));
	ANFDataCapsule* Impossible = Room->GetCapsule(FirstImpossible);
	Impossible->OnGrabbed(nullptr);
	Impossible->SetActorLocation(Recycler->GetActorLocation() + FVector(50.f, 0.f, 120.f));
	Impossible->OnReleased();
	TestTrue(TEXT("Capsule défectueuse avalée par le recycleur"), Room->IsRecycled(FirstImpossible) && Impossible->IsHidden());
	TestEqual(TEXT("39 défauts restants"), Room->GetRemainingDefects(), 39);
	TestEqual(TEXT("Aucune bonne donnée jetée"), Room->GetGoodDataThrown(), 0);

	ANFDataCapsule* Clean = Room->GetCapsule(FirstClean);
	const FVector Home = Clean->GetActorLocation();
	Clean->OnGrabbed(nullptr);
	Clean->SetActorLocation(Home + FVector(0.f, 400.f, 50.f));
	Clean->OnReleased();
	TestFalse(TEXT("Loin du recycleur, la capsule n'est pas jetée"), Room->IsRecycled(FirstClean));
	TestTrue(TEXT("Elle revient à sa place"), TestWorld.StepUntil([Clean, Home]() { return !Clean->IsReturningHome() && FVector::Dist(Clean->GetActorLocation(), Home) < 2.f; }, 300));

	TestTrue(TEXT("Jeter une bonne expérience"), Room->Recycle(FirstClean));
	TestEqual(TEXT("Bonne donnée jetée comptée"), Room->GetGoodDataThrown(), 1);
	TestFalse(TEXT("On ne jette pas deux fois"), Room->Recycle(FirstClean));

	// Doublon : jeter l'original plutôt que la copie retire aussi le doublon
	const int32 Original = Set.Experiments[FirstDuplicate].DuplicateOf;
	const int32 Before = Room->GetRemainingDefects();
	Room->Recycle(Original);
	TestEqual(TEXT("Jeter l'original d'un doublon retire le doublon"), Room->GetRemainingDefects(), Before - 1);
	TestEqual(TEXT("... sans compter une bonne donnée jetée"), Room->GetGoodDataThrown(), 1);

	// Nettoyage jusqu'au seuil : 3 défauts au plus
	for (int32 i = 0; i < Set.Num() && Room->GetRemainingDefects() > Room->MaxRemainingDefects; ++i)
	{
		if (Room->IsDefectRemaining(i))
		{
			Room->Recycle(i);
		}
	}
	TestTrue(TEXT("Assez propre à 3 défauts restants"), Room->IsCleanEnough());
	TestEqual(TEXT("Défauts retirés"), Room->GetDefectsRemoved(), 40 - Room->MaxRemainingDefects);
	TestEqual(TEXT("Expériences gardées"), Room->GetKeptIndices().Num(), 200 - 1 - Room->GetDefectsRemoved());
	return true;
}

// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNFSplitMachineTest, "NeuronForge.Data.SplitMachine", NFTestUtils::Flags)

bool FNFSplitMachineTest::RunTest(const FString& Parameters)
{
	NFTestUtils::FScopedTestWorld TestWorld(TEXT("NFSplitMachineWorld"));
	UWorld* World = TestWorld.World;

	ANFNetworkBuilder* Builder = World->SpawnActorDeferred<ANFNetworkBuilder>(ANFNetworkBuilder::StaticClass(), FTransform::Identity);
	Builder->Problem = ENFProblem::Greenhouse;
	Builder->LearningRateIndex = 2;
	Builder->FinishSpawning(FTransform::Identity);

	const FTransform DoorTransform(FVector(2000.f, 0.f, 0.f));
	ANFLabDoor* Door = World->SpawnActorDeferred<ANFLabDoor>(ANFLabDoor::StaticClass(), DoorTransform);
	Door->Builder = Builder;
	Door->bOpenOnTrainingSuccess = false;
	Door->FinishSpawning(DoorTransform);

	ANFDataRoom* Room = World->SpawnActor<ANFDataRoom>(ANFDataRoom::StaticClass(), FTransform(FVector(-4000.f, 0.f, 0.f)));
	const FTransform MachineTransform(FVector(-2600.f, 0.f, 0.f));
	ANFSplitMachine* Machine = World->SpawnActorDeferred<ANFSplitMachine>(ANFSplitMachine::StaticClass(), MachineTransform);
	Machine->DataRoom = Room;
	Machine->Builder = Builder;
	Machine->ForgeDoor = Door;
	Machine->FinishSpawning(MachineTransform);
	ANFSplitLever* Lever = World->SpawnActor<ANFSplitLever>(ANFSplitLever::StaticClass(), FTransform(FVector(-2600.f, 600.f, 0.f)));
	Lever->Machine = Machine;

	// Données sales : la machine refuse
	TestFalse(TEXT("Découpage refusé tant que les données sont sales"), Machine->SplitNow());
	TestFalse(TEXT("Machine non interactive"), INFInteractable::Execute_CanInteract(Machine, nullptr));
	TestTrue(TEXT("Elle explique pourquoi"), Machine->GetBlockReason().Contains(TEXT("Nettoyez")));
	TestFalse(TEXT("Porte de la Forge fermée"), Door->IsOpen());

	// Nettoyage jusqu'au seuil
	for (int32 i = 0; i < Room->GetExperiments().Num() && !Room->IsCleanEnough(); ++i)
	{
		if (Room->IsDefectRemaining(i))
		{
			Room->Recycle(i);
		}
	}
	const int32 Kept = Room->GetKeptIndices().Num();
	TestEqual(TEXT("Mode de départ 70 / 30"), Machine->GetModeLabel(), FString(TEXT("70 / 30")));

	// Découpage animé sur les tapis
	TestTrue(TEXT("Découpage lancé"), Machine->StartSplit());
	TestTrue(TEXT("La machine tourne"), Machine->IsRunning());
	TestTrue(TEXT("Le découpage se termine"), TestWorld.StepUntil([Machine]() { return !Machine->IsRunning(); }, 1200));
	TestTrue(TEXT("Découpage fait"), Machine->IsSplitDone());
	TestEqual(TEXT("70 % en entraînement"), Machine->GetTrainCount(), FMath::RoundToInt32(Kept * 0.7f));
	TestEqual(TEXT("Rien de perdu"), Machine->GetTrainCount() + Machine->GetValidationCount(), Kept);
	TestFalse(TEXT("Validation assez grande en 70 / 30"), Machine->IsValidationTooSmall());

	// La Forge reçoit les deux bacs et la porte s'ouvre
	UNFTrainerComponent* Trainer = Builder->GetTrainer();
	TestEqual(TEXT("La Forge apprend sur le bac Entraînement"), Trainer->GetDataset().Num(), Machine->GetTrainCount());
	TestEqual(TEXT("La Forge vérifie sur le bac Validation"), Trainer->GetValidationDataset().Num(), Machine->GetValidationCount());
	TestTrue(TEXT("Données venues de la salle"), Builder->HasCustomTrainingData());
	TestTrue(TEXT("La porte de la Forge s'ouvre"), TestWorld.StepUntil([Door]() { return Door->IsOpen(); }, 600));

	// Levier : 80/20, 90/10 (validation trop petite), petit lot, puis retour à 60/40
	INFInteractable::Execute_Interact(Lever, nullptr);
	TestEqual(TEXT("Levier : 80 / 20"), Machine->GetModeLabel(), FString(TEXT("80 / 20")));
	TestFalse(TEXT("Changer le réglage demande de relancer le découpage"), Machine->IsSplitDone());
	INFInteractable::Execute_Interact(Lever, nullptr);
	TestTrue(TEXT("Découpage 90 / 10"), Machine->SplitNow());
	TestTrue(TEXT("90 / 10 : validation trop petite"), Machine->IsValidationTooSmall());
	INFInteractable::Execute_Interact(Lever, nullptr);
	TestTrue(TEXT("Mode petit lot"), Machine->IsSmallBatchMode());
	TestTrue(TEXT("Découpage petit lot"), Machine->SplitNow());
	TestEqual(TEXT("Petit lot : 20 expériences d'entraînement"), Machine->GetTrainCount(), 20);
	TestEqual(TEXT("Petit lot : tout le reste en validation"), Machine->GetValidationCount(), Kept - 20);
	TestEqual(TEXT("La Forge reçoit le petit lot"), Trainer->GetDataset().Num(), 20);
	INFInteractable::Execute_Interact(Lever, nullptr);
	TestEqual(TEXT("Le levier boucle sur 60 / 40"), Machine->GetModeLabel(), FString(TEXT("60 / 40")));

	// Les données changent après le découpage : il faut relancer
	TestTrue(TEXT("Découpage 60 / 40"), Machine->SplitNow());
	for (int32 i = 0; i < Room->GetExperiments().Num(); ++i)
	{
		if (!Room->IsRecycled(i))
		{
			Room->Recycle(i);
			break;
		}
	}
	TestFalse(TEXT("Données modifiées : découpage à relancer"), Machine->IsSplitDone());
	return true;
}

// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNFLearningCurvesTest, "NeuronForge.Data.LearningCurves", NFTestUtils::Flags)

bool FNFLearningCurvesTest::RunTest(const FString& Parameters)
{
	NFTestUtils::FScopedTestWorld TestWorld(TEXT("NFLearningCurvesWorld"));
	UWorld* World = TestWorld.World;

	ANFNetworkBuilder* Builder = World->SpawnActorDeferred<ANFNetworkBuilder>(ANFNetworkBuilder::StaticClass(), FTransform::Identity);
	Builder->Problem = ENFProblem::Greenhouse;
	Builder->LearningRateIndex = 2;
	Builder->HiddenLayers = { { 5, ENFActivation::ReLU } };
	Builder->FinishSpawning(FTransform::Identity);
	ANFLearningCurves* Curves = World->SpawnActorDeferred<ANFLearningCurves>(ANFLearningCurves::StaticClass(), FTransform(FVector(0.f, 2000.f, 300.f)));
	Curves->Builder = Builder;
	Curves->FinishSpawning(FTransform(FVector(0.f, 2000.f, 300.f)));
	UNFTrainerComponent* Trainer = Builder->GetTrainer();

	TestTrue(TEXT("Avant l'entraînement : invitation à lancer"), Curves->GetVerdictText().Contains(TEXT("Lancez")));

	// Bon modèle sur des données propres : réussite jugée sur la validation, deux courbes tracées
	Trainer->EpochsPerSecond = 300.f;
	TestTrue(TEXT("Entraînement lancé"), Builder->StartTraining());
	TestWorld.StepUntil([Trainer]() { return !Trainer->IsTraining(); }, 600);
	TestEqual(TEXT("5 ReLU réussit"), Trainer->GetState(), ENFTrainingState::Succeeded);
	const int32 Epochs = Trainer->GetProgress().Epoch;
	TestEqual(TEXT("Une valeur d'entraînement par epoch"), Trainer->GetAccuracyHistory().Num(), Epochs);
	TestEqual(TEXT("Une valeur de validation par epoch"), Trainer->GetValidationHistory().Num(), Epochs);
	TestTrue(TEXT("Réussite décidée par la validation"), Trainer->GetSmoothedValidationAccuracy() >= Trainer->TargetValidationAccuracy);
	Curves->Redraw();
	const float U = static_cast<float>(Epochs) / Trainer->MaxEpochs;
	auto NearColor = [Curves](float U, float V, const FColor& Wanted)
	{
		for (int32 dx = -2; dx <= 2; ++dx)
		{
			for (int32 dy = -2; dy <= 2; ++dy)
			{
				if (Curves->GetPixel(U + dx / 256.f, V + dy / 256.f) == Wanted)
				{
					return true;
				}
			}
		}
		return false;
	};
	TestTrue(TEXT("Courbe d'entraînement tracée au dernier point"),
		NearColor(U, Curves->AccuracyToV(Trainer->GetAccuracyHistory().Last()), ANFLearningCurves::TrainColor));
	TestTrue(TEXT("Courbe de validation tracée au dernier point"),
		NearColor(U, Curves->AccuracyToV(Trainer->GetValidationHistory().Last()), ANFLearningCurves::ValidationColor));
	TestTrue(TEXT("Objectif tracé en vert"), NearColor(0.01f, Curves->AccuracyToV(Trainer->TargetValidationAccuracy), ANFLearningCurves::TargetColor));
	TestTrue(TEXT("Bilan : réussi"), Curves->GetVerdictText().Contains(TEXT("Réussi")));

	// Petit lot : le modèle apprend par cœur, la validation ne suit pas
	const FNFExperimentSet Set = FNFExperimentSet::MakeGreenhouse();
	TArray<int32> Train, Validation;
	FNFExperimentSet::Split(Set.CleanIndices(), 0.7f, 7, Train, Validation, 20);
	Builder->SetTrainingData(Set.ToDataset(Train), Set.ToDataset(Validation));
	TestEqual(TEXT("Petit lot chargé"), Trainer->GetDataset().Num(), 20);
	TestTrue(TEXT("Courbes effacées"), Trainer->GetAccuracyHistory().Num() == 0);
	Trainer->EpochsPerSecond = 3000.f;
	TestTrue(TEXT("Entraînement petit lot lancé"), Builder->StartTraining());
	TestWorld.StepUntil([Trainer]() { return !Trainer->IsTraining(); }, 600);
	AddInfo(FString::Printf(TEXT("Petit lot : entraînement %.0f %%, validation %.0f %%, %d epochs"),
		Trainer->GetProgress().Accuracy * 100.f, Trainer->GetSmoothedValidationAccuracy() * 100.f, Trainer->GetProgress().Epoch));
	TestEqual(TEXT("Petit lot : échec sur la validation"), Trainer->GetState(), ENFTrainingState::Failed);
	TestTrue(TEXT("Petit lot : appris par cœur"), Builder->IsMemorizing());
	TestTrue(TEXT("Bilan : appris par cœur, la taille du réseau compte peu"), Curves->GetVerdictText().Contains(TEXT("par cœur"))
		&& Curves->GetVerdictText().Contains(TEXT("plus gros")));
	TestTrue(TEXT("Conseil de l'holotable : manque d'exemples"), Builder->GetHintText().Contains(TEXT("manque des exemples")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
