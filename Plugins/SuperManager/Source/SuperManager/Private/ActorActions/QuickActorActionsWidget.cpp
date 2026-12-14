#include "ActorActions/QuickActorActionsWidget.h"

#include "ActorActions/ActorSelection.h"
#include "Components/Button.h"
#include "Components/DetailsView.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "LevelUtils.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "DebugHeader.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "ScopedTransaction.h"
#include "Selection.h"
#include "Subsystems/EditorActorSubsystem.h"

namespace
{
	UEditorActorSubsystem* GetActorTools()
	{
		return GEditor && !GEditor->PlayWorld && GEditor->GetEditorWorldContext().World()
			? GEditor->GetEditorSubsystem<UEditorActorSubsystem>() : nullptr;
	}

	bool CanUseActor(AActor* Actor)
	{
		return IsValid(Actor) && Actor->GetWorld() == GEditor->GetEditorWorldContext().World()
			&& !Actor->IsHiddenEd() && !Actor->GetRootSelectionParent() && GEditor->CanSelectActor(Actor, true);
	}

	TArray<AActor*> GetTransformTargets(UEditorActorSubsystem& Tools)
	{
		TArray<AActor*> Targets = Tools.GetSelectedLevelActors();
		Targets.RemoveAll([](AActor* Actor)
		{
			return !CanUseActor(Actor) || !Actor->GetRootComponent() || !Actor->IsEditable()
				|| Actor->IsLockLocation() || FLevelUtils::IsLevelLocked(Actor);
		});
		if (Targets.IsEmpty())
		{
			DebugHelper::ShowNotifyInfo(TEXT("Select editable, unlocked actors first."));
		}
		return Targets;
	}
}

#pragma region WidgetLifecycle

void UQuickActorActionsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (IsDesignTime() || !GEngine || !SelectedCountText || !ReferenceCountText || !SelectionModeCombo || !NameInput
		|| !SelectByNameButton || !CaptureReferencesButton || !ClearReferencesButton
		|| !SelectSameMeshButton || !SelectSameMaterialButton)
	{
		return;
	}

	if (LinearSettingsView && GridSettingsView && RandomSettingsView
		&& LinearDuplicateButton && GridDuplicateButton && RandomizeButton)
	{
		LinearSettingsView->SetObject(this);
		GridSettingsView->SetObject(this);
		// Existing Designer layouts still filter by the old Randomization category.
		RandomSettingsView->CategoriesToShow = { FName(TEXT("NoCategory")) };
		RandomSettingsView->SetObject(this);
		LinearDuplicateButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::LinearDuplicate);
		GridDuplicateButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::GridDuplicate);
		RandomizeButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::RandomizeActors);
	}

	SelectionModeCombo->ClearOptions();
	SelectionModeCombo->AddOption(TEXT("Replace"));
	SelectionModeCombo->AddOption(TEXT("Add"));
	SelectionModeCombo->AddOption(TEXT("Remove"));
	SelectionModeCombo->SetSelectedIndex(0);

	SelectByNameButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::SelectByName);
	SelectSameMeshButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::SelectSameMesh);
	SelectSameMaterialButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::SelectSameMaterial);
	CaptureReferencesButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::CaptureReferences);
	ClearReferencesButton->OnClicked.AddUniqueDynamic(this, &UQuickActorActionsWidget::ClearReferences);

	if (!USelection::SelectionChangedEvent.IsBoundToObject(this))
	{
		USelection::SelectionChangedEvent.AddUObject(this, &UQuickActorActionsWidget::HandleActorSelectionChanged);
		FEditorDelegates::MapChange.AddUObject(this, &UQuickActorActionsWidget::HandleMapChange);
		GEngine->OnLevelActorDeleted().AddUObject(this, &UQuickActorActionsWidget::HandleActorDeleted);
	}
	RefreshSelection(true);
}

void UQuickActorActionsWidget::NativeDestruct()
{
	USelection::SelectionChangedEvent.RemoveAll(this);
	FEditorDelegates::MapChange.RemoveAll(this);
	if (GEngine)
	{
		GEngine->OnLevelActorDeleted().RemoveAll(this);
	}
	if (SelectByNameButton && SelectSameMeshButton && SelectSameMaterialButton && CaptureReferencesButton && ClearReferencesButton)
	{
		SelectByNameButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::SelectByName);
		SelectSameMeshButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::SelectSameMesh);
		SelectSameMaterialButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::SelectSameMaterial);
		CaptureReferencesButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::CaptureReferences);
		ClearReferencesButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::ClearReferences);
	}
	if (LinearDuplicateButton && GridDuplicateButton && RandomizeButton)
	{
		LinearDuplicateButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::LinearDuplicate);
		GridDuplicateButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::GridDuplicate);
		RandomizeButton->OnClicked.RemoveDynamic(this, &UQuickActorActionsWidget::RandomizeActors);
	}
	Super::NativeDestruct();
}

#pragma endregion

#pragma region SelectionAndReferences

void UQuickActorActionsWidget::HandleActorSelectionChanged(UObject* Selection)
{
	if (!bApplyingSelection && GEditor && (!Selection || Selection == GEditor->GetSelectedActors()))
	{
		RefreshSelection();
	}
}

void UQuickActorActionsWidget::RefreshSelection(bool bForceName)
{
	UEditorActorSubsystem* Tools = GetActorTools();
	if (!Tools)
	{
		return;
	}

	const TArray<AActor*> Current = Tools->GetSelectedLevelActors();
	TArray<TWeakObjectPtr<AActor>> Snapshot;
	Snapshot.Reserve(Current.Num());
	for (AActor* Actor : Current)
	{
		Snapshot.Emplace(Actor);
	}

	// Ignore duplicate notifications, including deferred ones from our own operation.
	if (!bApplyingSelection && (bForceName || Snapshot != PreviousSelection))
	{
		NameInput->SetText(FText::FromString(FActorSelection::InferName(Current)));
	}
	PreviousSelection = MoveTemp(Snapshot);
	SelectedCountText->SetText(FText::AsNumber(Current.Num()));
	RefreshReferenceCount();
}

void UQuickActorActionsWidget::HandleMapChange(uint32 Flags)
{
	if (Flags & (MapChangeEventFlags::WorldTornDown | MapChangeEventFlags::NewMap))
	{
		PreviousSelection.Reset();
		ClearReferences();
		NameInput->SetText(FText::GetEmpty());
		SelectedCountText->SetText(FText::AsNumber(0));
		if (Flags & MapChangeEventFlags::NewMap)
		{
			RefreshSelection(true);
		}
	}
}

void UQuickActorActionsWidget::HandleActorDeleted(AActor* Actor)
{
	if (bReferencesPinned)
	{
		References.RemoveAll([Actor](const TWeakObjectPtr<AActor>& Ref) { return !Ref.IsValid() || Ref.Get() == Actor; });
		RefreshReferenceCount();
	}
}

void UQuickActorActionsWidget::RefreshReferenceCount()
{
	References.RemoveAll([](const TWeakObjectPtr<AActor>& Ref) { return !Ref.IsValid(); });
	const int32 Count = bReferencesPinned ? References.Num() : PreviousSelection.Num();
	const TCHAR* Source = !bReferencesPinned ? TEXT("Live") : (Count ? TEXT("Pinned") : TEXT("Expired"));
	ReferenceCountText->SetText(FText::FromString(FString::Printf(TEXT("%d (%s)"), Count, Source)));
	ClearReferencesButton->SetIsEnabled(bReferencesPinned);
}

void UQuickActorActionsWidget::CaptureReferences()
{
	UEditorActorSubsystem* Tools = GetActorTools();
	if (!Tools)
	{
		return;
	}
	TArray<TWeakObjectPtr<AActor>> Captured;
	for (AActor* Actor : Tools->GetSelectedLevelActors())
	{
		if (CanUseActor(Actor))
		{
			Captured.Emplace(Actor);
		}
	}
	if (Captured.IsEmpty())
	{
		DebugHelper::ShowNotifyInfo(TEXT("Select at least one visible actor to capture."));
		return;
	}
	References = MoveTemp(Captured);
	bReferencesPinned = true;
	RefreshReferenceCount();
}

void UQuickActorActionsWidget::ClearReferences()
{
	References.Reset();
	bReferencesPinned = false;
	RefreshReferenceCount();
}

#pragma endregion

#pragma region SelectionActions

void UQuickActorActionsWidget::SelectByName()
{
	ApplySelection(EActorMatchRule::Name);
}

void UQuickActorActionsWidget::SelectSameMesh()
{
	ApplySelection(EActorMatchRule::SameMesh);
}

void UQuickActorActionsWidget::SelectSameMaterial()
{
	ApplySelection(EActorMatchRule::SameMaterial);
}

void UQuickActorActionsWidget::ApplySelection(EActorMatchRule Rule)
{
	UEditorActorSubsystem* Tools = GetActorTools();
	if (!Tools || GEdSelectionLock || bApplyingSelection)
	{
		DebugHelper::ShowNotifyInfo(TEXT("Selection is locked or unavailable in this editor world."));
		return;
	}

	const FString Keyword = NameInput->GetText().ToString().TrimStartAndEnd();
	if (Rule == EActorMatchRule::Name && Keyword.IsEmpty())
	{
		DebugHelper::ShowNotifyInfo(TEXT("Enter a name to select actors."));
		return;
	}

	const TArray<AActor*> Current = Tools->GetSelectedLevelActors();
	TArray<AActor*> Sources;
	if (Rule != EActorMatchRule::Name)
	{
		if (bReferencesPinned)
		{
			RefreshReferenceCount();
			for (const TWeakObjectPtr<AActor>& Ref : References)
			{
				if (CanUseActor(Ref.Get()))
				{
					Sources.Add(Ref.Get());
				}
			}
		}
		else
		{
			Sources = Current.FilterByPredicate(CanUseActor);
		}
		if (Sources.IsEmpty())
		{
			DebugHelper::ShowNotifyInfo(TEXT("Select reference actors or capture new references."));
			return;
		}
	}

	TArray<AActor*> Candidates = Tools->GetAllLevelActors();
	Candidates.RemoveAll([](AActor* Actor) { return !CanUseActor(Actor); });
	const TArray<AActor*> Matches = FActorSelection::FindMatches(Rule, Candidates, Sources, Keyword);
	if (Matches.IsEmpty())
	{
		DebugHelper::ShowNotifyInfo(TEXT("No matching actors. Selection unchanged."));
		return;
	}

	const int32 Index = SelectionModeCombo->GetSelectedIndex();
	if (Index < 0 || Index > static_cast<int32>(EActorSelectionMode::Remove))
	{
		return;
	}
	const EActorSelectionMode Mode = static_cast<EActorSelectionMode>(Index);
	const TArray<AActor*> Result = FActorSelection::Combine(Mode, Current, Matches);
	if (Result == Current)
	{
		return;
	}

	// Submit the entire set once. The subsystem records the selection in this transaction.
	TGuardValue<bool> Guard(bApplyingSelection, true);
	const FScopedTransaction Transaction(NSLOCTEXT("SuperManager", "QuickActorSelection", "Select Actors"));
	Tools->SetSelectedLevelActors(Result);
	RefreshSelection();
}

#pragma endregion

#pragma region Duplication

void UQuickActorActionsWidget::LinearDuplicate()
{
	FVector Step = LinearStep;
	switch (LinearAxis)
	{
	case EQuickLinearAxis::X: Step = FVector(LinearSpacing, 0, 0); break;
	case EQuickLinearAxis::Y: Step = FVector(0, LinearSpacing, 0); break;
	case EQuickLinearAxis::Z: Step = FVector(0, 0, LinearSpacing); break;
	case EQuickLinearAxis::Custom: break;
	}

	if (LinearCopies < 1 || LinearCopies > 1000 || Step.ContainsNaN() || Step.IsNearlyZero())
	{
		DebugHelper::ShowNotifyInfo(TEXT("Use 1-1000 copies and a nonzero linear step."));
		return;
	}

	TArray<FVector> Offsets;
	for (int32 Index = 1; Index <= LinearCopies; ++Index)
	{
		Offsets.Add(Step * Index);
	}
	DuplicateSelection(Offsets);
}

void UQuickActorActionsWidget::GridDuplicate()
{
	if (GridColumns < 1 || GridColumns > 100 || GridRows < 1 || GridRows > 100 || GridColumns * GridRows == 1
		|| !FMath::IsFinite(ColumnSpacing) || !FMath::IsFinite(RowSpacing)
		|| (GridColumns > 1 && FMath::IsNearlyZero(ColumnSpacing))
		|| (GridRows > 1 && FMath::IsNearlyZero(RowSpacing)))
	{
		DebugHelper::ShowNotifyInfo(TEXT("Use 1-100 rows and columns, at least two cells and nonzero spacing on active axes."));
		return;
	}

	FVector ColumnAxis, RowAxis;
	switch (GridPlane)
	{
	case EQuickGridPlane::XY: ColumnAxis = FVector::XAxisVector; RowAxis = FVector::YAxisVector; break;
	case EQuickGridPlane::XZ: ColumnAxis = FVector::XAxisVector; RowAxis = FVector::ZAxisVector; break;
	case EQuickGridPlane::YZ: ColumnAxis = FVector::YAxisVector; RowAxis = FVector::ZAxisVector; break;
	default: return;
	}

	// The selection already occupies the origin of the grid.
	TArray<FVector> Offsets;
	for (int32 Row = 0; Row < GridRows; ++Row)
	{
		for (int32 Column = 0; Column < GridColumns; ++Column)
		{
			if (Row || Column)
			{
				Offsets.Add(ColumnAxis * (Column * ColumnSpacing) + RowAxis * (Row * RowSpacing));
			}
		}
	}
	DuplicateSelection(Offsets);
}

void UQuickActorActionsWidget::DuplicateSelection(const TArray<FVector>& Offsets)
{
	UEditorActorSubsystem* Tools = GetActorTools();
	if (!Tools || bApplyingSelection)
	{
		return;
	}

	const TArray<AActor*> Sources = GetTransformTargets(*Tools);
	if (Sources.IsEmpty())
	{
		return;
	}
	UWorld* World = Sources[0]->GetWorld();
	if (FLevelUtils::IsLevelLocked(World->GetCurrentLevel()))
	{
		DebugHelper::ShowNotifyInfo(TEXT("The destination level is locked."));
		return;
	}

	const int64 Expected = int64(Sources.Num()) * Offsets.Num();
	if (Expected > 100 && DebugHelper::ShowMsgDialog(EAppMsgType::YesNo,
		FString::Printf(TEXT("Create %lld new actors in the current level?"), Expected)) != EAppReturnType::Yes)
	{
		return;
	}

	TGuardValue<bool> Guard(bApplyingSelection, true);
	const FScopedTransaction Transaction(NSLOCTEXT("SuperManager", "DuplicateSelection", "Duplicate Selected Actors"));
	UEditorActorSubsystem::FActorDuplicateParameters Params;
	Params.bTransact = false; // All cells share the outer undo step.
	TArray<AActor*> Copies;
	for (const FVector& Offset : Offsets)
	{
		TArray<AActor*> Batch = Tools->DuplicateActors(Sources, World, Offset, Params);
		if (Batch.IsEmpty())
		{
			break;
		}
		Copies.Append(MoveTemp(Batch));
	}
	if (!Copies.IsEmpty())
	{
		Tools->SetSelectedLevelActors(Copies);
	}
	RefreshSelection();
	DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("Created %d of %lld requested actors."), Copies.Num(), Expected));
}

#pragma endregion

#pragma region Randomization

void UQuickActorActionsWidget::RandomizeActors()
{
	UEditorActorSubsystem* Tools = GetActorTools();
	if (!Tools || bApplyingSelection)
	{
		return;
	}
	if (!bRandomRotation && !bRandomUniformScale && !bRandomLocationOffset)
	{
		DebugHelper::ShowNotifyInfo(TEXT("Enable at least one random transform."));
		return;
	}

	auto ValidRange = [](const FVector& Min, const FVector& Max)
	{
		return !Min.ContainsNaN() && !Max.ContainsNaN() && Min.X <= Max.X && Min.Y <= Max.Y && Min.Z <= Max.Z;
	};
	if ((bRandomRotation && !ValidRange(MinRotationDegrees, MaxRotationDegrees))
		|| (bRandomLocationOffset && !ValidRange(MinLocationOffset, MaxLocationOffset))
		|| (bRandomUniformScale && (ScaleFactorRange.ContainsNaN() || ScaleFactorRange.X <= 0 || ScaleFactorRange.Y < ScaleFactorRange.X)))
	{
		DebugHelper::ShowNotifyInfo(TEXT("Check random ranges. Min must not exceed max and scale factors must be positive."));
		return;
	}

	const TArray<AActor*> Targets = GetTransformTargets(*Tools);
	if (Targets.IsEmpty())
	{
		return;
	}

	// Snapshot world transforms before moving parents so selected children do not get two offsets.
	struct FPendingTransform
	{
		AActor* Actor;
		FTransform Transform;
		int32 Depth;
	};
	TArray<FPendingTransform> Pending;
	for (AActor* Actor : Targets)
	{
		int32 Depth = 0;
		for (AActor* Parent = Actor->GetAttachParentActor(); Parent; Parent = Parent->GetAttachParentActor())
		{
			++Depth;
		}
		FTransform Transform = Actor->GetActorTransform();
		if (bRandomRotation)
		{
			const FVector Degrees = FMath::RandPointInBox(FBox(MinRotationDegrees, MaxRotationDegrees));
			Transform.SetRotation(FQuat::MakeFromEuler(Degrees) * Transform.GetRotation());
		}
		if (bRandomUniformScale)
		{
			Transform.MultiplyScale3D(FVector(FMath::FRandRange(ScaleFactorRange.X, ScaleFactorRange.Y)));
		}
		if (bRandomLocationOffset)
		{
			Transform.AddToTranslation(FMath::RandPointInBox(FBox(MinLocationOffset, MaxLocationOffset)));
		}
		Pending.Add(FPendingTransform{Actor, Transform, Depth});
	}
	Pending.Sort([](const FPendingTransform& A, const FPendingTransform& B) { return A.Depth < B.Depth; });

	const FScopedTransaction Transaction(NSLOCTEXT("SuperManager", "RandomizeActors", "Randomize Actor Transforms"));
	int32 Changed = 0;
	for (const FPendingTransform& Item : Pending)
	{
		AActor* Actor = Item.Actor;
		if (!IsValid(Actor) || !Actor->GetRootComponent() || Actor->GetActorTransform().Equals(Item.Transform))
		{
			continue;
		}
		Actor->Modify();
		Actor->GetRootComponent()->Modify();
		if (Actor->SetActorTransform(Item.Transform, false, nullptr, ETeleportType::TeleportPhysics))
		{
			Actor->PostEditMove(true);
			++Changed;
		}
	}
	GEditor->RedrawLevelEditingViewports();
	DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("Randomized %d actors."), Changed));
}

#pragma endregion

