#pragma once

#include "CoreMinimal.h"
#include "Engine/TextureDefines.h"
#include "SceneTypes.h"

class UMaterial;
class UTexture2D;
struct FMaterialTextureSet;

// A short-lived build plan. Inspect the source texture changes before calling Build().
class FMaterialGraphBuilder
{
public:
	explicit FMaterialGraphBuilder(const FMaterialTextureSet& Textures);

	FString DescribeTextureChanges() const;
	bool	Build(UMaterial& Material) const;

private:
	struct FChannelConnection
	{
		const TCHAR*	  Output;
		EMaterialProperty Input;
	};

	struct FTextureSample
	{
		UTexture2D*							  Texture;
		TOptional<TextureCompressionSettings> Compression;
		TArray<FChannelConnection>			  Connections;

		bool NeedsTextureUpdate() const;
	};

	bool ConnectTextureSamples(UMaterial& Material) const;

	TArray<FTextureSample> Samples;
};
