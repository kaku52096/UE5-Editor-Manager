#pragma once

#include "CoreMinimal.h"
#include "ChannelPackingType.generated.h"

UENUM(BlueprintType)
enum class EChannelPackingType : uint8
{
	None UMETA(DisplayName = "None", ToolTip = "Use separate AO, Roughness and Metallic textures."),
	ORM	 UMETA(DisplayName = "ORM", ToolTip = "R: Ambient Occlusion, G: Roughness, B: Metallic"),
	Auto UMETA(DisplayName = "Auto", ToolTip = "Use ORM when a packed texture is selected, otherwise use separate maps.")
};
