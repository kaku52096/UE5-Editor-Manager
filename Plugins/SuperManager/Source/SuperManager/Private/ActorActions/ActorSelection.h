#pragma once

#include "CoreMinimal.h"

class AActor;

enum class EActorMatchRule : uint8
{
	Name,
	SameMesh,
	SameMaterial
};

enum class EActorSelectionMode : uint8
{
	Replace,
	Add,
	Remove
};

// Pure queries: the caller owns editor selection changes and transactions.
class FActorSelection
{
public:
	static FString InferName(TConstArrayView<AActor*> Actors);

	static TArray<AActor*> FindMatches(EActorMatchRule Rule, TConstArrayView<AActor*> Candidates,
		TConstArrayView<AActor*> References, const FString& Keyword);

	static TArray<AActor*> Combine(EActorSelectionMode Mode, TConstArrayView<AActor*> Current,
		TConstArrayView<AActor*> Matches);
};
