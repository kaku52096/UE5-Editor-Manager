// Fill out your copyright notice in the Description page of Project Settings.


#include "CustomStyle/SuperManagerStyle.h"

#include "Brushes/SlateImageBrush.h"
#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleRegistry.h"
#include "Textures/SlateIcon.h"

const FName FSuperManagerStyle::StyleSetName(TEXT("SuperManagerStyle"));
TSharedPtr<FSlateStyleSet> FSuperManagerStyle::CreatedSlateStyleSet;

void FSuperManagerStyle::InitializeIcons()
{
	if (!CreatedSlateStyleSet.IsValid())
	{
		CreatedSlateStyleSet = CreateSlateStyleSet();
		FSlateStyleRegistry::RegisterSlateStyle(*CreatedSlateStyleSet);
	}
}

TSharedRef<FSlateStyleSet> FSuperManagerStyle::CreateSlateStyleSet()
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("SuperManager"));
	check(Plugin.IsValid());

	const TSharedRef<FSlateStyleSet> StyleSet = MakeShared<FSlateStyleSet>(StyleSetName);
	StyleSet->SetContentRoot(Plugin->GetBaseDir() / TEXT("Resources"));

	const FVector2D IconSize(16.f, 16.f);
	StyleSet->Set(TEXT("SuperManager.DeleteUnusedAssets"),
		new FSlateImageBrush(StyleSet->RootToContentDir(TEXT("DeleteUnusedAssets"), TEXT(".png")), IconSize));
	StyleSet->Set(TEXT("SuperManager.DeleteEmptyFolders"),
		new FSlateImageBrush(StyleSet->RootToContentDir(TEXT("DeleteEmptyFolders"), TEXT(".png")), IconSize));
	StyleSet->Set(TEXT("SuperManager.AdvanceDeletion"),
		new FSlateImageBrush(StyleSet->RootToContentDir(TEXT("AdvanceDeletion"), TEXT(".png")), IconSize));

	return StyleSet;
}

void FSuperManagerStyle::ShutDown()
{
	if (CreatedSlateStyleSet.IsValid())
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*CreatedSlateStyleSet);
		CreatedSlateStyleSet.Reset();
	}
}

FSlateIcon FSuperManagerStyle::GetIcon(FName IconName)
{
	return FSlateIcon(StyleSetName, IconName, IconName);
}
