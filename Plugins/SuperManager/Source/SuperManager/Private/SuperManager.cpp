// Copyright Epic Games, Inc. All Rights Reserved.

#include "SuperManager.h"

#include "AssetActions/UnusedAssetFilter.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "DebugHeader.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Framework/MultiBox/MultiBoxExtender.h"
#include "ObjectTools.h"
#include "UObject/ObjectRedirector.h"

#define LOCTEXT_NAMESPACE "FSuperManagerModule"

void FSuperManagerModule::StartupModule()
{
	InitCBMenuExtention();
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
}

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
		FSlateIcon(),
		DeleteUnusedAssetsAction);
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

	FARFilter RedirectorFilter = Filter;
	RedirectorFilter.ClassPaths.Add(UObjectRedirector::StaticClass()->GetClassPathName());
	TArray<FAssetData> RedirectorAssets;
	if (!AssetRegistry.GetAssets(RedirectorFilter, RedirectorAssets))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not query redirectors in the selected folders."));
		return;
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
		// Fix references before querying the assets and their referencers.
		FAssetToolsModule::GetModule().Get().FixupReferencers(
			Redirectors, true, ERedirectFixupMode::PromptForDeletingRedirectors);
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

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FSuperManagerModule, SuperManager)
