// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EditorUtilityWidget.h"
#include "QuickMaterialCreationWidget.generated.h"

class UMaterial;
class UTexture2D;
struct FAssetData;

UENUM(BlueprintType)
enum class EChannelPackingType : uint8
{
	None UMETA(DisplayName = "None", ToolTip = "Use separate AO, Roughness and Metallic textures."),
	ORM	 UMETA(DisplayName = "ORM", ToolTip = "R: Ambient Occlusion, G: Roughness, B: Metallic"),
	Auto UMETA(DisplayName = "Auto", ToolTip = "Use ORM when a packed texture is selected, otherwise use separate maps.")
};

UCLASS()
class SUPERMANAGER_API UQuickMaterialCreationWidget : public UEditorUtilityWidget
{
	GENERATED_BODY()

public:
#pragma region SupportedTextureNames

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Supported Texture Names")
	TArray<FString> BaseColorArray = {
		TEXT("_BaseColor"),
		TEXT("_Albedo"),
		TEXT("_Diffuse"),
		TEXT("_diff")
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Supported Texture Names")
	TArray<FString> MetallicArray = {
		TEXT("_Metallic"),
		TEXT("_metal")
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Supported Texture Names")
	TArray<FString> RoughnessArray = {
		TEXT("_Roughness"),
		TEXT("_RoughnessMap"),
		TEXT("_rough")
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Supported Texture Names")
	TArray<FString> NormalArray = {
		TEXT("_Normal"),
		TEXT("_NormalMap"),
		TEXT("_nor")
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Supported Texture Names")
	TArray<FString> AmbientOcclusionArray = {
		TEXT("_AmbientOcclusion"),
		TEXT("_AmbientOcclusionMap"),
		TEXT("_AO")
	};

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Supported Texture Names")
	TArray<FString> ORMArray = {
		TEXT("_ORM"),
		TEXT("_ARM"),
		TEXT("_OcclusionRoughnessMetallic")
	};

#pragma endregion

#pragma region QuickMaterialCreationCore

	UFUNCTION(BlueprintCallable)
	void CreateMaterialFromSelectedTextures();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CreateMaterialFromSelectedTextures")
	bool bCustomMaterialName = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CreateMaterialFromSelectedTextures", meta = (EditCondition = "bCustomMaterialName", EditConditionHides))
	FString MaterialName = TEXT("M_");

	/** Derived from the selected textures without changing the user's custom name. */
	UPROPERTY(VisibleAnywhere, Transient, Category = "CreateMaterialFromSelectedTextures", meta = (EditCondition = "!bCustomMaterialName", EditConditionHides, DisplayName = "Material Name"))
	FString AutoMaterialName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CreateMaterialFromSelectedTextures")
	EChannelPackingType ChannelPackingType = EChannelPackingType::Auto;

	/** The current Content Browser selection, interpreted using Supported Texture Names. */
	UPROPERTY(VisibleAnywhere, Transient, Category = "CreateMaterialFromSelectedTextures", meta = (DisplayName = "Packing Hint"))
	FString PackingHint;

private:
	bool ProcessSelectedData(const TArray<FAssetData>& SelectedAssets, TArray<UTexture2D*>& OutTextures, FString& OutFolderPath) const;
	bool ResolveMaterialTarget(const FString& MaterialPath, UMaterial*& OutMaterial) const;

#pragma endregion

#pragma region ChannelPacking
protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

private:
	void			OnAssetSelectionChanged(const TArray<FAssetData>& SelectedAssets, bool bIsPrimaryBrowser);
	void			UpdateSelectionPreview(const TArray<FAssetData>& SelectedAssets);
	FDelegateHandle SelectionChangedHandle;
#pragma endregion
};
