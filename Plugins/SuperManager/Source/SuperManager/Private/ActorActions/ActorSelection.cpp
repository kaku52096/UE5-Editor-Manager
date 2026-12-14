#include "ActorActions/ActorSelection.h"

#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

#pragma region ActorNames

namespace
{
	// GetActorLabel(true) can initialize an empty label on the actor while scanning the level.
	FString ReadLabel(const AActor& Actor)
	{
		const FString& Label = Actor.GetActorLabel(false);
		if (!Label.IsEmpty())
		{
			return Label;
		}
		FString DefaultLabel = Actor.GetDefaultActorLabel();
		const FName Name = Actor.GetFName();
		if (!FActorSpawnUtils::IsGloballyUniqueName(Name) && Name.GetNumber() != NAME_NO_NUMBER_INTERNAL)
		{
			DefaultLabel.AppendInt(NAME_INTERNAL_TO_EXTERNAL(Name.GetNumber()));
		}
		return DefaultLabel;
	}

	bool IsSeparator(TCHAR Character)
	{
		return Character == TEXT('_') || Character == TEXT('-') || FChar::IsWhitespace(Character);
	}

	FString LabelStem(const AActor& Actor)
	{
		FString Label = ReadLabel(Actor).TrimStartAndEnd();
		int32 End = Label.Len();
		while (End && FChar::IsDigit(Label[End - 1]))
		{
			--End;
		}
		while (End && IsSeparator(Label[End - 1]))
		{
			--End;
		}
		return Label.Left(End);
	}
}

FString FActorSelection::InferName(TConstArrayView<AActor*> Actors)
{
	FString Prefix;
	bool bFirst = true;
	for (const AActor* Actor : Actors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		const FString Label = LabelStem(*Actor);
		if (bFirst)
		{
			Prefix = Label;
			bFirst = false;
			continue;
		}

		int32 Shared = 0;
		while (Shared < Prefix.Len() && Shared < Label.Len()
			&& FChar::ToLower(Prefix[Shared]) == FChar::ToLower(Label[Shared]))
		{
			++Shared;
		}
		if (!Shared)
		{
			return FString();
		}
		Prefix.LeftInline(Shared);
	}

	while (!Prefix.IsEmpty() && IsSeparator(Prefix[Prefix.Len() - 1]))
	{
		Prefix.LeftChopInline(1);
	}

	// A shared asset prefix alone would match most of the level.
	if ((Actors.Num() > 1 && Prefix.Len() < 2) || Prefix.Equals(TEXT("SM"), ESearchCase::IgnoreCase)
		|| Prefix.Equals(TEXT("BP"), ESearchCase::IgnoreCase) || Prefix.Equals(TEXT("SK"), ESearchCase::IgnoreCase))
	{
		return FString();
	}
	return Prefix;
}

#pragma endregion

#pragma region MatchConditions

namespace
{
	// Visit each non-null asset, stopping as soon as the predicate matches.
	template <typename Predicate>
	bool VisitAssets(AActor& Actor, EActorMatchRule Rule, Predicate Visit)
	{
		TInlineComponentArray<UMeshComponent*> Components(&Actor);
		for (UMeshComponent* Component : Components)
		{
			if (!IsValid(Component))
			{
				continue;
			}
			if (Rule == EActorMatchRule::SameMesh)
			{
				const UStaticMeshComponent* StaticComponent = Cast<UStaticMeshComponent>(Component);
				UStaticMesh* Mesh = StaticComponent ? StaticComponent->GetStaticMesh().Get() : nullptr;
				if (IsValid(Mesh) && Visit(Mesh))
				{
					return true;
				}
				continue;
			}

			// Compare the effective material in each slot, including component overrides.
			const int32 Count = Component->GetNumMaterials();
			for (int32 Slot = 0; Slot < Count; ++Slot)
			{
				UMaterialInterface* Material = Component->GetMaterial(Slot);
				if (IsValid(Material) && Visit(Material))
				{
					return true;
				}
			}
		}
		return false;
	}
}

TArray<AActor*> FActorSelection::FindMatches(EActorMatchRule Rule, TConstArrayView<AActor*> Candidates,
	TConstArrayView<AActor*> References, const FString& Keyword)
{
	TArray<AActor*> Matches;
	if (Rule == EActorMatchRule::Name)
	{
		const FString Search = Keyword.TrimStartAndEnd();
		if (!Search.IsEmpty())
		{
			for (AActor* Actor : Candidates)
			{
				if (IsValid(Actor) && ReadLabel(*Actor).Contains(Search, ESearchCase::IgnoreCase))
				{
					Matches.Add(Actor);
				}
			}
		}
		return Matches;
	}

	TSet<const UObject*> Assets;
	for (AActor* Actor : References)
	{
		if (IsValid(Actor))
		{
			VisitAssets(*Actor, Rule, [&Assets](const UObject* Asset)
			{
				Assets.Add(Asset);
				return false;
			});
		}
	}
	if (Assets.IsEmpty())
	{
		return Matches;
	}

	for (AActor* Actor : Candidates)
	{
		if (IsValid(Actor) && VisitAssets(*Actor, Rule, [&Assets](const UObject* Asset) { return Assets.Contains(Asset); }))
		{
			Matches.Add(Actor);
		}
	}
	return Matches;
}

#pragma endregion

#pragma region SelectionModes

TArray<AActor*> FActorSelection::Combine(EActorSelectionMode Mode, TConstArrayView<AActor*> Current,
	TConstArrayView<AActor*> Matches)
{
	TArray<AActor*> Result;
	TSet<AActor*> Seen;
	if (Mode == EActorSelectionMode::Remove)
	{
		for (AActor* Actor : Matches)
		{
			Seen.Add(Actor);
		}
	}

	// Preserve the order of existing selections and append new matches only once.
	auto AppendUnique = [&](TConstArrayView<AActor*> Actors)
	{
		for (AActor* Actor : Actors)
		{
			if (IsValid(Actor) && !Seen.Contains(Actor))
			{
				Seen.Add(Actor);
				Result.Add(Actor);
			}
		}
	};
	if (Mode != EActorSelectionMode::Replace)
	{
		AppendUnique(Current);
	}
	if (Mode != EActorSelectionMode::Remove)
	{
		AppendUnique(Matches);
	}
	return Result;
}

#pragma endregion
