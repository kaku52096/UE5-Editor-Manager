// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"

class FExtender;
class FMenuBuilder;
class FSpawnTabArgs;
class SAdvanceDeletionTab;
class SDockTab;
struct FARFilter;
struct FAssetData;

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
	void				  OnAdvanceDeleteButtonClicked();

	static bool			  FixUpFolderRedirectors(const FARFilter& FolderFilter);

	TArray<FString> FolderPathsSelected;
	FDelegateHandle CBMenuExtenderHandle;

#pragma endregion

#pragma region CustomEditorTab

	void						   RegisterAdvanceDeletionTab();
	TSharedRef<SDockTab>		   OnSpawnAdvanceDeletionTab(const FSpawnTabArgs& SpawnTabArgs);
	TArray<TSharedPtr<FAssetData>> GetAllAssetDataUnderSelectedFolder();

	const FName					  AssetCleanupTabId = (TEXT("AdvanceDeletion"));
	TWeakPtr<SAdvanceDeletionTab> AdvanceDeletionWidget;

#pragma endregion
};
