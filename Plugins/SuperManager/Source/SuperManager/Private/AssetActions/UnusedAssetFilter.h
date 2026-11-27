#pragma once

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/World.h"

namespace SuperManager
{
	inline bool IsUnusedAssetCandidate(const FAssetData& AssetData, const IAssetRegistry& AssetRegistry)
	{
		if (!AssetData.IsUAsset()
			|| AssetData.IsRedirector()
			|| AssetData.AssetClassPath == UWorld::StaticClass()->GetClassPathName())
		{
			return false;
		}

		// A failed lookup leaves the asset's reference status unknown.
		TArray<FAssetIdentifier> Referencers;
		return AssetRegistry.GetReferencers(FAssetIdentifier(AssetData.PackageName), Referencers)
			&& Referencers.IsEmpty();
	}
}
