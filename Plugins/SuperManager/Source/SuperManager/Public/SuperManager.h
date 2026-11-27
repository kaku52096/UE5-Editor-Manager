// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"

class FExtender;
class FMenuBuilder;
struct FARFilter;

class FSuperManagerModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:

#pragma region ContentBrowserMenuExtention

	void				  InitCBMenuExtention();
	TSharedRef<FExtender> CustomCBMenuExtender(const TArray<FString>& SelectedPaths);
	void				  AddCBMenuEntry(FMenuBuilder& MenuBuilder);
	void				  OnDeleteUnusedAssetButtonClicked();
	void				  OnDeleteEmptyFoldersClicked();
	static bool			  FixUpFolderRedirectors(const FARFilter& FolderFilter);

	TArray<FString> FolderPathsSelected;
	FDelegateHandle CBMenuExtenderHandle;

#pragma endregion
};
