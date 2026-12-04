// Tests for the module on its own. A fake host stands in for the application,
// so these prove the module's side of OBJ-1 without any sample code.

#include "HTUIObjectSubsystem.h"
#include "HTUIFakeObjectHost.h"
#include "HTUITestWorld.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HTUIObjectsTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHTUICatalogEntry MakeEntry(FName Id)
	{
		FHTUICatalogEntry Entry;
		Entry.CatalogId = Id;
		Entry.DisplayName = FText::FromName(Id);
		Entry.ActorClass = AActor::StaticClass();
		return Entry;
	}

	/** A test world with a fake host already registered. */
	struct FSetup
	{
		FHTUITestWorld World;
		UHTUIObjectSubsystem* Objects = nullptr;
		UHTUIFakeObjectHost* Host = nullptr;

		explicit FSetup(TArray<FHTUICatalogEntry> Catalog = { MakeEntry(TEXT("Chair")), MakeEntry(TEXT("Table")) })
		{
			Objects = World.Get()->GetSubsystem<UHTUIObjectSubsystem>();
			Host = NewObject<UHTUIFakeObjectHost>(World.Get());
			Host->Catalog = MoveTemp(Catalog);
			Objects->SetHost(Host);
		}
	};
}

using namespace HTUIObjectsTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsCatalogTest, "HTUI.Objects.CatalogComesFromHost", Flags)
bool FHTUIObjectsCatalogTest::RunTest(const FString& Parameters)
{
	FSetup Setup;

	TestEqual(TEXT("Host was asked for its catalog once"), Setup.Host->GetCatalogCalls, 1);
	TestEqual(TEXT("Module has both entries"), Setup.Objects->GetCatalog().Num(), 2);
	TestNotNull(TEXT("Chair is findable"), Setup.Objects->FindCatalogEntry(TEXT("Chair")));
	TestNull(TEXT("Unknown id isn't"), Setup.Objects->FindCatalogEntry(TEXT("Sofa")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsCatalogValidationTest, "HTUI.Objects.CatalogSkipsBrokenEntries", Flags)
bool FHTUIObjectsCatalogValidationTest::RunTest(const FString& Parameters)
{
	FHTUICatalogEntry NoId = MakeEntry(NAME_None);
	FHTUICatalogEntry NoClass = MakeEntry(TEXT("Lamp"));
	NoClass.ActorClass.Reset();

	AddExpectedMessage(TEXT("Skipping catalog entry"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 3);
	FSetup Setup({ MakeEntry(TEXT("Chair")), NoId, NoClass, MakeEntry(TEXT("Chair")) });

	TestEqual(TEXT("Only the first good Chair is kept"), Setup.Objects->GetCatalog().Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsCheckRoutedTest, "HTUI.Objects.CheckIsDecidedByHost", Flags)
bool FHTUIObjectsCheckRoutedTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	Setup.Host->CheckAnswer = FHTUIPlacementCheck::Invalid(FText::FromString(TEXT("Test reason")));

	const FHTUIPlacementCheck Check = Setup.Objects->CheckPlacement(TEXT("Chair"), FTransform::Identity);
	TestFalse(TEXT("Host said invalid, so it's invalid"), Check.bValid);
	TestEqual(TEXT("Host's reason is passed through unchanged"), Check.Reason.ToString(), FString(TEXT("Test reason")));
	TestEqual(TEXT("Host was asked once"), Setup.Host->CheckCalls, 1);

	Setup.Host->CheckAnswer = FHTUIPlacementCheck::Valid();
	TestTrue(TEXT("Host said valid, so it's valid"), Setup.Objects->CheckPlacement(TEXT("Chair"), FTransform::Identity).bValid);

	// An id that isn't in the catalog is refused before the host is bothered.
	TestFalse(TEXT("Unknown entry is invalid"), Setup.Objects->CheckPlacement(TEXT("Sofa"), FTransform::Identity).bValid);
	TestEqual(TEXT("Host wasn't asked about it"), Setup.Host->CheckCalls, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsCheckNoSideEffectsTest, "HTUI.Objects.CheckHasNoSideEffects", Flags)
bool FHTUIObjectsCheckNoSideEffectsTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	const int32 ActorsBefore = Setup.World.CountActors();

	for (int32 i = 0; i < 10; ++i)
	{
		Setup.Objects->CheckPlacement(TEXT("Chair"), FTransform(FVector(i * 10.0, 0.0, 0.0)));
	}

	TestEqual(TEXT("Ten checks reached the host"), Setup.Host->CheckCalls, 10);
	TestEqual(TEXT("Nothing was spawned"), Setup.Host->SpawnedIds.Num(), 0);
	TestEqual(TEXT("World has the same actors"), Setup.World.CountActors(), ActorsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsPlaceTest, "HTUI.Objects.PlaceGoesThroughHost", Flags)
bool FHTUIObjectsPlaceTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	const int32 ActorsBefore = Setup.World.CountActors();
	const FTransform Where(FRotator(0.0, 90.0, 0.0), FVector(100.0, 50.0, 0.0));

	FHTUIObjectId Id;
	const FHTUIPlacementCheck Result = Setup.Objects->PlaceObject(TEXT("Chair"), Where, Id);

	TestTrue(TEXT("Placement succeeded"), Result.bValid);
	TestTrue(TEXT("Got a real id"), Id.IsValid());
	TestEqual(TEXT("Host checked first"), Setup.Host->CheckCalls, 1);
	if (TestEqual(TEXT("Host spawned once"), Setup.Host->SpawnedIds.Num(), 1))
	{
		TestTrue(TEXT("With the id the module chose"), Setup.Host->SpawnedIds[0] == Id);
		TestEqual(TEXT("With the right entry"), Setup.Host->SpawnedCatalogIds[0], FName(TEXT("Chair")));
		TestTrue(TEXT("At the right transform"), Setup.Host->SpawnedTransforms[0].Equals(Where));
	}
	TestEqual(TEXT("The module spawned no actor itself"), Setup.World.CountActors(), ActorsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsPlaceRefusedTest, "HTUI.Objects.RefusedPlacementCreatesNothing", Flags)
bool FHTUIObjectsPlaceRefusedTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	FHTUIObjectId Id;

	// The check fails: the host must not be asked to spawn.
	Setup.Host->CheckAnswer = FHTUIPlacementCheck::Invalid(FText::FromString(TEXT("Overlaps the wall")));
	FHTUIPlacementCheck Result = Setup.Objects->PlaceObject(TEXT("Chair"), FTransform::Identity, Id);
	TestFalse(TEXT("Invalid check means no placement"), Result.bValid);
	TestFalse(TEXT("No id handed out"), Id.IsValid());
	TestEqual(TEXT("Spawn never called"), Setup.Host->SpawnedIds.Num(), 0);

	// The check passes but the spawn fails (the room changed): no id either.
	Setup.Host->CheckAnswer = FHTUIPlacementCheck::Valid();
	Setup.Host->SpawnAnswer = FHTUIPlacementCheck::Invalid(FText::FromString(TEXT("Space is occupied")));
	Result = Setup.Objects->PlaceObject(TEXT("Chair"), FTransform::Identity, Id);
	TestFalse(TEXT("Failed spawn means no placement"), Result.bValid);
	TestEqual(TEXT("Host's reason comes back"), Result.Reason.ToString(), FString(TEXT("Space is occupied")));
	TestFalse(TEXT("No id handed out"), Id.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsTwoIdsTest, "HTUI.Objects.SameEntryTwiceGivesTwoIds", Flags)
bool FHTUIObjectsTwoIdsTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	FHTUIObjectId First;
	FHTUIObjectId Second;

	Setup.Objects->PlaceObject(TEXT("Chair"), FTransform(FVector(0.0, 0.0, 0.0)), First);
	Setup.Objects->PlaceObject(TEXT("Chair"), FTransform(FVector(200.0, 0.0, 0.0)), Second);

	TestTrue(TEXT("Both ids are real"), First.IsValid() && Second.IsValid());
	TestTrue(TEXT("They're different"), First != Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsRemoveRestoreTest, "HTUI.Objects.RemoveAndRestoreGoThroughHost", Flags)
bool FHTUIObjectsRemoveRestoreTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	FHTUIObjectId Id;
	Setup.Objects->PlaceObject(TEXT("Chair"), FTransform::Identity, Id);

	FHTUIRemovedObjectState State;
	TestTrue(TEXT("Remove succeeded"), Setup.Objects->RemoveObject(Id, State));
	if (TestEqual(TEXT("Host was asked to remove once"), Setup.Host->RemovedIds.Num(), 1))
	{
		TestTrue(TEXT("For that id"), Setup.Host->RemovedIds[0] == Id);
	}

	TestTrue(TEXT("Restore succeeded"), Setup.Objects->RestoreObject(State).bValid);
	if (TestEqual(TEXT("Host was asked to restore once"), Setup.Host->RestoredStates.Num(), 1))
	{
		TestTrue(TEXT("With the same id"), Setup.Host->RestoredStates[0].ObjectId == Id);
	}

	FHTUIRemovedObjectState Ignored;
	TestFalse(TEXT("An invalid id is refused"), Setup.Objects->RemoveObject(FHTUIObjectId(), Ignored));
	TestEqual(TEXT("Without asking the host"), Setup.Host->RemovedIds.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHTUIObjectsHostRegistrationTest, "HTUI.Objects.OneHostAtATime", Flags)
bool FHTUIObjectsHostRegistrationTest::RunTest(const FString& Parameters)
{
	FHTUITestWorld World;
	UHTUIObjectSubsystem* Objects = World.Get()->GetSubsystem<UHTUIObjectSubsystem>();

	// No host yet: everything fails politely instead of crashing.
	FHTUIObjectId Id;
	TestFalse(TEXT("No host, no check"), Objects->CheckPlacement(TEXT("Chair"), FTransform::Identity).bValid);
	TestFalse(TEXT("No host, no placement"), Objects->PlaceObject(TEXT("Chair"), FTransform::Identity, Id).bValid);

	UHTUIFakeObjectHost* First = NewObject<UHTUIFakeObjectHost>(World.Get());
	UHTUIFakeObjectHost* Second = NewObject<UHTUIFakeObjectHost>(World.Get());
	TestTrue(TEXT("First host registers"), Objects->SetHost(First));

	AddExpectedMessage(TEXT("already is"), ELogVerbosity::Warning);
	TestFalse(TEXT("Second host is refused"), Objects->SetHost(Second));

	Objects->ClearHost(First);
	TestFalse(TEXT("Cleared"), Objects->HasHost());
	TestTrue(TEXT("Now the second one can register"), Objects->SetHost(Second));
	return true;
}

#endif
