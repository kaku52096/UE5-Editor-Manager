#pragma once

#include "CoreMinimal.h"
#include "AssetActions/ChannelPackingType.h"
#include "AssetRegistry/AssetData.h"

class UTexture2D;

// Borrow the caller's naming rules only for the duration of Parse().
struct FMaterialTexturePatterns
{
	TConstArrayView<FString> BaseColor;
	TConstArrayView<FString> Metallic;
	TConstArrayView<FString> Roughness;
	TConstArrayView<FString> Normal;
	TConstArrayView<FString> AmbientOcclusion;
	TConstArrayView<FString> ORM;
};

// Only the textures selected for the effective packing mode reach the graph builder.
struct FMaterialTextureSet
{
	UTexture2D* BaseColor = nullptr;
	UTexture2D* Metallic = nullptr;
	UTexture2D* Roughness = nullptr;
	UTexture2D* Normal = nullptr;
	UTexture2D* AmbientOcclusion = nullptr;
	UTexture2D* ORM = nullptr;
};

struct FParsedMaterialTextures
{
	// Empty slots have no matching asset or were excluded by the packing mode.
	FAssetData BaseColor;
	FAssetData Metallic;
	FAssetData Roughness;
	FAssetData Normal;
	FAssetData AmbientOcclusion;
	FAssetData ORM;

	TArray<FString>		SkippedTextures;
	FString				FolderPath;
	FString				SuggestedName;
	FString				PackingHint;
	EChannelPackingType EffectivePacking = EChannelPackingType::None;
	bool				bPackingMismatch = false;
	int32				NumNonTextures = 0;
	int32				NumTextures = 0;
	int32				NumMatched = 0;
};

class FMaterialTextureParser
{
public:
	// Preview and creation both start with the current selection's metadata.
	static FParsedMaterialTextures Parse(
		TConstArrayView<FAssetData> Assets, const FMaterialTexturePatterns& Patterns,
		EChannelPackingType Requested
	);

	// Load only the resolved inputs. A failed load must not produce a partial graph.
	static bool LoadTextures(const FParsedMaterialTextures& Parsed, FMaterialTextureSet& OutTextures, FString& OutFailedPath);
};
