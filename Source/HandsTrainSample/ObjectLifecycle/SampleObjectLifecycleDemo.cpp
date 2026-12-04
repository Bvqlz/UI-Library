#include "SampleObjectLifecycleDemo.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "Components/BoxComponent.h"
#include "Components/LightComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HTUIObjectSubsystem.h"
#include "Kismet/KismetMathLibrary.h"
#include "SampleObject.h"
#include "SampleObjectHost.h"

namespace SampleObjectLifecycleDemoPrivate
{
	const FColor Valid(80, 220, 110);
	const FColor Invalid(240, 70, 60);
	const FColor Neutral(230, 230, 230);
	const FColor RoomColor(250, 200, 40);

	// Sample.ObjectLifecycleDemo: spawns the demo a few metres in front of the player, on the floor.
	void StartDemo(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		for (TActorIterator<ASampleObjectLifecycleDemo> It(World); It; ++It)
		{
			UE_LOG(LogTemp, Warning, TEXT("The object lifecycle demo is already running."));
			return;
		}

		FVector ViewLocation = FVector::ZeroVector;
		FRotator ViewRotation = FRotator::ZeroRotator;
		APlayerController* Player = World->GetFirstPlayerController();
		if (Player)
		{
			Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
		}

		// A VR pawn's origin is on the floor, so it's the best guess for floor height.
		FVector Spot = ViewLocation + FRotator(0.0, ViewRotation.Yaw, 0.0).Vector() * 600.0;
		Spot.Z = (Player && Player->GetPawn()) ? Player->GetPawn()->GetActorLocation().Z : ViewLocation.Z - 160.0;

		// If there's a floor mesh under the spot, sit on it instead. Trace against the mesh
		// itself, because floors don't always have simple collision.
		FCollisionQueryParams Params(TEXT("ObjectLifecycleDemoFloor"), /*bTraceComplex*/ true);
		if (Player && Player->GetPawn())
		{
			Params.AddIgnoredActor(Player->GetPawn());
		}
		FHitResult Floor;
		if (World->LineTraceSingleByObjectType(Floor, Spot + FVector(0.0, 0.0, 150.0), Spot - FVector(0.0, 0.0, 500.0),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			Spot.Z = Floor.ImpactPoint.Z;
		}

		UE_LOG(LogTemp, Display, TEXT("Object lifecycle demo: starting at %s"), *Spot.ToString());
		World->SpawnActor<ASampleObjectLifecycleDemo>(Spot, FRotator::ZeroRotator);
	}

	FAutoConsoleCommandWithWorld StartDemoCommand(
		TEXT("Sample.ObjectLifecycleDemo"),
		TEXT("Plays a scripted tour of the object lifecycle module using the sample app's host."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&StartDemo));
}

ASampleObjectLifecycleDemo::ASampleObjectLifecycleDemo()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ASampleObjectLifecycleDemo::BeginPlay()
{
	Super::BeginPlay();

	Objects = GetWorld()->GetSubsystem<UHTUIObjectSubsystem>();

	// The host sits where the demo is, so the host's room and the demo's room line up.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Host = GetWorld()->SpawnActor<ASampleObjectHost>(GetActorLocation(), FRotator::ZeroRotator, Params);
	if (Host)
	{
		Host->Room->SetBoxExtent(FVector(RoomHalfExtent.X, RoomHalfExtent.Y, 5.0));
	}
	if (!Host || !Objects || !Objects->HasHost())
	{
		UE_LOG(LogTemp, Error, TEXT("Object lifecycle demo: the sample host couldn't register (is another host already registered?)."));
		Destroy();
		return;
	}

	AHUD::OnHUDPostRender.AddUObject(this, &ASampleObjectLifecycleDemo::DrawOverlay);
	SetUpCamera();
	BuildSteps();
	StartStep(0);
}

void ASampleObjectLifecycleDemo::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AHUD::OnHUDPostRender.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

void ASampleObjectLifecycleDemo::BuildSteps()
{
	auto Say = [](const FString& Caption, float Seconds, FName Highlight = NAME_None, TFunction<void()> OnStart = nullptr)
	{
		FStep Step;
		Step.Caption = Caption;
		Step.Seconds = Seconds;
		Step.HighlightCatalogId = Highlight;
		Step.OnStart = MoveTemp(OnStart);
		return Step;
	};
	auto Slide = [](const FString& Caption, float Seconds, FName CatalogId, FVector2D From, FVector2D To)
	{
		FStep Step;
		Step.Caption = Caption;
		Step.Seconds = Seconds;
		Step.HighlightCatalogId = CatalogId;
		Step.PreviewCatalogId = CatalogId;
		Step.PreviewFrom = From;
		Step.PreviewTo = To;
		return Step;
	};

	Steps.Add(Say(TEXT("The sample app's host has registered with the module. The yellow outline is the host's room."), 4.0f));
	Steps.Add(Say(TEXT("The module read its catalog from the host (right). The library itself knows none of these objects."), 4.0f));
	for (const FHTUICatalogEntry& Entry : Objects->GetCatalog())
	{
		UClass* Class = Entry.ActorClass.LoadSynchronous();
		Steps.Add(Say(FString::Printf(TEXT("Catalog entry \"%s\": id %s, spawns %s. No thumbnail yet."),
			*Entry.DisplayName.ToString(), *Entry.CatalogId.ToString(), Class ? *Class->GetName() : TEXT("?")), 2.5f, Entry.CatalogId));
	}

	Steps.Add(Slide(TEXT("Choosing the Side table. Every frame, the module asks the host: is this spot valid?"), 4.0f, TEXT("Table"), FVector2D(-150.0, 0.0), FVector2D(0.0, 0.0)));
	Steps.Add(Say(TEXT("Confirm: the module checks once more, then asks the host to spawn it."), 3.0f, TEXT("Table"), [this]() { TableId = Place(TEXT("Table"), FVector2D(0.0, 0.0)); }));

	Steps.Add(Slide(TEXT("Choosing the Instrument cart and moving it into place."), 3.5f, TEXT("Cart"), FVector2D(150.0, -150.0), FVector2D(150.0, 150.0)));
	Steps.Add(Say(TEXT("Confirm."), 2.5f, TEXT("Cart"), [this]() { Place(TEXT("Cart"), FVector2D(150.0, 150.0)); }));

	Steps.Add(Slide(TEXT("Sliding a Stool toward the table. The host's overlap rule turns the preview red."), 4.5f, TEXT("Stool"), FVector2D(0.0, -220.0), FVector2D(0.0, -60.0)));
	Steps.Add(Say(TEXT("Confirming anyway: the host refuses, so nothing is spawned."), 3.5f, TEXT("Stool"), [this]() { Place(TEXT("Stool"), FVector2D(0.0, -60.0)); }));

	Steps.Add(Slide(TEXT("Sliding a cart past the wall. The host's room rule turns it red."), 4.0f, TEXT("Cart"), FVector2D(-120.0, 0.0), FVector2D(-260.0, 0.0)));
	Steps.Add(Say(TEXT("Confirming anyway: refused again."), 3.0f, TEXT("Cart"), [this]() { Place(TEXT("Cart"), FVector2D(-260.0, 0.0)); }));

	Steps.Add(Say(TEXT("Placing a second Instrument cart: same catalog entry, but a new object id."), 3.5f, TEXT("Cart"), [this]() { Place(TEXT("Cart"), FVector2D(-150.0, -150.0)); }));

	Steps.Add(Say(TEXT("Removing the table. The host takes it out and reports how to bring it back."), 3.5f, NAME_None, [this]()
	{
		if (Objects->RemoveObject(TableId, RemovedTable))
		{
			ShowLine(FString::Printf(TEXT("REMOVED   %s (%s)"), *TableId.ToString(), *NameOf(RemovedTable.CatalogId)), SampleObjectLifecycleDemoPrivate::Neutral);
		}
	}));
	Steps.Add(Say(TEXT("Restoring it: same object id, same spot."), 3.5f, NAME_None, [this]()
	{
		const FHTUIPlacementCheck Result = Objects->RestoreObject(RemovedTable);
		ShowLine(Result.bValid
			? FString::Printf(TEXT("RESTORED  %s (%s)"), *RemovedTable.ObjectId.ToString(), *NameOf(RemovedTable.CatalogId))
			: FString::Printf(TEXT("RESTORE REFUSED  %s"), *Result.Reason.ToString()),
			Result.bValid ? SampleObjectLifecycleDemoPrivate::Valid : SampleObjectLifecycleDemoPrivate::Invalid);
	}));

	Steps.Add(Say(TEXT("Done. Every check, spawn, removal and restore went through the sample app's host. The rules belong to the app, not the library."), 1.0e6f));
}

void ASampleObjectLifecycleDemo::StartStep(int32 Index)
{
	CurrentStep = Index;
	StepTime = 0.0f;
	if (Steps.IsValidIndex(Index) && Steps[Index].OnStart)
	{
		Steps[Index].OnStart();
	}
}

void ASampleObjectLifecycleDemo::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Steps.IsValidIndex(CurrentStep))
	{
		return;
	}

	StepTime += DeltaSeconds * SpeedScale;
	const FStep& Step = Steps[CurrentStep];

	DrawRoom();
	bPreviewActive = !Step.PreviewCatalogId.IsNone();
	if (bPreviewActive)
	{
		// Slide over most of the step, then hold so the result can be read.
		UpdatePreview(Step, FMath::Clamp(StepTime / (Step.Seconds * 0.75f), 0.0f, 1.0f));
	}

	if (StepTime >= Step.Seconds && Steps.IsValidIndex(CurrentStep + 1))
	{
		StartStep(CurrentStep + 1);
	}
}

FHTUIObjectId ASampleObjectLifecycleDemo::Place(FName CatalogId, FVector2D At)
{
	FHTUIObjectId Id;
	const FHTUIPlacementCheck Result = Objects->PlaceObject(CatalogId, FTransform(RoomPoint(At)), Id);
	if (Result.bValid)
	{
		ShowLine(FString::Printf(TEXT("PLACED    %s as %s"), *NameOf(CatalogId), *Id.ToString()), SampleObjectLifecycleDemoPrivate::Valid);
	}
	else
	{
		ShowLine(FString::Printf(TEXT("REFUSED   %s: %s"), *NameOf(CatalogId), *Result.Reason.ToString()), SampleObjectLifecycleDemoPrivate::Invalid);
	}
	return Id;
}

void ASampleObjectLifecycleDemo::UpdatePreview(const FStep& Step, float Alpha)
{
	PreviewCatalogId = Step.PreviewCatalogId;
	PreviewLocation = RoomPoint(FMath::Lerp(Step.PreviewFrom, Step.PreviewTo, Alpha));

	// The same call a real drag preview will make: no side effects, just an answer.
	PreviewCheck = Objects->CheckPlacement(PreviewCatalogId, FTransform(PreviewLocation));

	const FVector Size = SizeOf(PreviewCatalogId);
	const FVector BoxCenter = PreviewLocation + FVector(0.0, 0.0, Size.Z * 0.5);
	const FColor Color = PreviewCheck.bValid ? SampleObjectLifecycleDemoPrivate::Valid : SampleObjectLifecycleDemoPrivate::Invalid;
	DrawDebugSolidBox(GetWorld(), BoxCenter, Size * 0.5, FColor(Color.R, Color.G, Color.B, 90), false, -1.0f);
	DrawDebugBox(GetWorld(), BoxCenter, Size * 0.5, Color, false, -1.0f, 0, 3.0f);
}

void ASampleObjectLifecycleDemo::DrawRoom() const
{
	const FVector Center = GetActorLocation() + FVector(0.0, 0.0, 1.0);
	DrawDebugBox(GetWorld(), Center, FVector(RoomHalfExtent.X, RoomHalfExtent.Y, 0.5), SampleObjectLifecycleDemoPrivate::RoomColor, false, -1.0f, 0, 4.0f);
}

void ASampleObjectLifecycleDemo::DrawOverlay(AHUD* HUD, UCanvas* Canvas)
{
	if (!Canvas || !Steps.IsValidIndex(CurrentStep) || !HUD || HUD->GetWorld() != GetWorld())
	{
		return;
	}

	const UFont* Large = GEngine->GetLargeFont();
	FFontRenderInfo Shadowed;
	Shadowed.bEnableShadow = true;
	const float Scale = Canvas->ClipY / 1080.0f;

	auto Text = [&](const FString& String, float X, float Y, const FColor& Color, const UFont* Font, float Size)
	{
		Canvas->SetDrawColor(Color);
		Canvas->DrawText(Font, String, X, Y, Size * Scale, Size * Scale, Shadowed);
	};

	auto Backdrop = [&](float X, float Y, float W, float H)
	{
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	};

	// Break the caption into lines so it never runs under the catalog panel.
	TArray<FString> CaptionLines;
	{
		TArray<FString> Words;
		Steps[CurrentStep].Caption.ParseIntoArray(Words, TEXT(" "));
		FString Line;
		for (const FString& Word : Words)
		{
			if (!Line.IsEmpty() && Line.Len() + Word.Len() + 1 > 68)
			{
				CaptionLines.Add(Line);
				Line.Reset();
			}
			Line += (Line.IsEmpty() ? TEXT("") : TEXT(" ")) + Word;
		}
		CaptionLines.Add(Line);
	}

	// Caption panel, top left.
	const float Left = 40.0f * Scale;
	Backdrop(Left - 14.0f * Scale, 18.0f * Scale, Canvas->ClipX * 0.6f,
		(84.0f + 40.0f * CaptionLines.Num() + 36.0f * History.Num()) * Scale);
	float Y = 30.0f * Scale;
	Text(TEXT("HTUI Object Lifecycle  |  OBJ-1: host interface + sample host"), Left, Y, SampleObjectLifecycleDemoPrivate::RoomColor, Large, 1.6f);
	Y += 52.0f * Scale;
	for (const FString& Line : CaptionLines)
	{
		Text(Line, Left, Y, SampleObjectLifecycleDemoPrivate::Neutral, Large, 1.35f);
		Y += 40.0f * Scale;
	}
	Y += 20.0f * Scale;
	for (const TPair<FString, FColor>& Line : History)
	{
		Text(Line.Key, Left, Y, Line.Value, Large, 1.2f);
		Y += 36.0f * Scale;
	}

	// The catalog as the module read it from the host, top right. The entry in use is highlighted.
	const TArray<FHTUICatalogEntry>& Catalog = Objects->GetCatalog();
	const float PanelX = Canvas->ClipX - 470.0f * Scale;
	float PanelY = 30.0f * Scale;
	Backdrop(PanelX - 14.0f * Scale, PanelY - 12.0f * Scale, 450.0f * Scale, (70.0f + 74.0f * Catalog.Num()) * Scale);
	Text(TEXT("Catalog (read from the host)"), PanelX, PanelY, SampleObjectLifecycleDemoPrivate::RoomColor, Large, 1.3f);
	PanelY += 50.0f * Scale;
	const FName Highlight = Steps[CurrentStep].HighlightCatalogId;
	for (const FHTUICatalogEntry& Entry : Catalog)
	{
		const bool bActive = Entry.CatalogId == Highlight;
		UClass* Class = Entry.ActorClass.LoadSynchronous();
		const ASampleObject* Defaults = Class ? Cast<ASampleObject>(Class->GetDefaultObject()) : nullptr;

		FCanvasTileItem Swatch(FVector2D(PanelX, PanelY + 4.0f * Scale), FVector2D(44.0f * Scale, 44.0f * Scale),
			Defaults ? Defaults->Color : FLinearColor::Gray);
		Canvas->DrawItem(Swatch);
		if (bActive)
		{
			Text(TEXT(">"), PanelX - 26.0f * Scale, PanelY + 4.0f * Scale, SampleObjectLifecycleDemoPrivate::RoomColor, Large, 1.4f);
		}

		const FColor NameColor = bActive ? FColor::White : FColor(170, 170, 170);
		Text(Entry.DisplayName.ToString(), PanelX + 60.0f * Scale, PanelY, NameColor, Large, bActive ? 1.3f : 1.15f);
		const FString Detail = Defaults
			? FString::Printf(TEXT("id %s  |  %s  |  %.0f x %.0f x %.0f cm"), *Entry.CatalogId.ToString(), *Class->GetName(),
				Defaults->SizeCm.X, Defaults->SizeCm.Y, Defaults->SizeCm.Z)
			: Entry.CatalogId.ToString();
		Text(Detail, PanelX + 60.0f * Scale, PanelY + 30.0f * Scale, NameColor, Large, 0.85f);
		PanelY += 74.0f * Scale;
	}

	// A label over every placed object.
	for (TActorIterator<ASampleObject> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		const FVector Screen = Canvas->Project(It->GetActorLocation() + FVector(0.0, 0.0, It->SizeCm.Z + 25.0));
		if (Screen.Z > 0.0)
		{
			const FString Label = FString::Printf(TEXT("%s: %s"), *It->ObjectId.ToString(), *NameOf(It->CatalogId));
			Text(Label, Screen.X - 80.0f * Scale, Screen.Y, FColor::White, Large, 1.15f);
		}
	}

	// The host's live answer next to the preview.
	if (bPreviewActive)
	{
		const FVector Screen = Canvas->Project(PreviewLocation + FVector(0.0, 0.0, SizeOf(PreviewCatalogId).Z + 25.0));
		if (Screen.Z > 0.0)
		{
			const FString Label = PreviewCheck.bValid
				? FString::Printf(TEXT("%s: valid here"), *NameOf(PreviewCatalogId))
				: FString::Printf(TEXT("%s: %s"), *NameOf(PreviewCatalogId), *PreviewCheck.Reason.ToString());
			Text(Label, Screen.X - 80.0f * Scale, Screen.Y, PreviewCheck.bValid ? SampleObjectLifecycleDemoPrivate::Valid : SampleObjectLifecycleDemoPrivate::Invalid, Large, 1.15f);
		}
	}
}

void ASampleObjectLifecycleDemo::ShowLine(const FString& Line, const FColor& Color)
{
	History.Emplace(Line, Color);
	UE_LOG(LogTemp, Display, TEXT("Object lifecycle demo: %s"), *Line);
}

void ASampleObjectLifecycleDemo::SetUpCamera()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}

	// Behind and above the room, looking down at its middle.
	const FVector Eye = GetActorLocation() + FVector(-RoomHalfExtent.X * 2.1, 0.0, RoomHalfExtent.X * 1.9);
	const FRotator Look = UKismetMathLibrary::FindLookAtRotation(Eye, GetActorLocation() + FVector(30.0, 0.0, 0.0));
	Camera = GetWorld()->SpawnActor<ACameraActor>(Eye, Look);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
		Camera->GetCameraComponent()->SetFieldOfView(70.0f);
		Player->SetViewTarget(Camera);
	}

	// A light from the camera's side, so the faces we look at aren't black.
	// Match the level's own sun if it has one, so exposure stays sensible.
	float Intensity = 10.0f;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		Intensity = FMath::Max(Intensity, It->GetLightComponent()->Intensity);
	}
	const FRotator LightDir = UKismetMathLibrary::FindLookAtRotation(Eye + FVector(0.0, -300.0, 100.0), GetActorLocation());
	if (ADirectionalLight* Light = GetWorld()->SpawnActor<ADirectionalLight>(Eye, LightDir))
	{
		Light->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Light->GetLightComponent()->SetIntensity(Intensity * 0.6f);
	}
	UE_LOG(LogTemp, Display, TEXT("Object lifecycle demo: fill light %.1f lux"), Intensity * 0.6f);
}

FVector ASampleObjectLifecycleDemo::RoomPoint(FVector2D Local) const
{
	return GetActorLocation() + FVector(Local.X, Local.Y, 0.0);
}

FVector ASampleObjectLifecycleDemo::SizeOf(FName CatalogId) const
{
	const FHTUICatalogEntry* Entry = Objects->FindCatalogEntry(CatalogId);
	UClass* Class = Entry ? Entry->ActorClass.LoadSynchronous() : nullptr;
	const ASampleObject* Defaults = Class ? Cast<ASampleObject>(Class->GetDefaultObject()) : nullptr;
	return Defaults ? Defaults->SizeCm : FVector(50.0);
}

FString ASampleObjectLifecycleDemo::NameOf(FName CatalogId) const
{
	const FHTUICatalogEntry* Entry = Objects ? Objects->FindCatalogEntry(CatalogId) : nullptr;
	return Entry ? Entry->DisplayName.ToString() : CatalogId.ToString();
}
