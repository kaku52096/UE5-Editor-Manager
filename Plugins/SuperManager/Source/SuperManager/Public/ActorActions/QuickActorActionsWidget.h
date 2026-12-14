#pragma once

#include "CoreMinimal.h"
#include "EditorUtilityWidget.h"
#include "QuickActorActionsWidget.generated.h"

class UButton;
class UDetailsView;
class UComboBoxString;
class UEditableTextBox;
class UTextBlock;
enum class EActorMatchRule : uint8;

UENUM()
enum class EQuickLinearAxis : uint8
{
	X,
	Y,
	Z,
	Custom
};

UENUM()
enum class EQuickGridPlane : uint8
{
	XY,
	XZ,
	YZ
};

UCLASS()
class SUPERMANAGER_API UQuickActorActionsWidget : public UEditorUtilityWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
#pragma region SelectionWidgets

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SelectedCountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReferenceCountText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UComboBoxString> SelectionModeCombo;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UEditableTextBox> NameInput;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> SelectByNameButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CaptureReferencesButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ClearReferencesButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> SelectSameMeshButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> SelectSameMaterialButton;

#pragma endregion

#pragma region SelectionActions

	UFUNCTION()
	void SelectByName();

	UFUNCTION()
	void SelectSameMesh();

	UFUNCTION()
	void SelectSameMaterial();

	UFUNCTION()
	void CaptureReferences();

	UFUNCTION()
	void ClearReferences();

	void ApplySelection(EActorMatchRule Rule);
	void HandleActorSelectionChanged(UObject* Selection);
	void HandleMapChange(uint32 Flags);
	void HandleActorDeleted(AActor* Actor);
	void RefreshSelection(bool bForceName = false);
	void RefreshReferenceCount();

	TArray<TWeakObjectPtr<AActor>> PreviousSelection;
	TArray<TWeakObjectPtr<AActor>> References;
	bool bReferencesPinned = false;
	bool bApplyingSelection = false;

#pragma endregion

#pragma region ActorTransforms

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UDetailsView> LinearSettingsView;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> LinearDuplicateButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UDetailsView> GridSettingsView;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> GridDuplicateButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UDetailsView> RandomSettingsView;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> RandomizeButton;

	UPROPERTY(EditAnywhere, Category = "Linear")
	EQuickLinearAxis LinearAxis = EQuickLinearAxis::X;

	/** Number of additional copies per selected actor. */
	UPROPERTY(EditAnywhere, Category = "Linear", meta = (ClampMin = "1", ClampMax = "1000"))
	int32 LinearCopies = 3;

	/** Signed distance in centimeters along the selected world axis. */
	UPROPERTY(EditAnywhere, Category = "Linear", meta = (EditCondition = "LinearAxis != EQuickLinearAxis::Custom", EditConditionHides))
	double LinearSpacing = 300.0;

	/** Custom world-space offset between consecutive copies in centimeters. */
	UPROPERTY(EditAnywhere, Category = "Linear", meta = (EditCondition = "LinearAxis == EQuickLinearAxis::Custom", EditConditionHides, DisplayName = "Custom Step"))
	FVector LinearStep = FVector(300, 0, 0);

	/** First axis controls columns, second axis controls rows. */
	UPROPERTY(EditAnywhere, Category = "Grid", meta = (DisplayName = "Grid Plane"))
	EQuickGridPlane GridPlane = EQuickGridPlane::XY;

	/** The original selection occupies the first cell. */
	UPROPERTY(EditAnywhere, Category = "Grid", meta = (ClampMin = "1", ClampMax = "100"))
	int32 GridColumns = 3;

	/** Rows along the second axis, including the first row. */
	UPROPERTY(EditAnywhere, Category = "Grid", meta = (ClampMin = "1", ClampMax = "100"))
	int32 GridRows = 3;

	/** Signed distance between columns in centimeters. */
	UPROPERTY(EditAnywhere, Category = "Grid")
	double ColumnSpacing = 300.0;

	/** Signed distance between rows in centimeters. */
	UPROPERTY(EditAnywhere, Category = "Grid")
	double RowSpacing = 300.0;

	// NoCategory shows these rows directly under the Randomize expander.
	UPROPERTY(EditAnywhere, Category = "NoCategory")
	bool bRandomRotation = true;

	/** World rotation offset in degrees. X = roll, Y = pitch, Z = yaw. */
	UPROPERTY(EditAnywhere, Category = "NoCategory", meta = (EditCondition = "bRandomRotation"))
	FVector MinRotationDegrees = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "NoCategory", meta = (EditCondition = "bRandomRotation"))
	FVector MaxRotationDegrees = FVector(0, 0, 360);

	UPROPERTY(EditAnywhere, Category = "NoCategory")
	bool bRandomUniformScale = false;

	/** Multiply all three scale axes by one factor, from X (min) to Y (max). */
	UPROPERTY(EditAnywhere, Category = "NoCategory", meta = (EditCondition = "bRandomUniformScale"))
	FVector2D ScaleFactorRange = FVector2D(0.8, 1.2);

	UPROPERTY(EditAnywhere, Category = "NoCategory")
	bool bRandomLocationOffset = false;

	UPROPERTY(EditAnywhere, Category = "NoCategory", meta = (EditCondition = "bRandomLocationOffset"))
	FVector MinLocationOffset = FVector(-50, -50, 0);

	UPROPERTY(EditAnywhere, Category = "NoCategory", meta = (EditCondition = "bRandomLocationOffset"))
	FVector MaxLocationOffset = FVector(50, 50, 0);

	UFUNCTION()
	void LinearDuplicate();

	UFUNCTION()
	void GridDuplicate();

	UFUNCTION()
	void RandomizeActors();

	void DuplicateSelection(const TArray<FVector>& Offsets);

#pragma endregion
};
