#include "ActorActions/QuickActorLayoutLibrary.h"

#include "ActorActions/QuickActorActionsWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ExpandableArea.h"
#include "Components/Widget.h"
#include "Components/VerticalBox.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

namespace
{
	bool IsActorWidget(const UWidgetBlueprint* Blueprint)
	{
		return IsValid(Blueprint) && Blueprint->ParentClass
			&& Blueprint->ParentClass->IsChildOf(UQuickActorActionsWidget::StaticClass()) && Blueprint->WidgetTree;
	}

	// Only regroup the original six direct children, never a customized hierarchy.
	const FName FlatControls[] = {
		TEXT("LinearSettingsView"), TEXT("LinearDuplicateButton"),
		TEXT("GridSettingsView"), TEXT("GridDuplicateButton"),
		TEXT("RandomSettingsView"), TEXT("RandomizeButton")
	};

	UVerticalBox* GetUpgradeTarget(const UWidgetTree& Tree)
	{
		if (!Tree.RootWidget || Tree.RootWidget->GetName() != TEXT("QuickActorActionsScroll")
			|| !Tree.FindWidget(TEXT("SelectionSection")) || Tree.FindWidget(TEXT("DuplicationSection")) || Tree.FindWidget(TEXT("RandomizeSection")))
		{
			return nullptr;
		}
		UVerticalBox* Main = Cast<UVerticalBox>(Tree.FindWidget(TEXT("QuickActorActionsContent")));
		UWidget* Existing = Tree.FindWidget(TEXT("ActorTransformSections"));
		if (!Existing)
		{
			return Main;
		}

		UVerticalBox* Flat = Cast<UVerticalBox>(Existing);
		if (!Main || !Flat || Flat->GetParent() != Main || Flat->GetChildrenCount() != UE_ARRAY_COUNT(FlatControls))
		{
			return nullptr;
		}
		for (int32 Index = 0; Index < Flat->GetChildrenCount(); ++Index)
		{
			if (Flat->GetChildAt(Index)->GetFName() != FlatControls[Index])
			{
				return nullptr;
			}
		}
		return Flat;
	}

	// BindWidgetOptional lets the empty Blueprint compile before the script runs.
	// Once a layout exists, all native controls must be present and correctly typed.
	bool HasRequiredControls(const UWidgetTree& Tree)
	{
		for (TFieldIterator<FObjectPropertyBase> It(UQuickActorActionsWidget::StaticClass(), EFieldIterationFlags::None); It; ++It)
		{
			if (It->HasMetaData(TEXT("BindWidgetOptional")))
			{
				const UWidget* Control = Tree.FindWidget(It->GetFName());
				if (!Control || !Control->IsA(It->PropertyClass))
				{
					UE_LOG(LogTemp, Error, TEXT("Missing or incompatible Quick Actor Actions control: %s"), *It->GetName());
					return false;
				}
			}
		}
		return true;
	}
}

FString UQuickActorLayoutLibrary::CheckLayout(UWidgetBlueprint* Blueprint)
{
	if (!IsActorWidget(Blueprint))
	{
		return TEXT("Expected a Widget Blueprint derived from QuickActorActionsWidget.");
	}
	UVerticalBox* Target = GetUpgradeTarget(*Blueprint->WidgetTree);
	if (Blueprint->WidgetTree->RootWidget && !Target)
	{
		return Blueprint->WidgetTree->RootWidget->GetName() == TEXT("QuickActorActionsScroll")
			&& Blueprint->WidgetTree->FindWidget(TEXT("DuplicationSection"))
			&& Blueprint->WidgetTree->FindWidget(TEXT("RandomizeSection")) && HasRequiredControls(*Blueprint->WidgetTree)
			? TEXT("Installed") : TEXT("The Designer already has a layout. No changes made.");
	}
	if (Blueprint->GetOutermost()->IsDirty())
	{
		return TEXT("Save the Widget Blueprint before generating its layout.");
	}
	if (!Target)
	{
		return TEXT("Ready");
	}
	if (Target->GetName() == TEXT("ActorTransformSections"))
	{
		return HasRequiredControls(*Blueprint->WidgetTree) ? TEXT("Regroup") : TEXT("Incomplete layout. No changes made.");
	}
	return TEXT("Upgrade");
}

UWidget* UQuickActorLayoutLibrary::CreateControl(UWidgetBlueprint* Blueprint, TSubclassOf<UWidget> ControlClass, FName ControlName)
{
	if (!IsActorWidget(Blueprint) || (Blueprint->WidgetTree->RootWidget && !GetUpgradeTarget(*Blueprint->WidgetTree))
		|| !ControlClass || ControlName.IsNone()
		|| ControlClass->HasAnyClassFlags(CLASS_Abstract) || ControlClass->IsChildOf(UUserWidget::StaticClass()))
	{
		return nullptr;
	}

	UWidgetTree* Tree = Blueprint->WidgetTree;
	if (StaticFindObjectFast(UObject::StaticClass(), Tree, ControlName) || Blueprint->WidgetVariableNameToGuidMap.Contains(ControlName))
	{
		return nullptr;
	}
	UWidget* Control = Tree->ConstructWidget<UWidget>(ControlClass, ControlName);
	if (Control)
	{
		// Only the controls used by the native callbacks need Blueprint variables.
		const FProperty* Property = UQuickActorActionsWidget::StaticClass()->FindPropertyByName(ControlName);
		Control->bIsVariable = Property && Property->HasMetaData(TEXT("BindWidgetOptional"));
	}
	return Control;
}

void UQuickActorLayoutLibrary::SetSectionContent(UExpandableArea* Section, UWidget* Header, UWidget* Body)
{
	if (Section && Header && Body)
	{
		Section->SetContentForSlot(TEXT("Header"), Header);
		Section->SetContentForSlot(TEXT("Body"), Body);
	}
}

bool UQuickActorLayoutLibrary::InstallLayout(UWidgetBlueprint* Blueprint, UWidget* Root)
{
	if (!IsActorWidget(Blueprint) || !Root || Root->GetOuter() != Blueprint->WidgetTree.Get())
	{
		return false;
	}
	UVerticalBox* Target = GetUpgradeTarget(*Blueprint->WidgetTree);
	const bool bRegroup = Target && Target->GetName() == TEXT("ActorTransformSections");
	const FName ExpectedRoot = bRegroup ? TEXT("ActorTransformGroups")
		: Target ? TEXT("ActorTransformSections") : TEXT("QuickActorActionsScroll");
	if (Root->GetFName() != ExpectedRoot || (!Target && Blueprint->WidgetTree->RootWidget))
	{
		return false;
	}

	// Update the Designer's variable GUIDs just like dropping widgets into the hierarchy.
	Blueprint->Modify();
	Blueprint->WidgetTree->Modify();
	if (Target)
	{
		Target->Modify();
		if (!Target->AddChildToVerticalBox(Root))
		{
			return false;
		}
	}
	else
	{
		Blueprint->WidgetTree->RootWidget = Root;
	}
	if (!HasRequiredControls(*Blueprint->WidgetTree))
	{
		if (Target)
		{
			Target->RemoveChild(Root);
		}
		else
		{
			Blueprint->WidgetTree->RootWidget = nullptr;
		}
		return false;
	}
	if (bRegroup)
	{
		UVerticalBox* Duplication = Cast<UVerticalBox>(Blueprint->WidgetTree->FindWidget(TEXT("DuplicationBody")));
		UVerticalBox* Randomize = Cast<UVerticalBox>(Blueprint->WidgetTree->FindWidget(TEXT("RandomizeBody")));
		if (!Duplication || !Randomize)
		{
			Target->RemoveChild(Root);
			return false;
		}

		// Reparent existing controls with their slot settings and Blueprint GUIDs intact.
		for (const FName& Name : FlatControls)
		{
			UWidget* Control = Blueprint->WidgetTree->FindWidget(Name);
			Control->Modify();
			UVerticalBox* Body = Name == TEXT("RandomSettingsView") || Name == TEXT("RandomizeButton")
				? Randomize : Duplication;
			Body->AddChild(Control, Control->Slot);
			if (Name == TEXT("GridDuplicateButton"))
			{
				Control->SetToolTipText(NSLOCTEXT("SuperManager", "GridPlaneTip",
					"Repeat in the selected grid plane. The original occupies the first cell."));
			}
		}
	}
	Blueprint->WidgetTree->ForEachWidget([Blueprint](UWidget* Control)
	{
		if (!Blueprint->WidgetVariableNameToGuidMap.Contains(Control->GetFName()))
		{
			Blueprint->OnVariableAdded(Control->GetFName());
		}
	});
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return Blueprint->Status == BS_UpToDate || Blueprint->Status == BS_UpToDateWithWarnings;
}
