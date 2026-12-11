// Copyright Epic Games, Inc. All Rights Reserved.

#include "SuperManager.h"

#include "AssetActions/UnusedAssetFilter.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "CustomStyle/SuperManagerStyle.h"
#include "DebugHeader.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "IContentBrowserSingleton.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ObjectTools.h"
#include "SlateWidgets/AdvanceDeletionWidget.h"
#include "Textures/SlateIcon.h"
#include "UObject/ObjectRedirector.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "FSuperManagerModule"


void FSuperManagerModule::StartupModule()
{
	FSuperManagerStyle::InitializeIcons();
	InitCBMenuExtention();
	RegisterAdvanceDeletionTab();
}

void FSuperManagerModule::ShutdownModule()
{
	if (FContentBrowserModule* ContentBrowserModule = FModuleManager::GetModulePtr<FContentBrowserModule>(TEXT("ContentBrowser")))
	{
		ContentBrowserModule->GetAllPathViewContextMenuExtenders().RemoveAll(
			[this](const FContentBrowserMenuExtender_SelectedPaths& Extender)
			{
				return Extender.GetHandle() == CBMenuExtenderHandle;
			});
	}
	CBMenuExtenderHandle.Reset();

	const TSharedRef<FGlobalTabmanager>& TabManager = FGlobalTabmanager::Get();
	TabManager->UnregisterNomadTabSpawner(AssetCleanupTabId);
	if (TSharedPtr<SDockTab> AssetCleanupTab = TabManager->FindExistingLiveTab(AssetCleanupTabId))
	{
		AssetCleanupTab->RequestCloseTab();
	}
	FSuperManagerStyle::ShutDown();
}

#pragma region ContentBrowserMenuExtention

void FSuperManagerModule::InitCBMenuExtention()
{
	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));
	FContentBrowserMenuExtender_SelectedPaths Extender = FContentBrowserMenuExtender_SelectedPaths::CreateRaw(
		this, &FSuperManagerModule::CustomCBMenuExtender);
	CBMenuExtenderHandle = Extender.GetHandle();
	ContentBrowserModule.GetAllPathViewContextMenuExtenders().Add(MoveTemp(Extender));
}

TSharedRef<FExtender> FSuperManagerModule::CustomCBMenuExtender(const TArray<FString>& SelectedPaths)
{
	TSharedRef<FExtender> MenuExtender = MakeShared<FExtender>();
	if (!SelectedPaths.IsEmpty())
	{
		FolderPathsSelected = SelectedPaths;
		MenuExtender->AddMenuExtension(
			TEXT("Delete"),
			EExtensionHook::After,
			nullptr,
			FMenuExtensionDelegate::CreateRaw(this, &FSuperManagerModule::AddCBMenuEntry));
	}
	return MenuExtender;
}

void FSuperManagerModule::AddCBMenuEntry(FMenuBuilder& MenuBuilder)
{
	const FUIAction DeleteUnusedAssetsAction(FExecuteAction::CreateRaw(
		this, &FSuperManagerModule::OnDeleteUnusedAssetButtonClicked));

	MenuBuilder.AddMenuEntry(
		LOCTEXT("DeleteUnusedAssetsLabel", "Delete Unused Assets"),
		LOCTEXT("DeleteUnusedAssetsTooltip", "Fix redirectors in the selected folders, then find unused assets for deletion."),
		FSuperManagerStyle::GetIcon(TEXT("SuperManager.DeleteUnusedAssets")),
		DeleteUnusedAssetsAction);

	MenuBuilder.AddMenuEntry(
		LOCTEXT("DeleteEmptyFoldersLabel", "Delete Empty Folders"),
		LOCTEXT("DeleteEmptyFoldersTooltip", "Fix redirectors in the selected folders, then delete empty subfolders."),
		FSuperManagerStyle::GetIcon(TEXT("SuperManager.DeleteEmptyFolders")),
		FUIAction(FExecuteAction::CreateRaw(
			this, &FSuperManagerModule::OnDeleteEmptyFoldersClicked)));

	MenuBuilder.AddMenuEntry(
		LOCTEXT("AdvanceDeletionTabLabel", "Advance Deletion"),
		LOCTEXT("AdvanceDeletionTabTooltip", "Open the Advance Deletion tab."),
		FSuperManagerStyle::GetIcon(TEXT("SuperManager.AdvanceDeletion")),
		FUIAction(FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnAdvanceDeleteButtonClicked))
	);
}

void FSuperManagerModule::OnDeleteUnusedAssetButtonClicked()
{
	if (FolderPathsSelected.IsEmpty())
	{
		return;
	}

	const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	if (AssetRegistry.IsGathering())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Asset discovery is still running. Try again when it finishes."), false);
		return;
	}

	FARFilter Filter;
	Filter.bRecursivePaths = true;
	for (const FString& FolderPath : FolderPathsSelected)
	{
		Filter.PackagePaths.Emplace(*FolderPath);
	}

	if (!FixUpFolderRedirectors(Filter))
	{
		return;
	}

	TArray<FAssetData> Assets;
	if (!AssetRegistry.GetAssets(Filter, Assets))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not query assets in the selected folders."));
		return;
	}

	if (Assets.IsEmpty())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("No assets found in the selected folders."), false);
		return;
	}

	TArray<UObject*> AssetsToDelete;
	TArray<FString> FailedAssetPaths;
	for (const FAssetData& AssetData : Assets)
	{
		if (!SuperManager::IsUnusedAssetCandidate(AssetData, AssetRegistry))
		{
			continue;
		}

		if (UObject* Asset = AssetData.GetAsset())
		{
			AssetsToDelete.Add(Asset);
		}
		else
		{
			FailedAssetPaths.Add(AssetData.GetObjectPathString());
		}
	}

	if (!AssetsToDelete.IsEmpty())
	{
		const int32 DeletedCount = ObjectTools::DeleteObjects(AssetsToDelete, true);
		if (DeletedCount > 0)
		{
			DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("Deleted %d asset(s)."), DeletedCount));
		}
	}
	else if (FailedAssetPaths.IsEmpty())
	{
		DebugHelper::ShowNotifyInfo(TEXT("No assets in the selected folders were eligible for deletion."));
	}

	if (!FailedAssetPaths.IsEmpty())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, FString::Printf(
			TEXT("Could not load these assets for deletion:\n\n%s"),
			*FString::Join(FailedAssetPaths, TEXT("\n"))));
	}
}

void FSuperManagerModule::OnDeleteEmptyFoldersClicked()
{
	IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	if (AssetRegistry.IsGathering())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Asset discovery is still running. Try again when it finishes."), false);
		return;
	}

	IPlatformFile& PlatformFile = IPlatformFile::GetPlatformPhysical();
	auto IsSafeDirectory = [&PlatformFile](const FString& Directory)
	{
		// A folder or any of its parents may be a junction or symbolic link.
		for (FString Path = Directory; !Path.IsEmpty(); Path = FPaths::GetPath(Path))
		{
			if (PlatformFile.IsSymlink(*Path) != ESymlinkResult::NonSymlink)
			{
				return false;
			}
		}
		return PlatformFile.DirectoryExists(*Directory);
	};

	const IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
	FARFilter FolderFilter;
	FolderFilter.bRecursivePaths = true;
	TSet<FString> SelectedDirectories;
	for (const FString& SelectedPath : FolderPathsSelected)
	{
		FString Directory;
		if (AssetTools.AllPassWritableFolderFilter({SelectedPath})
			&& FPackageName::TryConvertLongPackageNameToFilename(SelectedPath / TEXT("/"), Directory))
		{
			Directory = FPaths::ConvertRelativePathToFull(Directory);
			FPaths::NormalizeDirectoryName(Directory);
			if (IsSafeDirectory(Directory))
			{
				FolderFilter.PackagePaths.Emplace(*SelectedPath);
				SelectedDirectories.Add(MoveTemp(Directory));
			}
		}
	}

	if (SelectedDirectories.IsEmpty())
	{
		DebugHelper::ShowNotifyInfo(TEXT("No selected folders could be scanned."));
		return;
	}

	if (FMessageDialog::Open(EAppMsgType::YesNo, EAppReturnType::No,
		LOCTEXT("ConfirmDeleteEmptyFolders", "Fix redirectors in the selected folders, then delete empty subfolders? Fixing redirectors may save packages that reference them.")) != EAppReturnType::Yes)
	{
		return;
	}

	if (!FixUpFolderRedirectors(FolderFilter))
	{
		return;
	}

	// This operation keeps the selected folders, even when they overlap.
	TSet<FString> VisitedDirectories = SelectedDirectories;
	TArray<FString> Directories = SelectedDirectories.Array();
	for (int32 Index = 0; Index < Directories.Num(); ++Index)
	{
		const FString Directory = Directories[Index];
		PlatformFile.IterateDirectory(*Directory, [&PlatformFile, &VisitedDirectories, &Directories](const TCHAR* Path, bool bIsDirectory)
		{
			if (bIsDirectory && PlatformFile.IsSymlink(Path) == ESymlinkResult::NonSymlink)
			{
				FString ChildDirectory(Path);
				FPaths::NormalizeDirectoryName(ChildDirectory);
				if (!VisitedDirectories.Contains(ChildDirectory))
				{
					VisitedDirectories.Add(ChildDirectory);
					Directories.Add(MoveTemp(ChildDirectory));
				}
			}
			return true;
		});
	}

	Directories.RemoveAll([&SelectedDirectories](const FString& Directory)
	{
		return SelectedDirectories.Contains(Directory);
	});
	if (Directories.IsEmpty())
	{
		DebugHelper::ShowNotifyInfo(TEXT("No subfolders found in the selected folders."));
		return;
	}

	// Process children first so a parent that becomes empty can also be removed.
	Directories.Sort([](const FString& Left, const FString& Right) { return Left.Len() > Right.Len(); });
	int32 DeletedCount = 0;
	for (const FString& Directory : Directories)
	{
		FString PackagePath;
		if (IsSafeDirectory(Directory)
			&& FPackageName::TryConvertFilenameToLongPackageName(Directory, PackagePath)
			&& AssetTools.AllPassWritableFolderFilter({PackagePath})
			&& !AssetRegistry.HasAssets(FName(*PackagePath), true)
			&& PlatformFile.DeleteDirectory(*Directory))
		{
			// DeleteDirectory is non-recursive and fails when any file or subfolder remains.
			AssetRegistry.RemovePath(PackagePath);
			++DeletedCount;
		}
	}

	DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("Deleted %d empty folder(s)."), DeletedCount));
}

void FSuperManagerModule::OnAdvanceDeleteButtonClicked()
{
	TArray<FString> FolderPaths = FolderPathsSelected;
	TArray<TSharedPtr<FAssetData>> Assets;
	if (!GetAssetDataUnderFolders(FolderPaths, false, Assets))
	{
		return;
	}

	FGlobalTabmanager::Get()->TryInvokeTab(AssetCleanupTabId);
	if (const TSharedPtr<SAdvanceDeletionTab> Widget = AdvanceDeletionWidget.Pin())
	{
		AdvanceDeletionFolderPaths = MoveTemp(FolderPaths);
		Widget->SetAssetsForFolders(MoveTemp(Assets), AdvanceDeletionFolderPaths);
	}
}

bool FSuperManagerModule::FixUpFolderRedirectors(const FARFilter& FolderFilter)
{
	const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	FARFilter RedirectorFilter = FolderFilter;
	RedirectorFilter.ClassPaths.Add(UObjectRedirector::StaticClass()->GetClassPathName());

	TArray<FAssetData> RedirectorAssets;
	if (!AssetRegistry.GetAssets(RedirectorFilter, RedirectorAssets))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not query redirectors in the selected folders."));
		return false;
	}

	TArray<UObjectRedirector*> Redirectors;
	for (const FAssetData& RedirectorAsset : RedirectorAssets)
	{
		if (UObjectRedirector* Redirector = Cast<UObjectRedirector>(RedirectorAsset.GetAsset()))
		{
			Redirectors.Add(Redirector);
		}
	}

	if (!Redirectors.IsEmpty())
	{
		FAssetToolsModule::GetModule().Get().FixupReferencers(
			Redirectors, true, ERedirectFixupMode::PromptForDeletingRedirectors
		);
	}
	return true;
}

#pragma endregion

#pragma region ProcessDataForAdvanceDeletionTab

bool FSuperManagerModule::DeleteSingleAssetForAssetList(const FAssetData& AssetDataToDelete)
{
	const int32 DeletedCount = ObjectTools::DeleteAssets({AssetDataToDelete}, true);
	return DeletedCount > 0
		&& !IAssetRegistry::GetChecked().GetAssetByObjectPath(AssetDataToDelete.GetSoftObjectPath()).IsValid();
}

TSet<FSoftObjectPath> FSuperManagerModule::DeleteAssetsForAssetList(const TArray<FAssetData>& AssetsToDelete)
{
	if (AssetsToDelete.IsEmpty() || ObjectTools::DeleteAssets(AssetsToDelete, true) == 0)
	{
		return {};
	}

	// The confirmation dialog can delete only part of the requested batch.
	const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	TSet<FSoftObjectPath> DeletedAssetPaths;
	for (const FAssetData& AssetData : AssetsToDelete)
	{
		const FSoftObjectPath AssetPath = AssetData.GetSoftObjectPath();
		if (!AssetRegistry.GetAssetByObjectPath(AssetPath).IsValid())
		{
			DeletedAssetPaths.Add(AssetPath);
		}
	}
	return DeletedAssetPaths;
}

bool FSuperManagerModule::FixUpAdvanceDeletionRedirectors(TArray<TSharedPtr<FAssetData>>& OutAssets) const
{
	return GetAssetDataUnderFolders(AdvanceDeletionFolderPaths, true, OutAssets);
}

void FSuperManagerModule::SyncAssetInContentBrowser(const FAssetData& AssetData) const
{
	FContentBrowserModule& ContentBrowserModule = FModuleManager::GetModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));
	ContentBrowserModule.Get().SyncBrowserToAssets({AssetData});
}

#pragma endregion

#pragma region CustomEditorTab

void FSuperManagerModule::RegisterAdvanceDeletionTab()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
								AssetCleanupTabId,
								FOnSpawnTab::CreateRaw(this, &FSuperManagerModule::OnSpawnAdvanceDeletionTab)
	)
		.SetDisplayName(LOCTEXT("AdvanceDeletionTabLabel", "Advance Deletion"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);
}

TSharedRef<SDockTab> FSuperManagerModule::OnSpawnAdvanceDeletionTab(const FSpawnTabArgs& /*SpawnTabArgs*/)
{
	const TSharedRef<SAdvanceDeletionTab> Widget = SNew(SAdvanceDeletionTab);
	AdvanceDeletionWidget = Widget;

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		.Label(LOCTEXT("AdvanceDeletionTabLabel", "Advance Deletion"))
		[
			Widget
		];
}

bool FSuperManagerModule::GetAssetDataUnderFolders(const TArray<FString>& FolderPaths, bool bFixUpRedirectors,
	TArray<TSharedPtr<FAssetData>>& OutAssets)
{
	if (FolderPaths.IsEmpty())
	{
		return false;
	}

	const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	if (AssetRegistry.IsGathering())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Asset discovery is still running. Try again when it finishes."), false);
		return false;
	}

	FARFilter FolderFilter;
	FolderFilter.bRecursivePaths = true;
	for (const FString& FolderPath : FolderPaths)
	{
		FolderFilter.PackagePaths.Emplace(*FolderPath);
	}

	if (bFixUpRedirectors && !FixUpFolderRedirectors(FolderFilter))
	{
		return false;
	}

	TArray<FAssetData> Assets;
	if (!AssetRegistry.GetAssets(FolderFilter, Assets))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not query assets in the selected folders."));
		return false;
	}

	OutAssets.Reset(Assets.Num());
	for (FAssetData& Asset : Assets)
	{
		OutAssets.Add(MakeShared<FAssetData>(MoveTemp(Asset)));
	}
	return true;
}

#pragma endregion

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FSuperManagerModule, SuperManager)
