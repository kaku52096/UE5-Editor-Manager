#include "AssetActions/MaterialTextureParser.h"

#include "Engine/Texture2D.h"

namespace
{
	struct FMaterialTextureRule
	{
		TConstArrayView<FString>	   Patterns;
		FAssetData&					   Asset;
		TOptional<EChannelPackingType> Packing;
		TOptional<FString>			   MaterialStem;

		bool SupportsPacking(EChannelPackingType Effective) const
		{
			return !Packing.IsSet() || Packing.GetValue() == Effective;
		}
	};

	// Cut at the matched usage, keeping variants like "02_red" but dropping "_nor_gl_2k".
	FString ExtractMaterialStem(const FString& TextureName, int32 UsageIndex)
	{
		if (TextureName.StartsWith(TEXT("T_")) && UsageIndex <= 2)
		{
			return FString();
		}
		FString Stem = TextureName.Left(UsageIndex);
		Stem.RemoveFromStart(TEXT("T_"));
		Stem.RemoveFromEnd(TEXT("_"));

		// Some exporters put the resolution before the usage, e.g. T_Brick_4K_ORM.
		int32 Separator;
		if (Stem.EndsWith(TEXT("K")) && Stem.FindLastChar(TEXT('_'), Separator))
		{
			const FString Size = Stem.Mid(Separator + 1, Stem.Len() - Separator - 2);
			if (!Size.IsEmpty() && Size.IsNumeric())
			{
				Stem.LeftInline(Separator);
			}
		}
		return Stem;
	}

	FMaterialTextureRule* MatchTexture(const FString& Name, TArrayView<FMaterialTextureRule> Rules)
	{
		// Prefer the last usage token, e.g. T_Metal_Plate_ORM_2K. Ignore empty user entries.
		FMaterialTextureRule* Match = nullptr;
		int32				  BestIndex = INDEX_NONE;
		for (FMaterialTextureRule& Rule : Rules)
		{
			for (const FString& Pattern : Rule.Patterns)
			{
				if (Pattern.IsEmpty())
				{
					continue;
				}

				const int32 Index = Name.Find(Pattern, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
				const int32 End = Index + Pattern.Len();
				if (Index > BestIndex && (End == Name.Len() || Name[End] == TEXT('_')))
				{
					BestIndex = Index;
					Match = &Rule;
				}
			}
		}
		if (Match)
		{
			// Two sets may compete for the same input. An empty stem marks ambiguity.
			const FString Stem = ExtractMaterialStem(Name, BestIndex);
			if (!Match->MaterialStem.IsSet())
			{
				Match->MaterialStem = Stem;
			}
			else if (!Match->MaterialStem->Equals(Stem, ESearchCase::IgnoreCase))
			{
				Match->MaterialStem->Reset();
			}
		}
		return Match;
	}

	FString GetAutoMaterialName(TConstArrayView<FMaterialTextureRule> Rules, EChannelPackingType Effective)
	{
		FString Stem;
		for (const FMaterialTextureRule& Rule : Rules)
		{
			if (!Rule.MaterialStem.IsSet() || !Rule.SupportsPacking(Effective))
			{
				continue;
			}

			// Never choose an overwrite target arbitrarily from unrelated texture sets.
			const FString& Candidate = Rule.MaterialStem.GetValue();
			if (Candidate.IsEmpty() || (!Stem.IsEmpty() && !Stem.Equals(Candidate, ESearchCase::IgnoreCase)))
			{
				return FString();
			}
			Stem = Candidate;
		}
		return Stem.IsEmpty() ? FString() : TEXT("M_") + Stem;
	}

	struct FPackingSelection
	{
		bool bHasORM = false;
		bool bHasSeparate = false;
		bool bHasShared = false;

		void Add(const FMaterialTextureRule& Rule)
		{
			bHasORM |= Rule.Packing == EChannelPackingType::ORM;
			bHasSeparate |= Rule.Packing == EChannelPackingType::None;
			bHasShared |= !Rule.Packing.IsSet();
		}

		EChannelPackingType Resolve(EChannelPackingType Requested) const
		{
			// A mismatch requires confirmation before the suggested mode can be used.
			if (Requested != EChannelPackingType::Auto && !IsMismatch(Requested))
			{
				return Requested;
			}
			return bHasORM ? EChannelPackingType::ORM : EChannelPackingType::None;
		}

		bool IsMismatch(EChannelPackingType Requested) const
		{
			return (Requested == EChannelPackingType::None && bHasORM && !bHasSeparate)
				|| (Requested == EChannelPackingType::ORM && bHasSeparate && !bHasORM);
		}

		FString GetHint(EChannelPackingType Requested) const
		{
			if (!bHasORM && !bHasSeparate)
			{
				return bHasShared ? TEXT("Either mode works") : TEXT("No matching maps");
			}
			if (IsMismatch(Requested))
			{
				return bHasORM ? TEXT("Use ORM or Auto") : TEXT("Use None or Auto");
			}
			const bool bUseORM = Resolve(Requested) == EChannelPackingType::ORM;
			if (bHasORM && bHasSeparate)
			{
				return bUseORM ? TEXT("Mixed: using ORM") : TEXT("Mixed: skipping ORM");
			}
			return bUseORM ? TEXT("Using ORM") : TEXT("Using separate maps");
		}
	};
} // namespace

FParsedMaterialTextures FMaterialTextureParser::Parse(
	TConstArrayView<FAssetData> Assets, const FMaterialTexturePatterns& Patterns,
	EChannelPackingType Requested
)
{
	FParsedMaterialTextures Result;
	FMaterialTextureRule	Rules[] = {
		   { Patterns.BaseColor, Result.BaseColor, {} },
		   { Patterns.Metallic, Result.Metallic, EChannelPackingType::None },
		   { Patterns.Roughness, Result.Roughness, EChannelPackingType::None },
		   { Patterns.Normal, Result.Normal, {} },
		   { Patterns.AmbientOcclusion, Result.AmbientOcclusion, EChannelPackingType::None },
		   { Patterns.ORM, Result.ORM, EChannelPackingType::ORM }
	};

	FPackingSelection Selection;
	for (const FAssetData& Asset : Assets)
	{
		if (!Asset.IsInstanceOf<UTexture2D>())
		{
			++Result.NumNonTextures;
			continue;
		}

		if (Result.NumTextures == 0)
		{
			Result.FolderPath = Asset.PackagePath.ToString();
		}
		++Result.NumTextures;

		// Check the stem even for duplicate inputs so the preview and creation agree.
		FMaterialTextureRule* Rule = MatchTexture(Asset.AssetName.ToString(), Rules);
		if (!Rule || Rule->Asset.IsValid())
		{
			const TCHAR* Reason = Rule ? TEXT("input already assigned") : TEXT("unknown name");
			Result.SkippedTextures.Add(FString::Printf(TEXT("Skipped %s (%s)."), *Asset.GetObjectPathString(), Reason));
			continue;
		}
		Rule->Asset = Asset;
		Selection.Add(*Rule);
	}

	Result.EffectivePacking = Selection.Resolve(Requested);
	Result.bPackingMismatch = Selection.IsMismatch(Requested);
	Result.PackingHint = Result.NumTextures ? Selection.GetHint(Requested) : TEXT("Select textures");
	Result.SuggestedName = GetAutoMaterialName(Rules, Result.EffectivePacking);
	for (FMaterialTextureRule& Rule : Rules)
	{
		if (!Rule.Asset.IsValid())
		{
			continue;
		}
		if (!Rule.SupportsPacking(Result.EffectivePacking))
		{
			Result.SkippedTextures.Add(FString::Printf(TEXT("Skipped %s (different packing mode)."), *Rule.Asset.GetObjectPathString()));
			Rule.Asset = FAssetData();
			continue;
		}
		++Result.NumMatched;
	}
	return Result;
}

bool FMaterialTextureParser::LoadTextures(const FParsedMaterialTextures& Parsed, FMaterialTextureSet& OutTextures, FString& OutFailedPath)
{
	OutFailedPath.Reset();
	auto Load = [&OutFailedPath](const FAssetData& Asset, UTexture2D*& Texture) {
		if (!Asset.IsValid())
		{
			return true;
		}

		Texture = Cast<UTexture2D>(Asset.GetAsset());
		if (!Texture)
		{
			OutFailedPath = Asset.GetObjectPathString();
			return false;
		}
		return true;
	};

	FMaterialTextureSet Loaded;
	if (!Load(Parsed.BaseColor, Loaded.BaseColor)
		|| !Load(Parsed.Metallic, Loaded.Metallic)
		|| !Load(Parsed.Roughness, Loaded.Roughness)
		|| !Load(Parsed.Normal, Loaded.Normal)
		|| !Load(Parsed.AmbientOcclusion, Loaded.AmbientOcclusion)
		|| !Load(Parsed.ORM, Loaded.ORM))
	{
		return false;
	}

	OutTextures = Loaded;
	return true;
}
