#include "HTUIEventChannel.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HTUIEventEnvelope.h"

DEFINE_LOG_CATEGORY_STATIC(LogHTUIEvents, Log, All);

namespace HTUIEventChannelPrivate
{
	UGameplayMessageSubsystem* GetRouter(const UWorld* World)
	{
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice RecentEventsCommand(
		TEXT("HTUI.Events.Recent"),
		TEXT("Lists the most recent HTUI events in this world, with their payloads."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda(
			[](const TArray<FString>&, UWorld* World, FOutputDevice& Output)
			{
				const UHTUIEventChannel* Channel = World ? World->GetSubsystem<UHTUIEventChannel>() : nullptr;
				if (!Channel)
				{
					Output.Log(TEXT("No HTUI event channel in this world."));
					return;
				}
				for (const FHTUIRecentEvent& Event : Channel->GetRecentEvents())
				{
					Output.Logf(TEXT("[%.3f] %s %s"), Event.Time, *Event.Channel.ToString(), *Event.PayloadText);
				}
			}));
}

double UHTUIEventChannel::GetEventTime() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

bool UHTUIEventChannel::ValidateTag(FGameplayTag Channel) const
{
	if (!Channel.IsValid())
	{
		UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: invalid or unregistered tag. Event tags must be in the shared tag list."));
		return false;
	}

	const FGameplayTag Root = FGameplayTag::RequestGameplayTag(TEXT("HTUI.Event"), false);
	if (Channel == Root)
	{
		UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: %s must name a module and an action, such as HTUI.Event.Object.Placed."), *Channel.ToString());
		return false;
	}
	if (!Channel.MatchesTag(Root))
	{
		UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: %s is outside HTUI.Event."), *Channel.ToString());
		return false;
	}
	return true;
}

void UHTUIEventChannel::BroadcastInternal(FGameplayTag Channel, const UScriptStruct* Type, const void* Data, const FHTUIEventHeader& Header)
{
	if (!ValidateTag(Channel))
	{
		return;
	}
	if (BroadcastDepth >= MaxBroadcastDepth)
	{
		UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: broadcast depth limit (%d) reached on %s. A listener is probably re-broadcasting in a loop."),
			MaxBroadcastDepth, *Channel.ToString());
		return;
	}
	if (Header.SourceModule.IsNone())
	{
		UE_LOG(LogHTUIEvents, Warning, TEXT("HTUI event channel: event on %s has no source module in its header."), *Channel.ToString());
	}

	UGameplayMessageSubsystem* Router = HTUIEventChannelPrivate::GetRouter(GetWorld());
	if (!Router)
	{
		UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: no game instance, so %s can't be broadcast."), *Channel.ToString());
		return;
	}

	RecordRecent(Channel, Type, Data, Header.Time);

	FHTUIEventEnvelope Envelope;
	Envelope.SourceWorld = GetWorld();
	Envelope.PayloadType = Type;
	Envelope.Payload = Data;

	++BroadcastDepth;
	Router->BroadcastMessage(Channel, Envelope);
	--BroadcastDepth;
}

FHTUIListenerHandle UHTUIEventChannel::ListenInternal(FGameplayTag Channel, const UScriptStruct* Type, FErasedCallback&& Callback, const UObject* Owner)
{
	if (!ValidateTag(Channel))
	{
		return FHTUIListenerHandle();
	}

	if (!BackendUnregisters.Contains(Channel))
	{
		UGameplayMessageSubsystem* Router = HTUIEventChannelPrivate::GetRouter(GetWorld());
		if (!Router)
		{
			UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: no game instance, so nothing can listen on %s."), *Channel.ToString());
			return FHTUIListenerHandle();
		}

		TWeakObjectPtr<UHTUIEventChannel> WeakThis(this);
		FGameplayMessageListenerHandle BackendHandle = Router->RegisterListener<FHTUIEventEnvelope>(Channel,
			[WeakThis](FGameplayTag Tag, const FHTUIEventEnvelope& Envelope)
			{
				if (UHTUIEventChannel* Self = WeakThis.Get())
				{
					Self->Dispatch(Tag, Envelope.SourceWorld, Envelope.PayloadType, Envelope.Payload);
				}
			});
		BackendUnregisters.Add(Channel, [BackendHandle]() mutable { BackendHandle.Unregister(); });
	}

	FListener Listener;
	Listener.Id = ++LastListenerId;
	Listener.Type = Type;
	Listener.Owner = Owner;
	Listener.bHasOwner = Owner != nullptr;
	Listener.Callback = MoveTemp(Callback);
	Listeners.FindOrAdd(Channel).Add(MoveTemp(Listener));

	FHTUIListenerHandle Handle;
	Handle.Channel = Channel;
	Handle.Id = LastListenerId;
	return Handle;
}

void UHTUIEventChannel::Dispatch(FGameplayTag Channel, const UWorld* SourceWorld, const UScriptStruct* Type, const void* Data)
{
	if (SourceWorld != GetWorld())
	{
		return;   // The router is shared across a game instance. Only this world's events count.
	}

	const TArray<FListener>* Found = Listeners.Find(Channel);
	if (!Found)
	{
		return;
	}

	// Because this is a copy listeners that are added or removed during this broadcast take effect from the next one.
	const TArray<FListener> Snapshot = *Found;
	for (const FListener& Listener : Snapshot)
	{
		if (Listener.bHasOwner && !Listener.Owner.IsValid())
		{
			UE_LOG(LogHTUIEvents, Verbose, TEXT("HTUI event channel: listener on %s lost its owner and was removed."), *Channel.ToString());
			RemoveListener(Channel, Listener.Id);
			continue;
		}
		if (!Type->IsChildOf(Listener.Type))
		{
			UE_LOG(LogHTUIEvents, Error, TEXT("HTUI event channel: payload type mismatch on %s (broadcast %s, listener expects %s)."),
				*Channel.ToString(), *Type->GetName(), *Listener.Type->GetName());
			continue;
		}
		Listener.Callback(Channel, Data);
	}
}

void UHTUIEventChannel::Unlisten(const FHTUIListenerHandle& Handle)
{
	if (!Handle.IsValid() || !RemoveListener(Handle.Channel, Handle.Id))
	{
		UE_LOG(LogHTUIEvents, Warning, TEXT("HTUI event channel: Unlisten called with an unknown listener handle."));
	}
}

bool UHTUIEventChannel::RemoveListener(FGameplayTag Channel, int32 Id)
{
	TArray<FListener>* Found = Listeners.Find(Channel);
	if (!Found)
	{
		return false;
	}
	return Found->RemoveAll([Id](const FListener& Listener) { return Listener.Id == Id; }) > 0;
}

int32 UHTUIEventChannel::GetListenerCount(FGameplayTag Channel) const
{
	const TArray<FListener>* Found = Listeners.Find(Channel);
	return Found ? Found->Num() : 0;
}

void UHTUIEventChannel::RecordRecent(FGameplayTag Channel, const UScriptStruct* Type, const void* Data, double Time)
{
	FHTUIRecentEvent Event;
	Event.Channel = Channel;
	Event.Time = Time;
	Type->ExportText(Event.PayloadText, Data, nullptr, nullptr, PPF_None, nullptr);

	if (RecentEvents.Num() >= MaxRecentEvents)
	{
		RecentEvents.RemoveAt(0);
	}
	RecentEvents.Add(MoveTemp(Event));
}

void UHTUIEventChannel::Deinitialize()
{
	for (TPair<FGameplayTag, TFunction<void()>>& Pair : BackendUnregisters)
	{
		Pair.Value();
	}
	BackendUnregisters.Empty();
	Listeners.Empty();
	RecentEvents.Empty();
	Super::Deinitialize();
}