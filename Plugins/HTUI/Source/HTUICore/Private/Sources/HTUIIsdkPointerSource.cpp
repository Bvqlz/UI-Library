#include "HTUIIsdkPointerSource.h"

#include "Components/ActorComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HTUIGestureNames.h"
#include "HTUIHandResolver.h"
#include "TimerManager.h"

const FName UHTUIIsdkPointerSource::FallbackGesture(TEXT("Pointer"));

namespace HTUIIsdkPointerSourcePrivate
{
	// The SDK's pointer event names its interactor and pointer id differently between releases, and some
	// releases leave them out. Read them when present, so one source builds against each release.
	template <typename TEvent>
	int32 PointerIdOf(const TEvent& Event)
	{
		if constexpr (requires { static_cast<int32>(Event.Identifier); })
		{
			return static_cast<int32>(Event.Identifier);
		}
		else
		{
			return 0;
		}
	}

	template <typename TEvent>
	const UObject* InteractorOf(const TEvent& Event)
	{
		if constexpr (requires { Event.Interactor.GetObject(); })
		{
			return Event.Interactor.GetObject();
		}
		else if constexpr (requires { Event.Interactor.Get(); })
		{
			return Event.Interactor.Get();
		}
		else
		{
			return nullptr;
		}
	}
}

EHTUIPointerPhase UHTUIIsdkPointerSource::PhaseOf(EIsdkPointerEventType Type)
{
	switch (Type)
	{
	case EIsdkPointerEventType::Hover:    return EHTUIPointerPhase::Hover;
	case EIsdkPointerEventType::Unhover:  return EHTUIPointerPhase::Unhover;
	case EIsdkPointerEventType::Select:   return EHTUIPointerPhase::Select;
	case EIsdkPointerEventType::Unselect: return EHTUIPointerPhase::Unselect;
	case EIsdkPointerEventType::Cancel:   return EHTUIPointerPhase::Cancel;
	default:                              return EHTUIPointerPhase::Move;   // Move, and anything a later SDK adds
	}
}

void UHTUIIsdkPointerSource::OnActivated(UWorld& World)
{
	ActorSpawnedHandle = World.AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateUObject(this, &UHTUIIsdkPointerSource::HandleActorSpawned));

	// Interaction SDK and Blueprint actors often create their interactables in their own BeginPlay. Bind now,
	// and again next tick once those exist. Binding is AddUnique, so twice is harmless.
	BindAllActors();
	World.GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsActive())
			{
				BindAllActors();
			}
		}));
}

void UHTUIIsdkPointerSource::OnDeactivated()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	ActorSpawnedHandle.Reset();

	for (const TWeakObjectPtr<UActorComponent>& Component : Bound)
	{
		if (IIsdkIPointable* Pointable = Cast<IIsdkIPointable>(Component.Get()))
		{
			Pointable->GetInteractionPointerEventDelegate().RemoveDynamic(this, &UHTUIIsdkPointerSource::HandlePointerEvent);
		}
	}
	Bound.Empty();

	// Whatever is still held when the source stops was interrupted: cancel it, never complete it.
	for (const FHTUIGestureSignal& Signal : Lifecycle.CancelAll())
	{
		Report(Signal);
	}
}

void UHTUIIsdkPointerSource::BindAllActors()
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			BindActor(*It);
		}
	}
}

void UHTUIIsdkPointerSource::HandleActorSpawned(AActor* Actor)
{
	BindActor(Actor);
	// Its interactables may be created in its BeginPlay, which runs after the spawn notification.
	if (UWorld* World = GetWorld())
	{
		TWeakObjectPtr<AActor> WeakActor(Actor);
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WeakActor]()
			{
				if (IsActive())
				{
					BindActor(WeakActor.Get());
				}
			}));
	}
}

void UHTUIIsdkPointerSource::BindActor(AActor* Actor)
{
	if (!IsActive() || !IsValid(Actor))
	{
		return;
	}

	TInlineComponentArray<UActorComponent*> Components(Actor);
	for (UActorComponent* Component : Components)
	{
		if (!Component || !Component->Implements<UIsdkIPointable>())
		{
			continue;
		}
		if (IIsdkIPointable* Pointable = Cast<IIsdkIPointable>(Component))
		{
			Pointable->GetInteractionPointerEventDelegate().AddUniqueDynamic(this, &UHTUIIsdkPointerSource::HandlePointerEvent);
			Bound.AddUnique(Component);
		}
	}
}

void UHTUIIsdkPointerSource::HandlePointerEvent(const FIsdkInteractionPointerEvent& PointerEvent)
{
	using namespace HTUIIsdkPointerSourcePrivate;

	const UObject* Interactable = PointerEvent.Interactable.GetObject();
	const FHTUIGestureKey Key(FObjectKey(Interactable), PointerIdOf(PointerEvent));
	HandlePhase(PhaseOf(PointerEvent.Type), Key, Interactable, InteractorOf(PointerEvent));
}

void UHTUIIsdkPointerSource::HandlePhase(EHTUIPointerPhase Phase, const FHTUIGestureKey& Key, const UObject* Interactable, const UObject* Interactor)
{
	const TOptional<EHTUIGestureOutcome> Outcome = HTUIPointerGestures::OutcomeFor(Phase);
	if (!Outcome.IsSet())
	{
		return;   // Hover, Unhover and Move are not gestures.
	}

	TOptional<FHTUIGestureSignal> Signal;
	switch (*Outcome)
	{
	case EHTUIGestureOutcome::Started:
		Signal = Lifecycle.Start(Key, HTUIGestureNames::For(Interactable, FallbackGesture), HTUIHands::FromObject(Interactor));
		break;
	case EHTUIGestureOutcome::Completed:
		Signal = Lifecycle.Complete(Key);
		break;
	case EHTUIGestureOutcome::Cancelled:
		Signal = Lifecycle.Cancel(Key);
		break;
	}

	if (Signal.IsSet())
	{
		Report(*Signal);
	}
}
