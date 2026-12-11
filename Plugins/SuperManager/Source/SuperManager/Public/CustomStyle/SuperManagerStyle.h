// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Styling/SlateStyle.h"

struct FSlateIcon;

class FSuperManagerStyle
{
public:
	static void		  InitializeIcons();
	static void		  ShutDown();
	static FSlateIcon GetIcon(FName IconName);

private:
	static const FName StyleSetName;

	static TSharedRef<FSlateStyleSet> CreateSlateStyleSet();
	static TSharedPtr<FSlateStyleSet> CreatedSlateStyleSet;
};
