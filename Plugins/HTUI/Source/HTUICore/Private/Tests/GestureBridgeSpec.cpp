#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GameFramework/Actor.h"
#include <type_traits>
#include "GestureBridgeTestTypes.h"
#include "HTUICoreTestWorld.h"
#include "HTUIGestureBridge.h"
#include "HTUIGestureNames.h"
#include "HTUIHandResolver.h"
#include "Sources/HTUIIsdkPointerSource.h"

namespace HTUIGestureBridgeTests
{
	/** Every gesture the bridge reported, in order. */
	struct FRecorder
	{
		TArray<FHTUIGestureSignal> Signals;

		int32 Count(EHTUIGestureOutcome Outcome) const
		{
			return Signals.FilterByPredicate([Outcome](const FHTUIGestureSignal& S) { return S.Outcome == Outcome; }).Num();
		}
	};

	FHTUIGestureKey Key(int32 Id) { return FHTUIGestureKey(FObjectKey(), Id); }
}

BEGIN_DEFINE_SPEC(FHTUIGestureBridgeSpec, "HTUI.Core.GestureBridge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FHTUICoreTestWorld> TestWorld;
UWorld* World = nullptr;
UHTUIGestureBridge* Bridge = nullptr;
UHTUIIsdkPointerSource* Pointer = nullptr;
TSharedPtr<HTUIGestureBridgeTests::FRecorder> Recorder;

void Record()
{
	Recorder = MakeShared<HTUIGestureBridgeTests::FRecorder>();
	TSharedPtr<HTUIGestureBridgeTests::FRecorder> Target = Recorder;
	Bridge->OnGesture().AddLambda([Target](const FHTUIGestureSignal& Signal) { Target->Signals.Add(Signal); });
}

/** An actor with a component that names a gesture, and an actor standing in for a hand rig. */
template <typename TComponent>
TComponent* AddComponent(AActor* Actor, FName Name, USceneComponent* AttachTo = nullptr)
{
	TComponent* Component = NewObject<TComponent>(Actor, Name);
	if constexpr (std::is_base_of_v<USceneComponent, TComponent>)
	{
		if (AttachTo)
		{
			Component->SetupAttachment(AttachTo);
		}
		else if (!Actor->GetRootComponent())
		{
			Actor->SetRootComponent(Component);
		}
	}
	Component->RegisterComponent();
	return Component;
}

USceneComponent* MakeInteractor(EHTUIHand Hand)
{
	AActor* Rig = World->SpawnActor<AActor>();
	UHTUITestMotionSourceComponent* Controller = AddComponent<UHTUITestMotionSourceComponent>(Rig, TEXT("MotionController"));
	Controller->MotionSource = Hand == EHTUIHand::Left ? FName(TEXT("Left")) : FName(TEXT("Right"));
	return AddComponent<USceneComponent>(Rig, TEXT("PinchInteractor"), Controller);
}

void ExpectSignal(int32 Index, FName Gesture, EHTUIGestureOutcome Outcome, EHTUIHand Hand)
{
	if (!TestTrue(*FString::Printf(TEXT("Signal %d was reported"), Index), Recorder->Signals.IsValidIndex(Index)))
	{
		return;
	}
	const FHTUIGestureSignal& Signal = Recorder->Signals[Index];
	TestEqual(*FString::Printf(TEXT("Signal %d gesture"), Index), Signal.Gesture, Gesture);
	TestTrue(*FString::Printf(TEXT("Signal %d outcome is %s"), Index, *UEnum::GetDisplayValueAsText(Outcome).ToString()), Signal.Outcome == Outcome);
	TestTrue(*FString::Printf(TEXT("Signal %d hand is %s"), Index, *UEnum::GetDisplayValueAsText(Hand).ToString()), Signal.Hand == Hand);
}

END_DEFINE_SPEC(FHTUIGestureBridgeSpec)

void FHTUIGestureBridgeSpec::Define()
{
	using namespace HTUIGestureBridgeTests;

	BeforeEach([this]()
		{
			TestWorld = MakeUnique<FHTUICoreTestWorld>();
			World = TestWorld->Get();
			Bridge = World->GetSubsystem<UHTUIGestureBridge>();
			Pointer = Bridge ? Bridge->FindSource<UHTUIIsdkPointerSource>() : nullptr;
			if (Bridge)
			{
				Record();
			}
		});

	AfterEach([this]()
		{
			Recorder.Reset();
			Pointer = nullptr;
			Bridge = nullptr;
			World = nullptr;
			TestWorld.Reset();
		});

	// SDK pointer events -> gesture outcomes, the rule on its own
	Describe("Translation", [this]()
		{
			It("SelectUnselectCancelBecomeStartedCompletedCancelled", [this]()
				{
					// GIVEN the three pointer events that make a gesture
					// WHEN each is translated
					// THEN select starts, unselect completes and cancel cancels
					TestTrue(TEXT("Select"), HTUIPointerGestures::OutcomeFor(EHTUIPointerPhase::Select) == EHTUIGestureOutcome::Started);
					TestTrue(TEXT("Unselect"), HTUIPointerGestures::OutcomeFor(EHTUIPointerPhase::Unselect) == EHTUIGestureOutcome::Completed);
					TestTrue(TEXT("Cancel"), HTUIPointerGestures::OutcomeFor(EHTUIPointerPhase::Cancel) == EHTUIGestureOutcome::Cancelled);
				});

			It("HoverUnhoverAndMoveProduceNoGesture", [this]()
				{
					// GIVEN the pointer events that aren't gestures
					// WHEN each is translated
					// THEN none produces an outcome
					TestFalse(TEXT("Hover"), HTUIPointerGestures::OutcomeFor(EHTUIPointerPhase::Hover).IsSet());
					TestFalse(TEXT("Unhover"), HTUIPointerGestures::OutcomeFor(EHTUIPointerPhase::Unhover).IsSet());
					TestFalse(TEXT("Move"), HTUIPointerGestures::OutcomeFor(EHTUIPointerPhase::Move).IsSet());
				});

			It("SdkEventTypesMapToPhases", [this]()
				{
					// GIVEN each Interaction SDK pointer event type
					// WHEN the pointer source reads it
					// THEN it gets the matching phase
					TestTrue(TEXT("Hover"), UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType::Hover) == EHTUIPointerPhase::Hover);
					TestTrue(TEXT("Unhover"), UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType::Unhover) == EHTUIPointerPhase::Unhover);
					TestTrue(TEXT("Select"), UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType::Select) == EHTUIPointerPhase::Select);
					TestTrue(TEXT("Unselect"), UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType::Unselect) == EHTUIPointerPhase::Unselect);
					TestTrue(TEXT("Cancel"), UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType::Cancel) == EHTUIPointerPhase::Cancel);
					TestTrue(TEXT("Move"), UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType::Move) == EHTUIPointerPhase::Move);
				});
		});

	// The started -> completed | cancelled rule every source shares
	Describe("Lifecycle", [this]()
		{
			It("CompletesAfterStart", [this]()
				{
					// GIVEN a started gesture
					FHTUIGestureLifecycle Lifecycle;
					Lifecycle.Start(Key(1), TEXT("Pinch"), EHTUIHand::Right);
					// WHEN it completes
					const TOptional<FHTUIGestureSignal> Done = Lifecycle.Complete(Key(1));
					// THEN a completed signal with the started name and hand is returned and nothing stays open
					TestTrue(TEXT("Completed returned"), Done.IsSet());
					if (Done.IsSet())
					{
						TestEqual(TEXT("Gesture"), Done->Gesture, FName(TEXT("Pinch")));
						TestTrue(TEXT("Outcome"), Done->Outcome == EHTUIGestureOutcome::Completed);
						TestTrue(TEXT("Hand"), Done->Hand == EHTUIHand::Right);
					}
					TestEqual(TEXT("Open"), Lifecycle.NumOpen(), 0);
				});

			It("CancelledGestureNeverCompletes", [this]()
				{
					// GIVEN a gesture that started and was cancelled
					FHTUIGestureLifecycle Lifecycle;
					Lifecycle.Start(Key(1), TEXT("Pinch"), EHTUIHand::Left);
					const TOptional<FHTUIGestureSignal> Cancelled = Lifecycle.Cancel(Key(1));
					// WHEN a completion arrives for it afterwards
					const TOptional<FHTUIGestureSignal> Late = Lifecycle.Complete(Key(1));
					// THEN the cancel is returned and the late completion is not
					TestTrue(TEXT("Cancel returned"), Cancelled.IsSet() && Cancelled->Outcome == EHTUIGestureOutcome::Cancelled);
					TestFalse(TEXT("Late completion returned"), Late.IsSet());
				});

			It("CompleteOrCancelWithoutStartIsIgnored", [this]()
				{
					// GIVEN no started gesture
					FHTUIGestureLifecycle Lifecycle;
					// WHEN it's completed or cancelled
					// THEN nothing is returned
					TestFalse(TEXT("Complete"), Lifecycle.Complete(Key(1)).IsSet());
					TestFalse(TEXT("Cancel"), Lifecycle.Cancel(Key(1)).IsSet());
				});

			It("SecondStartIsIgnored", [this]()
				{
					// GIVEN a started gesture
					FHTUIGestureLifecycle Lifecycle;
					Lifecycle.Start(Key(1), TEXT("Pinch"), EHTUIHand::Left);
					// WHEN the same gesture starts again
					// THEN nothing is returned and it completes once
					TestFalse(TEXT("Second start"), Lifecycle.Start(Key(1), TEXT("Pinch"), EHTUIHand::Left).IsSet());
					TestTrue(TEXT("First complete"), Lifecycle.Complete(Key(1)).IsSet());
					TestFalse(TEXT("Second complete"), Lifecycle.Complete(Key(1)).IsSet());
				});

			It("KeysAreIndependent", [this]()
				{
					// GIVEN two gestures in progress
					FHTUIGestureLifecycle Lifecycle;
					Lifecycle.Start(Key(1), TEXT("Pinch"), EHTUIHand::Left);
					Lifecycle.Start(Key(2), TEXT("Pinch"), EHTUIHand::Right);
					// WHEN one is cancelled
					Lifecycle.Cancel(Key(1));
					// THEN the other can still complete
					const TOptional<FHTUIGestureSignal> Other = Lifecycle.Complete(Key(2));
					TestTrue(TEXT("Other completed"), Other.IsSet() && Other->Hand == EHTUIHand::Right);
				});

			It("CancelAllCancelsEveryOpenGesture", [this]()
				{
					// GIVEN two gestures in progress
					FHTUIGestureLifecycle Lifecycle;
					Lifecycle.Start(Key(1), TEXT("Pinch"), EHTUIHand::Left);
					Lifecycle.Start(Key(2), TEXT("Fist"), EHTUIHand::Right);
					// WHEN everything is cancelled
					const TArray<FHTUIGestureSignal> Cancelled = Lifecycle.CancelAll();
					// THEN both come back cancelled, and neither can complete afterwards
					TestEqual(TEXT("Cancelled"), Cancelled.Num(), 2);
					for (const FHTUIGestureSignal& Signal : Cancelled)
					{
						TestTrue(TEXT("Outcome"), Signal.Outcome == EHTUIGestureOutcome::Cancelled);
					}
					TestFalse(TEXT("Complete 1"), Lifecycle.Complete(Key(1)).IsSet());
					TestFalse(TEXT("Complete 2"), Lifecycle.Complete(Key(2)).IsSet());
				});
		});

	// The single point gestures go through, and pluggable sources
	Describe("Bridge", [this]()
		{
			It("ExistsForGameWorld", [this]()
				{
					// GIVEN a game world
					// THEN it has a gesture bridge
					TestNotNull(TEXT("Bridge"), Bridge);
				});

			It("PointerSourceIsPluggedInByDefault", [this]()
				{
					// GIVEN a game world that has begun play
					// THEN the SDK pointer source is plugged in and active
					TestNotNull(TEXT("Pointer source"), Pointer);
					TestTrue(TEXT("Active"), Pointer && Pointer->IsActive());
				});

			It("ReportsNameOutcomeAndHand", [this]()
				{
					// GIVEN a source plugged in after play started
					UHTUITestGestureSource* Source = Cast<UHTUITestGestureSource>(Bridge->AddSource(UHTUITestGestureSource::StaticClass()));
					// WHEN it reports a gesture
					Source->Emit(TEXT("Pinch"), EHTUIGestureOutcome::Started, EHTUIHand::Left);
					// THEN OnGesture receives its name, outcome and hand
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 1);
					ExpectSignal(0, TEXT("Pinch"), EHTUIGestureOutcome::Started, EHTUIHand::Left);
				});

			It("AcceptsAnyGestureName", [this]()
				{
					// GIVEN a gesture name the core has never heard of
					UHTUITestGestureSource* Source = Cast<UHTUITestGestureSource>(Bridge->AddSource(UHTUITestGestureSource::StaticClass()));
					// WHEN a source reports it
					Source->Emit(TEXT("ThumbsUpHeld"), EHTUIGestureOutcome::Completed, EHTUIHand::Right);
					// THEN it's reported unchanged, with no core change
					ExpectSignal(0, TEXT("ThumbsUpHeld"), EHTUIGestureOutcome::Completed, EHTUIHand::Right);
				});

			It("DropsGestureWithNoName", [this]()
				{
					// GIVEN a gesture with no name
					UHTUITestGestureSource* Source = Cast<UHTUITestGestureSource>(Bridge->AddSource(UHTUITestGestureSource::StaticClass()));
					AddExpectedMessage(TEXT("gesture with no name"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1, false);
					// WHEN it's reported
					Source->Emit(NAME_None, EHTUIGestureOutcome::Started);
					// THEN an error is logged and nothing is delivered
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 0);
				});

			It("SourceAddedDuringPlayIsActivatedOnce", [this]()
				{
					// GIVEN a world that has begun play
					UHTUITestGestureSource* Source = NewObject<UHTUITestGestureSource>(Bridge);
					// WHEN a source is added twice
					Bridge->AddSource(Source);
					Bridge->AddSource(Source);
					// THEN it's activated once and listed once
					TestEqual(TEXT("Activations"), Source->Activations, 1);
					TestEqual(TEXT("Listed"), Bridge->GetSources().FilterByPredicate([Source](const UHTUIGestureSource* S) { return S == Source; }).Num(), 1);
				});

			It("RemovedSourceNoLongerReports", [this]()
				{
					// GIVEN a source that was plugged in and then removed
					UHTUITestGestureSource* Source = Cast<UHTUITestGestureSource>(Bridge->AddSource(UHTUITestGestureSource::StaticClass()));
					TestTrue(TEXT("Removed"), Bridge->RemoveSource(Source));
					// WHEN it reports
					Source->Emit(TEXT("Pinch"), EHTUIGestureOutcome::Started);
					// THEN it was deactivated and nothing is delivered
					TestEqual(TEXT("Deactivations"), Source->Deactivations, 1);
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 0);
				});

			It("AbstractSourceClassIsRefused", [this]()
				{
					// GIVEN the abstract base class
					AddExpectedMessage(TEXT("is not a gesture source class"), ELogVerbosity::Error, EAutomationExpectedMessageFlags::Contains, 1, false);
					// WHEN it's added
					// THEN nothing is created
					TestNull(TEXT("Source"), Bridge->AddSource(UHTUIGestureSource::StaticClass()));
				});
		});

	// SDK pointer events through the built-in pointer source
	Describe("PointerSource", [this]()
		{
			It("SelectThenUnselectIsStartedThenCompleted", [this]()
				{
					// GIVEN a ray-like interactable and a right-hand interactor
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Ray = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Ray"));
					USceneComponent* Hand = MakeInteractor(EHTUIHand::Right);
					const FHTUIGestureKey PointerKey(FObjectKey(Ray), 7);
					// WHEN the SDK reports hover, select, move, unselect and unhover
					Pointer->HandlePhase(EHTUIPointerPhase::Hover, PointerKey, Ray, Hand);
					Pointer->HandlePhase(EHTUIPointerPhase::Select, PointerKey, Ray, Hand);
					Pointer->HandlePhase(EHTUIPointerPhase::Move, PointerKey, Ray, Hand);
					Pointer->HandlePhase(EHTUIPointerPhase::Unselect, PointerKey, Ray, Hand);
					Pointer->HandlePhase(EHTUIPointerPhase::Unhover, PointerKey, Ray, Hand);
					// THEN exactly started and completed are reported, named from the interactable, on the right hand
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 2);
					ExpectSignal(0, TEXT("TestRay"), EHTUIGestureOutcome::Started, EHTUIHand::Right);
					ExpectSignal(1, TEXT("TestRay"), EHTUIGestureOutcome::Completed, EHTUIHand::Right);
				});

			It("CancelIsNeverReportedAsCompleted", [this]()
				{
					// GIVEN a selected interactable on the left hand
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Ray = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Ray"));
					USceneComponent* Hand = MakeInteractor(EHTUIHand::Left);
					const FHTUIGestureKey PointerKey(FObjectKey(Ray), 1);
					Pointer->HandlePhase(EHTUIPointerPhase::Select, PointerKey, Ray, Hand);
					// WHEN tracking is lost (cancel) and an unselect follows
					Pointer->HandlePhase(EHTUIPointerPhase::Cancel, PointerKey, Ray, Hand);
					Pointer->HandlePhase(EHTUIPointerPhase::Unselect, PointerKey, Ray, Hand);
					// THEN the gesture is started then cancelled, and never completed
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 2);
					ExpectSignal(1, TEXT("TestRay"), EHTUIGestureOutcome::Cancelled, EHTUIHand::Left);
					TestEqual(TEXT("Completed"), Recorder->Count(EHTUIGestureOutcome::Completed), 0);
				});

			It("HoverAndMoveAloneReportNothing", [this]()
				{
					// GIVEN an interactable that's only hovered
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Ray = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Ray"));
					const FHTUIGestureKey PointerKey(FObjectKey(Ray), 1);
					// WHEN the SDK reports hover, move and unhover
					Pointer->HandlePhase(EHTUIPointerPhase::Hover, PointerKey, Ray, nullptr);
					Pointer->HandlePhase(EHTUIPointerPhase::Move, PointerKey, Ray, nullptr);
					Pointer->HandlePhase(EHTUIPointerPhase::Unhover, PointerKey, Ray, nullptr);
					// THEN no gesture is reported
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 0);
				});

			It("TagOverridesTheGestureName", [this]()
				{
					// GIVEN a poke surface tagged HTUIGesture.WristButton
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Button = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("RemoveButton"));
					Button->ComponentTags.Add(TEXT("HTUIGesture.WristButton"));
					const FHTUIGestureKey PointerKey(FObjectKey(Button), 1);
					// WHEN it's selected and unselected
					Pointer->HandlePhase(EHTUIPointerPhase::Select, PointerKey, Button, nullptr);
					Pointer->HandlePhase(EHTUIPointerPhase::Unselect, PointerKey, Button, nullptr);
					// THEN the gesture is WristButton, with no hand known
					ExpectSignal(0, TEXT("WristButton"), EHTUIGestureOutcome::Started, EHTUIHand::None);
					ExpectSignal(1, TEXT("WristButton"), EHTUIGestureOutcome::Completed, EHTUIHand::None);
				});

			It("EachPointerIsItsOwnGesture", [this]()
				{
					// GIVEN both hands select the same interactable
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Ray = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Ray"));
					USceneComponent* Left = MakeInteractor(EHTUIHand::Left);
					USceneComponent* Right = MakeInteractor(EHTUIHand::Right);
					const FHTUIGestureKey LeftKey(FObjectKey(Ray), 1);
					const FHTUIGestureKey RightKey(FObjectKey(Ray), 2);
					Pointer->HandlePhase(EHTUIPointerPhase::Select, LeftKey, Ray, Left);
					Pointer->HandlePhase(EHTUIPointerPhase::Select, RightKey, Ray, Right);
					// WHEN the left is cancelled and the right released
					Pointer->HandlePhase(EHTUIPointerPhase::Cancel, LeftKey, Ray, Left);
					Pointer->HandlePhase(EHTUIPointerPhase::Unselect, RightKey, Ray, Right);
					// THEN the left is cancelled and the right completes, each with its own hand
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 4);
					ExpectSignal(2, TEXT("TestRay"), EHTUIGestureOutcome::Cancelled, EHTUIHand::Left);
					ExpectSignal(3, TEXT("TestRay"), EHTUIGestureOutcome::Completed, EHTUIHand::Right);
				});

			It("StoppingCancelsOpenGestures", [this]()
				{
					// GIVEN a gesture in progress
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Ray = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Ray"));
					const FHTUIGestureKey PointerKey(FObjectKey(Ray), 1);
					Pointer->HandlePhase(EHTUIPointerPhase::Select, PointerKey, Ray, MakeInteractor(EHTUIHand::Right));
					// WHEN the pointer source is unplugged
					Bridge->RemoveSource(Pointer);
					// THEN the gesture is reported cancelled, not completed
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 2);
					ExpectSignal(1, TEXT("TestRay"), EHTUIGestureOutcome::Cancelled, EHTUIHand::Right);
					TestEqual(TEXT("Open"), Pointer->NumOpenGestures(), 0);
				});

			It("ReadsRealSdkPointerEvents", [this]()
				{
					// GIVEN the SDK's own pointer event struct, with no interactable or interactor
					FIsdkInteractionPointerEvent Event;
					// WHEN select, then unselect, arrive through the SDK delegate target
					Event.Type = EIsdkPointerEventType::Select;
					Pointer->HandlePointerEvent(Event);
					Event.Type = EIsdkPointerEventType::Unselect;
					Pointer->HandlePointerEvent(Event);
					// THEN the fallback gesture is started then completed
					TestEqual(TEXT("Signals"), Recorder->Signals.Num(), 2);
					ExpectSignal(0, UHTUIIsdkPointerSource::FallbackGesture, EHTUIGestureOutcome::Started, EHTUIHand::None);
					ExpectSignal(1, UHTUIIsdkPointerSource::FallbackGesture, EHTUIGestureOutcome::Completed, EHTUIHand::None);
				});

			It("RealSdkCancelIsNeverCompleted", [this]()
				{
					// GIVEN a selected pointer, through the SDK's own struct
					FIsdkInteractionPointerEvent Event;
					Event.Type = EIsdkPointerEventType::Select;
					Pointer->HandlePointerEvent(Event);
					// WHEN cancel and then unselect arrive
					Event.Type = EIsdkPointerEventType::Cancel;
					Pointer->HandlePointerEvent(Event);
					Event.Type = EIsdkPointerEventType::Unselect;
					Pointer->HandlePointerEvent(Event);
					// THEN it's cancelled and never completed
					TestEqual(TEXT("Cancelled"), Recorder->Count(EHTUIGestureOutcome::Cancelled), 1);
					TestEqual(TEXT("Completed"), Recorder->Count(EHTUIGestureOutcome::Completed), 0);
				});
		});

	// Gesture names come from the object, not a fixed list
	Describe("Names", [this]()
		{
			It("NativeClassNameGivesTheMethod", [this]()
				{
					// GIVEN a component class named like an SDK interactable
					AActor* Target = World->SpawnActor<AActor>();
					UIsdkTestRayInteractable* Ray = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Ray"));
					// THEN the prefix and suffix are dropped
					TestEqual(TEXT("Name"), HTUIGestureNames::FromClass(Ray), FName(TEXT("TestRay")));
				});

			It("ComponentTagWinsOverActorTag", [this]()
				{
					// GIVEN an actor tagged Fist with a component tagged WristButton
					AActor* Target = World->SpawnActor<AActor>();
					Target->Tags.Add(TEXT("HTUIGesture.Fist"));
					UIsdkTestRayInteractable* Tagged = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Tagged"));
					Tagged->ComponentTags.Add(TEXT("HTUIGesture.WristButton"));
					UIsdkTestRayInteractable* Untagged = AddComponent<UIsdkTestRayInteractable>(Target, TEXT("Untagged"));
					// THEN the component's tag wins, and an untagged component uses the actor's
					TestEqual(TEXT("Tagged"), HTUIGestureNames::For(Tagged, NAME_None), FName(TEXT("WristButton")));
					TestEqual(TEXT("Untagged"), HTUIGestureNames::For(Untagged, NAME_None), FName(TEXT("Fist")));
				});

			It("FallbackWhenNothingNamesIt", [this]()
				{
					// GIVEN no object
					// THEN the fallback is used
					TestEqual(TEXT("Name"), HTUIGestureNames::For(nullptr, TEXT("Pointer")), FName(TEXT("Pointer")));
				});
		});

	// Which hand made the gesture
	Describe("Hands", [this]()
		{
			It("MotionSourceUpTheAttachChain", [this]()
				{
					// GIVEN an interactor under a motion source of Left
					USceneComponent* Interactor = MakeInteractor(EHTUIHand::Left);
					// THEN it's the left hand
					TestTrue(TEXT("Left"), HTUIHands::FromObject(Interactor) == EHTUIHand::Left);
				});

			It("NameSaysTheHand", [this]()
				{
					// GIVEN an interactor whose parent is named for the right hand
					AActor* Rig = World->SpawnActor<AActor>();
					USceneComponent* Parent = AddComponent<USceneComponent>(Rig, TEXT("HandRigRight"));
					USceneComponent* Interactor = AddComponent<USceneComponent>(Rig, TEXT("PokeInteractor"), Parent);
					// THEN it's the right hand
					TestTrue(TEXT("Right"), HTUIHands::FromObject(Interactor) == EHTUIHand::Right);
				});

			It("UnknownWhenNothingSays", [this]()
				{
					// GIVEN no interactor, and ambiguous text
					// THEN no hand is claimed
					TestTrue(TEXT("Null"), HTUIHands::FromObject(nullptr) == EHTUIHand::None);
					TestTrue(TEXT("Both"), HTUIHands::FromText(TEXT("LeftOrRight")) == EHTUIHand::None);
					TestTrue(TEXT("Neither"), HTUIHands::FromText(TEXT("Interactor")) == EHTUIHand::None);
				});
		});
}

#endif
