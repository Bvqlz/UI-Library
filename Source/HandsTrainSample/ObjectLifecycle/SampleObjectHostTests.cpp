// Tests for the sample app's host, run through the real HTUIObjects subsystem,
// the same way the module will use it in the headset.

#include "SampleObject.h"
#include "SampleObjectHost.h"
#include "HTUIObjectSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SampleObjectHostTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** An empty world with the sample host in it (6 m x 6 m room centred on the origin). */
	struct FSetup
	{
		UWorld* World = nullptr;
		ASampleObjectHost* Host = nullptr;
		UHTUIObjectSubsystem* Objects = nullptr;

		FSetup()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// A bare test world has no game mode, which is what normally says "play has started".
			World->GetWorldSettings()->NotifyBeginPlay();

			// The world is already playing, so the host's BeginPlay runs now and it registers itself.
			Host = World->SpawnActor<ASampleObjectHost>();
			Objects = World->GetSubsystem<UHTUIObjectSubsystem>();
		}

		~FSetup()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		int32 CountSampleObjects() const
		{
			int32 Count = 0;
			for (TActorIterator<ASampleObject> It(World); It; ++It)
			{
				if (IsValid(*It))
				{
					++Count;
				}
			}
			return Count;
		}

		FHTUIObjectId Place(FName CatalogId, const FVector& Location)
		{
			FHTUIObjectId Id;
			Objects->PlaceObject(CatalogId, FTransform(Location), Id);
			return Id;
		}
	};

	FHTUIPlacementCheck Check(const FSetup& Setup, FName CatalogId, const FVector& Location)
	{
		return Setup.Objects->CheckPlacement(CatalogId, FTransform(Location));
	}
}

using namespace SampleObjectHostTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostCatalogTest, "Sample.ObjectHost.OffersThreeEntries", Flags)
bool FSampleHostCatalogTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	TestTrue(TEXT("Host registered itself on BeginPlay"), Setup.Objects->HasHost());

	const TArray<FHTUICatalogEntry>& Catalog = Setup.Objects->GetCatalog();
	TestEqual(TEXT("Three entries reach the module"), Catalog.Num(), 3);

	TSet<FName> Ids;
	for (const FHTUICatalogEntry& Entry : Catalog)
	{
		const FString Name = Entry.CatalogId.ToString();
		TestFalse(Name + TEXT(" has an id"), Entry.CatalogId.IsNone());
		TestFalse(Name + TEXT(" has a display name"), Entry.DisplayName.IsEmpty());
		UClass* Class = Entry.ActorClass.LoadSynchronous();
		TestTrue(Name + TEXT(" has a sample object class"), Class && Class->IsChildOf(ASampleObject::StaticClass()));
		// The thumbnail field exists on every entry; the sample just doesn't fill it in yet.
		TestTrue(Name + TEXT(" has no thumbnail yet"), Entry.Thumbnail.IsNull());
		Ids.Add(Entry.CatalogId);
	}
	TestEqual(TEXT("Ids are unique"), Ids.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostValidTest, "Sample.ObjectHost.AcceptsClearSpotInRoom", Flags)
bool FSampleHostValidTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	TestTrue(TEXT("Cart in the middle of an empty room"), Check(Setup, TEXT("Cart"), FVector::ZeroVector).bValid);
	// Table half-extents are 40 x 80; this footprint ends exactly on the wall.
	TestTrue(TEXT("Table right against the wall"), Check(Setup, TEXT("Table"), FVector(260.0, 220.0, 0.0)).bValid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostOutsideTest, "Sample.ObjectHost.RejectsOutsideRoom", Flags)
bool FSampleHostOutsideTest::RunTest(const FString& Parameters)
{
	FSetup Setup;

	const FHTUIPlacementCheck Partly = Check(Setup, TEXT("Cart"), FVector(290.0, 0.0, 0.0));
	TestFalse(TEXT("Cart poking through the wall"), Partly.bValid);
	TestTrue(TEXT("Reason says outside"), Partly.Reason.ToString().Contains(TEXT("Outside")));

	TestFalse(TEXT("Cart far outside"), Check(Setup, TEXT("Cart"), FVector(1000.0, 1000.0, 0.0)).bValid);

	FHTUIObjectId Id;
	TestFalse(TEXT("Placing outside fails too"), Setup.Objects->PlaceObject(TEXT("Cart"), FTransform(FVector(290.0, 0.0, 0.0)), Id).bValid);
	TestEqual(TEXT("Nothing was spawned"), Setup.CountSampleObjects(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostOverlapTest, "Sample.ObjectHost.RejectsOverlap", Flags)
bool FSampleHostOverlapTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	TestTrue(TEXT("Table placed"), Setup.Place(TEXT("Table"), FVector::ZeroVector).IsValid());

	const FHTUIPlacementCheck OnTop = Check(Setup, TEXT("Stool"), FVector(10.0, 10.0, 0.0));
	TestFalse(TEXT("Stool on the table's spot"), OnTop.bValid);
	TestEqual(TEXT("Reason names the table"), OnTop.Reason.ToString(), FString(TEXT("Overlaps the Side table.")));

	// Table half-depth 40 + stool half-depth 22.5 = 62.5: edges touch but don't overlap.
	TestTrue(TEXT("Stool touching the table's edge"), Check(Setup, TEXT("Stool"), FVector(62.5, 0.0, 0.0)).bValid);
	TestFalse(TEXT("Stool 1 cm closer"), Check(Setup, TEXT("Stool"), FVector(61.5, 0.0, 0.0)).bValid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostTwoObjectsTest, "Sample.ObjectHost.SameEntryTwiceGivesTwoObjects", Flags)
bool FSampleHostTwoObjectsTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	const FHTUIObjectId First = Setup.Place(TEXT("Cart"), FVector(-150.0, 0.0, 0.0));
	const FHTUIObjectId Second = Setup.Place(TEXT("Cart"), FVector(150.0, 0.0, 0.0));

	TestTrue(TEXT("Both placed"), First.IsValid() && Second.IsValid());
	TestTrue(TEXT("Different ids"), First != Second);
	TestEqual(TEXT("Two carts in the world"), Setup.CountSampleObjects(), 2);

	ASampleObject* A = Setup.Host->FindObject(First);
	ASampleObject* B = Setup.Host->FindObject(Second);
	TestTrue(TEXT("Each id has its own actor"), A && B && A != B);
	TestTrue(TEXT("Actors know their ids"), A && B && A->ObjectId == First && B->ObjectId == Second);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostNoSideEffectsTest, "Sample.ObjectHost.CheckHasNoSideEffects", Flags)
bool FSampleHostNoSideEffectsTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	Setup.Place(TEXT("Table"), FVector::ZeroVector);
	const int32 ObjectsBefore = Setup.Host->GetObjectCount();
	const int32 ActorsBefore = Setup.CountSampleObjects();

	// Valid, overlapping and outside spots alike.
	for (int32 i = 0; i < 20; ++i)
	{
		Check(Setup, TEXT("Stool"), FVector(i * 20.0 - 200.0, i * 5.0, 0.0));
	}

	TestEqual(TEXT("Host's own list is unchanged"), Setup.Host->GetObjectCount(), ObjectsBefore);
	TestEqual(TEXT("World is unchanged"), Setup.CountSampleObjects(), ActorsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSampleHostRemoveRestoreTest, "Sample.ObjectHost.RemoveAndRestore", Flags)
bool FSampleHostRemoveRestoreTest::RunTest(const FString& Parameters)
{
	FSetup Setup;
	const FVector Spot(100.0, -50.0, 0.0);
	const FHTUIObjectId Id = Setup.Place(TEXT("Table"), Spot);

	FHTUIRemovedObjectState State;
	TestTrue(TEXT("Removed"), Setup.Objects->RemoveObject(Id, State));
	TestEqual(TEXT("Gone from the world"), Setup.CountSampleObjects(), 0);
	TestNull(TEXT("Host forgot it"), Setup.Host->FindObject(Id));

	TestTrue(TEXT("Restored"), Setup.Objects->RestoreObject(State).bValid);
	ASampleObject* Back = Setup.Host->FindObject(Id);
	TestNotNull(TEXT("Back under the same id"), Back);
	TestTrue(TEXT("In the same place"), Back && Back->GetActorLocation().Equals(Spot));

	// Remove it again, put a stool on its spot, and restoring is refused.
	Setup.Objects->RemoveObject(Id, State);
	Setup.Place(TEXT("Stool"), Spot);
	const FHTUIPlacementCheck Blocked = Setup.Objects->RestoreObject(State);
	TestFalse(TEXT("Restore refused when the spot is taken"), Blocked.bValid);
	TestTrue(TEXT("Reason names the stool"), Blocked.Reason.ToString().Contains(TEXT("Stool")));
	return true;
}

#endif
