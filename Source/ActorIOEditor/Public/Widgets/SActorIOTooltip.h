// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SToolTip.h"

/**
 * Custom tooltip widget that displays an additional small label text at the bottom.
 * Used for displaying function tooltip and path information in the editor.
 */
class ACTORIOEDITOR_API SActorIOTooltip : public SToolTip
{
	SLATE_DECLARE_WIDGET(SActorIOTooltip, SToolTip)

public:

	SLATE_BEGIN_ARGS(SActorIOTooltip)
		: _MainText(FText::GetEmpty())
		, _Label(FText::GetEmpty())
	{}

	/** Main tooltip text. */
	SLATE_ATTRIBUTE(FText, MainText)
	/** Small label text below the actual tooltip. */
	SLATE_ATTRIBUTE(FText, Label)

	SLATE_END_ARGS()

	/** Widget constructor. */
	void Construct(const FArguments& InArgs);
};
