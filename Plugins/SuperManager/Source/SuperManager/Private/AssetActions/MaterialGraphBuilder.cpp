#include "AssetActions/MaterialGraphBuilder.h"

#include "AssetActions/MaterialTextureParser.h"
#include "Engine/Texture2D.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "ScopedTransaction.h"

FMaterialGraphBuilder::FMaterialGraphBuilder(const FMaterialTextureSet& Textures)
{
	// An empty output selects RGB. All three ORM channels share one sample.
	Samples = {
		{ Textures.BaseColor, {}, { { TEXT(""), MP_BaseColor } } },
		{ Textures.Metallic, TC_Masks, { { TEXT("R"), MP_Metallic } } },
		{ Textures.Roughness, TC_Masks, { { TEXT("R"), MP_Roughness } } },
		{ Textures.Normal, TC_Normalmap, { { TEXT(""), MP_Normal } } },
		{ Textures.AmbientOcclusion, TC_Masks, { { TEXT("R"), MP_AmbientOcclusion } } },
		{ Textures.ORM, TC_Masks, { { TEXT("R"), MP_AmbientOcclusion }, { TEXT("G"), MP_Roughness }, { TEXT("B"), MP_Metallic } } }
	};
	Samples.RemoveAll([](const FTextureSample& Binding) { return !Binding.Texture; });
}

bool FMaterialGraphBuilder::FTextureSample::NeedsTextureUpdate() const
{
	return Compression.IsSet() && (Texture->SRGB || Texture->CompressionSettings != Compression.GetValue());
}

FString FMaterialGraphBuilder::DescribeTextureChanges() const
{
	FString Changes;
	for (const FTextureSample& Binding : Samples)
	{
		if (Binding.NeedsTextureUpdate())
		{
			const TCHAR* Setting = Binding.Compression.GetValue() == TC_Normalmap ? TEXT("Normalmap") : TEXT("Masks");
			Changes += FString::Printf(TEXT("\n%s -> %s"), *Binding.Texture->GetPathName(), Setting);
		}
	}
	return Changes;
}

bool FMaterialGraphBuilder::ConnectTextureSamples(UMaterial& Material) const
{
	TMap<UMaterialExpressionTextureSample*, TextureCompressionSettings> PendingUpdates;
	int32																NodeY = -300;
	for (const FTextureSample& Binding : Samples)
	{
		UMaterialExpressionTextureSample* Sample = Cast<UMaterialExpressionTextureSample>(UMaterialEditingLibrary::CreateMaterialExpressionEx(
			&Material, nullptr, UMaterialExpressionTextureSample::StaticClass(), Binding.Texture, -500, NodeY
		));
		NodeY += 300;
		for (const FChannelConnection& Connection : Binding.Connections)
		{
			if (!Sample || !UMaterialEditingLibrary::ConnectMaterialProperty(Sample, Connection.Output, Connection.Input))
			{
				UE_LOG(LogTemp, Warning, TEXT("Failed to connect %s."), *Binding.Texture->GetPathName());
				return false;
			}
		}
		if (Binding.NeedsTextureUpdate())
		{
			PendingUpdates.Add(Sample, Binding.Compression.GetValue());
		}
	}

	// Only modify shared textures once every connection has succeeded.
	for (const auto& Update : PendingUpdates)
	{
		UTexture* Texture = Update.Key->Texture;
		Texture->Modify();
		Texture->SRGB = false;
		Texture->CompressionSettings = Update.Value;
		Texture->PostEditChange();
		Update.Key->AutoSetSampleType();
	}
	return true;
}

bool FMaterialGraphBuilder::Build(UMaterial& Material) const
{
	if (Samples.IsEmpty())
	{
		return false;
	}

	const FScopedTransaction Transaction(NSLOCTEXT("SuperManager", "BuildMaterialGraph", "Build Material from Textures"));
	Material.Modify();

	// Keep the original nodes and root connections intact for rollback.
	FMaterialExpressionCollection& Graph = Material.GetExpressionCollection();
	FMaterialExpressionCollection  PreviousGraph = MoveTemp(Graph);
	Graph = FMaterialExpressionCollection();
	TMap<FExpressionInput*, FExpressionInput> PreviousInputs;
	for (int32 Index = 0; Index < MP_MAX; ++Index)
	{
		if (FExpressionInput* Input = Material.GetExpressionInputForProperty(static_cast<EMaterialProperty>(Index)))
		{
			PreviousInputs.Add(Input, *Input);
			*Input = FExpressionInput();
		}
	}

	if (!ConnectTextureSamples(Material))
	{
		Graph = MoveTemp(PreviousGraph);
		for (const auto& Entry : PreviousInputs)
		{
			*Entry.Key = Entry.Value;
		}
		return false;
	}

	Material.BuildEditorParameterList();
	UMaterialEditingLibrary::RecompileMaterial(&Material);
	return true;
}
