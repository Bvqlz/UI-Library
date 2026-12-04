#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EventChannelTestTypes.h"
#include "HTUIEventChannel.h"   
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "NativeGameplayTags.h"
#include "GameFramework/Actor.h"

// This is a mock tag outside HTUI.Event which is used to reach the namespace error path.
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_HTUIEventChannelTest_Outside, "HTUITest.OutsideNamespace");

namespace HTUIEventChannelTests
{
	FGameplayTag RequestTag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), false);
	}

	template <typename TMessage>
	struct TRecorder
	{
		int32 Calls = 0;
		TMessage Last;
		FHTUIListenerHandle Handle;
	};

	struct FCaptureOutput : public FOutputDevice
	{
		FString Text;
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type, const FName&) override
		{
			Text += V;
			Text += TEXT("\n");
		}
	};
}

BEGIN_DEFINE_SPEC(FHTUIEventChannelSpec, "HTUI.Core.EventChannel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UGameInstance* GameInstance = nullptr;
UWorld* World = nullptr;
UHTUIEventChannel* Channel = nullptr;
FGameplayTag Placed, Removed, Selected, Deselected;

UWorld* CreateWorldFor(UGameInstance* InGameInstance)
{
	UWorld* NewWorld = UWorld::CreateWorld(EWorldType::Game, false);
	NewWorld->SetGameInstance(InGameInstance);
	return NewWorld;
}

FHTUITestObjectRemovedMessage MakeRemovedMessage(FName CatalogId = TEXT("Chair"))
{
	FHTUITestObjectRemovedMessage Message;
	Message.Header.SourceModule = TEXT("HTUIObjects");
	Message.ObjectId = FGuid::NewGuid();
	Message.CatalogId = CatalogId;
	return Message;
}

FHTUITestDeselectedMessage MakeDeselectedMessage()
{
	FHTUITestDeselectedMessage Message;
	Message.Header.SourceModule = TEXT("HTUIManipulation");
	Message.ObjectId = FGuid::NewGuid();
	Message.Reason = TEXT("ObjectRemoved");
	return Message;
}

template <typename TMessage>
TSharedRef<HTUIEventChannelTests::TRecorder<TMessage>> ListenAndRecord(
	FGameplayTag Tag, UHTUIEventChannel* OnChannel = nullptr, const UObject* Owner = nullptr)
{
	UHTUIEventChannel* Target = OnChannel ? OnChannel : Channel;
	TSharedRef<HTUIEventChannelTests::TRecorder<TMessage>> Recorder = MakeShared<HTUIEventChannelTests::TRecorder<TMessage>>();
	Recorder->Handle = Target->Listen<TMessage>(Tag,
		[Recorder](FGameplayTag, const TMessage& Message)
		{
			++Recorder->Calls;
			Recorder->Last = Message;
		},
		Owner);
	return Recorder;
}

/** Listens for Object.Removed on ListenTag and broadcasts OutMessage on BroadcastTag each time. */
template <typename TOut>
TSharedRef<int32> ListenAndRebroadcast(FGameplayTag ListenTag, FGameplayTag BroadcastTag, const TOut& OutMessage)
{
	TSharedRef<int32> Calls = MakeShared<int32>(0);
	UHTUIEventChannel* Target = Channel;
	Channel->Listen<FHTUITestObjectRemovedMessage>(ListenTag,
		[Calls, Target, BroadcastTag, OutMessage](FGameplayTag, const FHTUITestObjectRemovedMessage&)
		{
			++(*Calls);
			Target->Broadcast(BroadcastTag, OutMessage);
		});
	return Calls;
}

void ExpectError(const FString& Substring, int32 Occurrences = 1)
{
	AddExpectedMessage(Substring, ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, Occurrences, false);
}

void ExpectWarning(const FString& Substring, int32 Occurrences = 1)
{
	AddExpectedMessage(Substring, ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, Occurrences, false);
}

END_DEFINE_SPEC(FHTUIEventChannelSpec)

void FHTUIEventChannelSpec::Define()
{
	using namespace HTUIEventChannelTests;

	BeforeEach([this]()
		{
			GameInstance = NewObject<UGameInstance>(GEngine);
			GameInstance->AddToRoot();
			GameInstance->Init();   // creates game instance subsystems, including the router

			World = CreateWorldFor(GameInstance);
			Channel = World->GetSubsystem<UHTUIEventChannel>();

			Placed = RequestTag(TEXT("HTUI.Event.Object.Placed"));
			Removed = RequestTag(TEXT("HTUI.Event.Object.Removed"));
			Selected = RequestTag(TEXT("HTUI.Event.Manipulation.Selected"));
			Deselected = RequestTag(TEXT("HTUI.Event.Manipulation.Deselected"));
		});

	AfterEach([this]()
		{
			if (World)
			{
				World->DestroyWorld(false);
				World = nullptr;
			}
			if (GameInstance)
			{
				GameInstance->Shutdown();
				GameInstance->RemoveFromRoot();
				GameInstance = nullptr;
			}
			Channel = nullptr;
		});

	// The event channel wraps the backend
	Describe("Subsystem", [this]()
		{
			It("ExistsForGameWorld", [this]()
				{
					// GIVEN a game world from BeforeEach
					// WHEN the test asks for the event channel
					UHTUIEventChannel* Found = World->GetSubsystem<UHTUIEventChannel>();
					// THEN it gets a valid subsystem
					TestNotNull(TEXT("Event channel"), Found);
				});

			It("WorksWithoutBackendAccess", [this]()
				{
					// GIVEN only the event channel's public header is included in this file
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					// WHEN the test broadcasts
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN delivery works without any backend header
					TestEqual(TEXT("Calls"), Recorder->Calls, 1);
				});
		});

	// Events are Gameplay Tags under HTUI.Event
	Describe("Tags", [this]()
		{
			It("SharedTagsAreRegistered", [this]()
				{
					// GIVEN the core's tag list
					// WHEN the test requests two real tags
					// THEN both are valid
					TestTrue(TEXT("Object.Removed"), Removed.IsValid());
					TestTrue(TEXT("Manipulation.Deselected"), Deselected.IsValid());
				});

			It("RejectsTagOutsideNamespace", [this]()
				{
					// GIVEN a listener on a tag outside HTUI.Event (refused at listen and at broadcast)
					ExpectError(TEXT("is outside HTUI.Event"), 2);
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(TAG_HTUIEventChannelTest_Outside);
					// WHEN the test broadcasts on it
					Channel->Broadcast(TAG_HTUIEventChannelTest_Outside, MakeRemovedMessage());
					// THEN an error names the tag and the listener isn't called
					TestEqual(TEXT("Calls"), Recorder->Calls, 0);
				});

			It("RejectsEmptyTag", [this]()
				{
					// GIVEN the empty tag
					ExpectError(TEXT("invalid or unregistered tag"));
					// WHEN the test broadcasts on it
					Channel->Broadcast(FGameplayTag(), MakeRemovedMessage());
					// THEN an error is logged and nothing is recorded as broadcast
					TestEqual(TEXT("Recent events"), Channel->GetRecentEvents().Num(), 0);
				});

			It("RejectsListenOnEmptyTag", [this]()
				{
					// GIVEN the empty tag
					ExpectError(TEXT("invalid or unregistered tag"));
					// WHEN the test listens on it
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(FGameplayTag());
					// THEN an error is logged and the handle is invalid
					TestFalse(TEXT("Handle valid"), Recorder->Handle.IsValid());
				});

			It("RejectsRootTag", [this]()
				{
					// GIVEN a listener on the bare HTUI.Event root (refused at listen and at broadcast)
					const FGameplayTag Root = RequestTag(TEXT("HTUI.Event"));
					ExpectError(TEXT("must name a module and an action"), 2);
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Root);
					// WHEN the test broadcasts on the root itself
					Channel->Broadcast(Root, MakeRemovedMessage());
					// THEN an error explains why and the listener isn't called
					TestEqual(TEXT("Calls"), Recorder->Calls, 0);
				});

			It("UnregisteredNameIsRefused", [this]()
				{
					// GIVEN a name that follows the convention but isn't in the tag list
					const FGameplayTag Unregistered = RequestTag(TEXT("HTUI.Event.Object.Teleported"));
					ExpectError(TEXT("invalid or unregistered tag"));
					// WHEN the test broadcasts on the result
					Channel->Broadcast(Unregistered, MakeRemovedMessage());
					// THEN the tag is invalid and the broadcast is refused
					TestFalse(TEXT("Tag valid"), Unregistered.IsValid());
				});

			It("MalformedNameIsRefused", [this]()
				{
					// GIVEN a malformed name
					const FGameplayTag Malformed = RequestTag(TEXT("HTUI..Event Object"));
					ExpectError(TEXT("invalid or unregistered tag"));
					// WHEN the test broadcasts on the result
					Channel->Broadcast(Malformed, MakeRemovedMessage());
					// THEN the tag is invalid and the broadcast is refused
					TestFalse(TEXT("Tag valid"), Malformed.IsValid());
				});
		});

	// One typed payload with the shared header
	Describe("Payload", [this]()
		{
			It("FieldsArriveUnchanged", [this]()
				{
					// GIVEN a listener for the Object.Removed stand-in
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					const FHTUITestObjectRemovedMessage Sent = MakeRemovedMessage(TEXT("Table"));
					// WHEN the test broadcasts one with a set object ID and catalog ID
					Channel->Broadcast(Removed, Sent);
					// THEN the listener receives the same values
					TestEqual(TEXT("ObjectId"), Recorder->Last.ObjectId, Sent.ObjectId);
					TestEqual(TEXT("CatalogId"), Recorder->Last.CatalogId, Sent.CatalogId);
				});

			It("HeaderArrivesUnchanged", [this]()
				{
					// GIVEN a message whose header has a source module, hand and request ID
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					FHTUITestObjectRemovedMessage Sent = MakeRemovedMessage();
					Sent.Header.Hand = EHTUIHand::Left;
					Sent.Header.RequestId = FGuid::NewGuid();
					// WHEN it's broadcast
					Channel->Broadcast(Removed, Sent);
					// THEN the listener receives the same three values
					TestEqual(TEXT("SourceModule"), Recorder->Last.Header.SourceModule, Sent.Header.SourceModule);
					TestTrue(TEXT("Hand"), Recorder->Last.Header.Hand == EHTUIHand::Left);
					TestEqual(TEXT("RequestId"), Recorder->Last.Header.RequestId, Sent.Header.RequestId);
				});

			It("TimeIsStampedOnBroadcast", [this]()
				{
					// GIVEN a message with a stale time
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					FHTUITestObjectRemovedMessage Sent = MakeRemovedMessage();
					Sent.Header.Time = -1.0;
					// WHEN it's broadcast
					Channel->Broadcast(Removed, Sent);
					// THEN the listener receives the world time at the moment of the broadcast
					TestEqual(TEXT("Time"), Recorder->Last.Header.Time, static_cast<double>(World->GetTimeSeconds()));
				});

			It("MissingSourceModuleWarns", [this]()
				{
					// GIVEN a message with no source module
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					FHTUITestObjectRemovedMessage Sent = MakeRemovedMessage();
					Sent.Header.SourceModule = NAME_None;
					ExpectWarning(TEXT("has no source module"));
					// WHEN it's broadcast
					Channel->Broadcast(Removed, Sent);
					// THEN a warning names the tag and the listener still receives it
					TestEqual(TEXT("Calls"), Recorder->Calls, 1);
				});
		});

	// Broadcast, listen and stop listening
	Describe("Listen", [this]()
		{
			It("ReceivesInSameFrame", [this]()
				{
					// GIVEN a listener on Object.Removed
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					// WHEN the test broadcasts Object.Removed
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the listener has already been called when Broadcast returns
					TestEqual(TEXT("Calls"), Recorder->Calls, 1);
				});

			It("OnlyMatchingTag", [this]()
				{
					// GIVEN a listener on Object.Removed
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					// WHEN the test broadcasts on Object.Placed
					Channel->Broadcast(Placed, MakeRemovedMessage());
					// THEN the listener isn't called
					TestEqual(TEXT("Calls"), Recorder->Calls, 0);
				});

			It("OnlyExactTag", [this]()
				{
					// GIVEN a listener on the parent tag HTUI.Event.Object
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(RequestTag(TEXT("HTUI.Event.Object")));
					// WHEN the test broadcasts on its child Object.Removed
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the listener isn't called
					TestEqual(TEXT("Calls"), Recorder->Calls, 0);
				});

			It("AllListenersReceiveOnce", [this]()
				{
					// GIVEN three listeners on Object.Removed
					auto A = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					auto B = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					auto C = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					// WHEN the test broadcasts once
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN each is called exactly once
					TestEqual(TEXT("A"), A->Calls, 1);
					TestEqual(TEXT("B"), B->Calls, 1);
					TestEqual(TEXT("C"), C->Calls, 1);
				});

			It("DestroyedOwnerIsRemoved", [this]()
				{
					// GIVEN a listener bound to an object that's then destroyed
					AActor* Owner = World->SpawnActor<AActor>();
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed, nullptr, Owner);
					Owner->Destroy();
					// WHEN the test broadcasts
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the callback isn't run and the listener is removed
					TestEqual(TEXT("Calls"), Recorder->Calls, 0);
					TestEqual(TEXT("Listeners"), Channel->GetListenerCount(Removed), 0);
				});

			It("ChangesDuringBroadcastAreSafe", [this]()
				{
					// GIVEN a listener that removes a second listener and adds a third while handling
					auto Second = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					TSharedRef<int32> ThirdCalls = MakeShared<int32>(0);
					TSharedRef<bool> bChanged = MakeShared<bool>(false);
					UHTUIEventChannel* Target = Channel;
					Channel->Listen<FHTUITestObjectRemovedMessage>(Removed,
						[Target, Second, ThirdCalls, bChanged](FGameplayTag Tag, const FHTUITestObjectRemovedMessage&)
						{
							if (!*bChanged)
							{
								*bChanged = true;
								Target->Unlisten(Second->Handle);
								Target->Listen<FHTUITestObjectRemovedMessage>(Tag,
									[ThirdCalls](FGameplayTag, const FHTUITestObjectRemovedMessage&) { ++(*ThirdCalls); });
							}
						});
					// WHEN the test broadcasts twice
					Channel->Broadcast(Removed, MakeRemovedMessage());
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the changes apply from the second broadcast
					TestEqual(TEXT("Second listener calls"), Second->Calls, 1);
					TestEqual(TEXT("Third listener calls"), *ThirdCalls, 1);
				});

			It("WorldsAreIsolated", [this]()
				{
					// GIVEN listeners on Object.Removed in two worlds sharing one game instance
					UWorld* OtherWorld = CreateWorldFor(GameInstance);
					UHTUIEventChannel* OtherChannel = OtherWorld->GetSubsystem<UHTUIEventChannel>();
					auto Ours = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					auto Theirs = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed, OtherChannel);
					// WHEN the test broadcasts in the first world
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN only the first world's listener is called
					TestEqual(TEXT("This world"), Ours->Calls, 1);
					TestEqual(TEXT("Other world"), Theirs->Calls, 0);
					OtherWorld->DestroyWorld(false);
				});
		});

	Describe("Unlisten", [this]()
		{
			It("StopsDelivery", [this]()
				{
					// GIVEN two listeners on Object.Removed and one is removed
					auto Kept = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					auto Dropped = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					Channel->Unlisten(Dropped->Handle);
					// WHEN the test broadcasts
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN only the remaining one is called
					TestEqual(TEXT("Kept"), Kept->Calls, 1);
					TestEqual(TEXT("Dropped"), Dropped->Calls, 0);
				});

			It("RemovedHandleIsSafe", [this]()
				{
					// GIVEN a handle that was already removed
					auto Recorder = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					Channel->Unlisten(Recorder->Handle);
					ExpectWarning(TEXT("unknown listener handle"));
					// WHEN the test removes it again
					Channel->Unlisten(Recorder->Handle);
					// THEN nothing crashes and a warning is logged
					TestEqual(TEXT("Listeners"), Channel->GetListenerCount(Removed), 0);
				});

			It("NeverValidHandleIsSafe", [this]()
				{
					// GIVEN a default handle that never came from a listen call
					ExpectWarning(TEXT("unknown listener handle"));
					// WHEN the test removes it
					Channel->Unlisten(FHTUIListenerHandle());
					// THEN nothing crashes and a warning is logged
					TestTrue(TEXT("Still running"), true);
				});
		});

	// Payload type mismatch
	Describe("Mismatch", [this]()
		{
			It("LogsTagAndBothTypes", [this]()
				{
					// GIVEN a listener for the Deselected stand-in on Object.Removed
					ListenAndRecord<FHTUITestDeselectedMessage>(Removed);
					ExpectError(TEXT("payload type mismatch on HTUI.Event.Object.Removed (broadcast HTUITestObjectRemovedMessage, listener expects HTUITestDeselectedMessage)"));
					// WHEN the test broadcasts the Object.Removed stand-in on Object.Removed
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN an error names the tag and both struct types
					TestTrue(TEXT("Expected error checked by the framework"), true);
				});

			It("WrongListenerNotCalled", [this]()
				{
					// GIVEN a listener for the Deselected stand-in on Object.Removed
					auto Wrong = ListenAndRecord<FHTUITestDeselectedMessage>(Removed);
					ExpectError(TEXT("payload type mismatch"));
					// WHEN the test broadcasts the Object.Removed stand-in on Object.Removed
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN that listener isn't called
					TestEqual(TEXT("Calls"), Wrong->Calls, 0);
				});

			It("CorrectListenersStillReceive", [this]()
				{
					// GIVEN one matching and one mismatched listener on Object.Removed
					auto Right = ListenAndRecord<FHTUITestObjectRemovedMessage>(Removed);
					ListenAndRecord<FHTUITestDeselectedMessage>(Removed);
					ExpectError(TEXT("payload type mismatch"));
					// WHEN the test broadcasts the Object.Removed stand-in
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the matching listener still receives it
					TestEqual(TEXT("Calls"), Right->Calls, 1);
				});
		});

	// Broadcasting from a listener, with a depth limit
	Describe("Depth", [this]()
		{
			It("NestedBroadcastDelivers", [this]()
				{
					// GIVEN a listener on Object.Removed that broadcasts Deselected, and a listener on Deselected
					ListenAndRebroadcast(Removed, Deselected, MakeDeselectedMessage());
					auto DeselectedRecorder = ListenAndRecord<FHTUITestDeselectedMessage>(Deselected);
					// WHEN the test broadcasts Object.Removed
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the Deselected listener is called before the original broadcast returns
					TestEqual(TEXT("Deselected calls"), DeselectedRecorder->Calls, 1);
				});

			It("LoopStopsAtLimit", [this]()
				{
					// GIVEN a listener on Object.Removed that broadcasts Object.Removed again
					TSharedRef<int32> Calls = ListenAndRebroadcast(Removed, Removed, MakeRemovedMessage());
					ExpectError(TEXT("broadcast depth limit"));
					// WHEN the test broadcasts once
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the listener runs exactly as many times as the limit and an error is logged
					TestEqual(TEXT("Calls"), *Calls, UHTUIEventChannel::MaxBroadcastDepth);
				});

			It("ResetsAfterLoop", [this]()
				{
					// GIVEN the same looping listener
					TSharedRef<int32> Calls = ListenAndRebroadcast(Removed, Removed, MakeRemovedMessage());
					ExpectError(TEXT("broadcast depth limit"), 2);
					// WHEN the test broadcasts, lets the loop stop, and broadcasts again
					Channel->Broadcast(Removed, MakeRemovedMessage());
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// THEN the second broadcast runs the full limit again, so the depth restarted at zero
					TestEqual(TEXT("Calls"), *Calls, 2 * UHTUIEventChannel::MaxBroadcastDepth);
				});
		});

	// Console command for recent events
	Describe("Debug", [this]()
		{
			It("CommandIsRegistered", [this]()
				{
					// GIVEN the core module is loaded
					// WHEN the test looks up the command by name
					IConsoleObject* Command = IConsoleManager::Get().FindConsoleObject(TEXT("HTUI.Events.Recent"));
					// THEN it exists
					TestNotNull(TEXT("HTUI.Events.Recent"), Command);
				});

			It("RecordsTagAndPayload", [this]()
				{
					// GIVEN one broadcast on Object.Removed
					Channel->Broadcast(Removed, MakeRemovedMessage(TEXT("Lamp")));
					// WHEN the test reads the recent events
					const TArray<FHTUIRecentEvent> Events = Channel->GetRecentEvents();
					// THEN the newest entry has the tag and the payload's values as text
					if (TestEqual(TEXT("Count"), Events.Num(), 1))
					{
						TestEqual(TEXT("Tag"), Events.Last().Channel, Removed);
						TestTrue(TEXT("Payload text"), Events.Last().PayloadText.Contains(TEXT("Lamp")));
					}
				});

			It("KeepsOnlyMostRecent", [this]()
				{
					// GIVEN more broadcasts than the log holds
					const int32 Total = UHTUIEventChannel::MaxRecentEvents + 5;
					for (int32 Index = 0; Index < Total; ++Index)
					{
						Channel->Broadcast(Removed, MakeRemovedMessage(FName(*FString::Printf(TEXT("Item%03d"), Index))));
					}
					// WHEN the test reads the recent events
					const TArray<FHTUIRecentEvent> Events = Channel->GetRecentEvents();
					// THEN it holds exactly the limit, the oldest are dropped, and the newest is last
					if (TestEqual(TEXT("Count"), Events.Num(), UHTUIEventChannel::MaxRecentEvents))
					{
						TestTrue(TEXT("Oldest kept"), Events[0].PayloadText.Contains(TEXT("Item005")));
						TestTrue(TEXT("Newest last"), Events.Last().PayloadText.Contains(FString::Printf(TEXT("Item%03d"), Total - 1)));
					}
				});

			It("CommandPrintsEvents", [this]()
				{
					// GIVEN broadcasts on Object.Placed and Object.Removed
					Channel->Broadcast(Placed, MakeRemovedMessage());
					Channel->Broadcast(Removed, MakeRemovedMessage());
					// WHEN the test runs the command with a captured output
					FCaptureOutput Output;
					IConsoleManager::Get().ProcessUserConsoleInput(TEXT("HTUI.Events.Recent"), Output, World);
					// THEN the output contains both tags
					TestTrue(TEXT("Placed"), Output.Text.Contains(Placed.ToString()));
					TestTrue(TEXT("Removed"), Output.Text.Contains(Removed.ToString()));
				});
		});
}

#endif // WITH_DEV_AUTOMATION_TESTS