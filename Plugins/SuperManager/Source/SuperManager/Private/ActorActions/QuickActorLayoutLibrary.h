#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "QuickActorLayoutLibrary.generated.h"

class UExpandableArea;
class UWidget;
class UWidgetBlueprint;

// Designer-only operations that are not exposed by the UE 5.7 Python API.
UCLASS()
class UQuickActorLayoutLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "SuperManager|Layout")
	static FString CheckLayout(UWidgetBlueprint* Blueprint);

	UFUNCTION(BlueprintCallable, Category = "SuperManager|Layout")
	static UWidget* CreateControl(UWidgetBlueprint* Blueprint, TSubclassOf<UWidget> ControlClass, FName ControlName);

	UFUNCTION(BlueprintCallable, Category = "SuperManager|Layout")
	static void SetSectionContent(UExpandableArea* Section, UWidget* Header, UWidget* Body);

	UFUNCTION(BlueprintCallable, Category = "SuperManager|Layout")
	static bool InstallLayout(UWidgetBlueprint* Blueprint, UWidget* Root);
};
