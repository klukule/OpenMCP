// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FWebImageService
	: public TSharedFromThis<FWebImageService>
{
public:
	virtual ~FWebImageService() {};

	virtual void RequestImage(FString ImageUrl, FString BrushName) = 0;

	virtual void RequestTitleIcon(FString ClientID) = 0;

	virtual void SetDefaultTitleIcon(const FSlateBrush* Brush) = 0;

	virtual const FSlateBrush* GetBrush(FString BrushName) const = 0;
};

FACTORY(TSharedRef< class FWebImageService >, FWebImageService);
