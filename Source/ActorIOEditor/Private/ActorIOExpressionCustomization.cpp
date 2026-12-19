// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#include "ActorIOExpressionCustomization.h"
#include "ActorIOExpressionBuilderRegistry.h"
#include "ActorIOExpressionValueProvider.h"
#include "ActorIOEditor.h"
#include "ActorIOEditorStyle.h"
#include "Expressions/ActorIOExpressions.h"
#include "Expressions/ActorIOExpressionContainer.h"
#include "Expressions/ActorIOExpressionRegistry.h"
#include "Widgets/SActorIOTooltip.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Input/SVectorInputBox.h"
#include "Widgets/Input/SRotatorInputBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "PropertyHandle.h"
#include "PropertyCustomizationHelpers.h"
#include "DetailWidgetRow.h"
#include "DetailLayoutBuilder.h"
#include "IDetailChildrenBuilder.h"
#include "IPropertyUtilities.h"
#include "Editor.h"
#include "ScopedTransaction.h"
#include "Misc/EngineVersionComparison.h"

#define LOCTEXT_NAMESPACE "ActorIOEditor"

//=======================================================
//~ Begin FActorIOExpressionContainerCustomization
//=======================================================

FActorIOExpressionContainerCustomization::FActorIOExpressionContainerCustomization()
{
	bHideRootExpression = false;
}

FActorIOExpressionContainerCustomization::~FActorIOExpressionContainerCustomization()
{
	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (ExprContainer && DelegateHandle_FixupContainerReferences.IsValid())
	{
		ExprContainer->OnFixupContainerReferences().Remove(DelegateHandle_FixupContainerReferences);
		DelegateHandle_FixupContainerReferences.Reset();
	}

	if (DelegateHandle_BlueprintCompiled.IsValid() && GEditor)
	{
		GEditor->OnBlueprintCompiled().Remove(DelegateHandle_BlueprintCompiled);
		DelegateHandle_BlueprintCompiled.Reset();
	}
}

TSharedRef<IPropertyTypeCustomization> FActorIOExpressionContainerCustomization::MakeInstance()
{
	return MakeShareable(new FActorIOExpressionContainerCustomization);
}

void FActorIOExpressionContainerCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> StructPropertyHandle, FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& StructCustomizationUtils)
{
	PropStruct = StructPropertyHandle.ToSharedPtr();
	PropExpressionArray = StructPropertyHandle->GetChildHandle("Expressions");
	PropUtilities = StructCustomizationUtils.GetPropertyUtilities();

	const bool bMultipleSelected = PropStruct->GetNumOuterObjects() > 1;
	if (!bMultipleSelected)
	{
		PropStruct->SetOnPropertyValueChanged(FSimpleDelegate::CreateSP(this, &FActorIOExpressionContainerCustomization::RefreshDetails));
		PropExpressionArray->SetOnPropertyValueChanged(FSimpleDelegate::CreateSP(this, &FActorIOExpressionContainerCustomization::RefreshDetails));

		bHideRootExpression = PropStruct->HasMetaData("HideRootExpression");

		FActorIOExpressionContainer* ExprContainer = GetContainerData();
		if (!DelegateHandle_FixupContainerReferences.IsValid() && ExprContainer)
		{
			DelegateHandle_FixupContainerReferences = ExprContainer->OnFixupContainerReferences().AddSP(this, &FActorIOExpressionContainerCustomization::RefreshDetails);
		}

		if (!DelegateHandle_BlueprintCompiled.IsValid() && GEditor)
		{
			DelegateHandle_BlueprintCompiled = GEditor->OnBlueprintCompiled().AddSP(this, &FActorIOExpressionContainerCustomization::RefreshDetails);
		}
	}

	HeaderRow
	.NameContent()
	[
		StructPropertyHandle->CreatePropertyNameWidget()
	]
	.ValueContent()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.MinDesiredWidth(120.0f) // Using slot MinWidth=120 would be easier, but that only exists in UE 5.5+
			[
				SNew(STextBlock)
				.Text(this, &FActorIOExpressionContainerCustomization::GetHeaderText)
				.ToolTipText(this, &FActorIOExpressionContainerCustomization::GetHeaderTooltip)
				.Font(IDetailLayoutBuilder::GetDetailFont())
			]
		]
		+ SHorizontalBox::Slot()
		.Padding(4.0f, 1.0f, 0.0f, 1.0f)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.AutoWidth()
		[
			SNew(SComboButton)
			.ComboButtonStyle(FAppStyle::Get(), "SimpleComboButtonWithIcon")
			.HasDownArrow(false)
			.IsEnabled(!bMultipleSelected)
			.MenuPlacement(EMenuPlacement::MenuPlacement_CenteredAboveAnchor)
			.MenuContent()
			[
				GenerateAddExpressionMenu()
			]
			.ButtonContent()
			[
				SNew(SImage)
				.Image(FAppStyle::GetBrush("Icons.PlusCircle"))
				.ColorAndOpacity(FSlateColor::UseForeground())
				.ToolTipText(LOCTEXT("ExpressionEd_AddExpression", "Add Expression"))
			]
		]
		+ SHorizontalBox::Slot()
		.Padding(4.0f, 1.0f, 0.0f, 1.0f)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.AutoWidth()
		[
			PropertyCustomizationHelpers::MakeDeleteButton(FSimpleDelegate::CreateSP(this, &FActorIOExpressionContainerCustomization::OnClick_ClearExpressions),
				LOCTEXT("ExpressionEd_ClearExpressions", "Remove All Expressions"), !bMultipleSelected)
		]
		+ SHorizontalBox::Slot()
		.Padding(4.0f, 1.0f, 0.0f, 1.0f)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.AutoWidth()
		[
#if UE_VERSION_NEWER_THAN(5, 5, ENGINE_PATCH_VERSION)
			PropertyCustomizationHelpers::MakeCustomButton(FCoreStyle::Get().GetBrush("Icons.Info"), FSimpleDelegate::CreateSP(this, &FActorIOExpressionContainerCustomization::OnClick_DebugExpressions),
				LOCTEXT("ExpressionEd_DebugExpressions", "Debug Log Expressions"), !bMultipleSelected)
#else
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.WidthOverride(22.0f)
			.HeightOverride(22.0f)
			.ToolTipText(LOCTEXT("ExpressionEd_DebugExpressions", "Debug Log Expressions"))
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "SimpleButton")
				.IsEnabled(!bMultipleSelected)
				.OnClicked(FOnClicked::CreateSPLambda(this, [this]() -> FReply
				{
					OnClick_DebugExpressions();
					return FReply::Handled();
				}))
				.ContentPadding(0.0f)
				.IsFocusable(false)
				[
					SNew(SImage)
					.Image(FCoreStyle::Get().GetBrush("Icons.Info"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			]
#endif
		]
	];
}

void FActorIOExpressionContainerCustomization::CustomizeChildren(TSharedRef<IPropertyHandle> StructPropertyHandle, IDetailChildrenBuilder& StructBuilder, IPropertyTypeCustomizationUtils& StructCustomizationUtils)
{
	TArray<UObject*> OuterObjects;
	PropStruct->GetOuterObjects(OuterObjects);

	if (OuterObjects.Num() > 1) return;

	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (!ExprContainer || ExprContainer->IsEmpty()) return;

	// Workaround for a very specific issue regarding copy pasting the container property, and the old-new values match exactly.
	// In this case, the container reference becomes invalid but no serialization is triggered in the editor.
	// This messes up the container pointer for some reason, so we are going to trigger a fixup now.
	// In reality this should be handled by the paste action / property text import but overriding these at the right time is complicated.
	TInstancedStruct<FActorIOExpressionBase>& RootExpr = ExprContainer->GetExpression(0);
	if (RootExpr.IsValid() && RootExpr.GetPtr()->GetContainer() != ExprContainer)
	{
		ExprContainer->FixupContainerReferences();
	}

	if (RootExpr.IsValid() && bHideRootExpression)
	{
		for (int32 ChildIdx : ExprContainer->GetChildExpressionIdxs(0))
		{
			TInstancedStruct<FActorIOExpressionBase>& ChildExpr = ExprContainer->GetExpression(ChildIdx);
			TSharedPtr<IPropertyHandle> PropChildExpr = GetExpressionProperty(ChildIdx);

			TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(ChildExpr.IsValid() ? ChildExpr.GetPtr()->GetTypeName() : NAME_None);
			Builder->SetExpression(PropChildExpr, &ChildExpr);
			Builder->SetParentCustomization(this);
			StructBuilder.AddCustomBuilder(Builder);
		}
	}
	else
	{
		TSharedPtr<IPropertyHandle> PropRootExpr = GetExpressionProperty(0);
		TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(RootExpr.IsValid() ? RootExpr.GetPtr()->GetTypeName() : NAME_None);
		Builder->SetExpression(PropRootExpr, &RootExpr);
		Builder->SetParentCustomization(this);
		StructBuilder.AddCustomBuilder(Builder);
	}
}

void FActorIOExpressionContainerCustomization::RefreshDetails()
{
	if (PropUtilities.IsValid())
	{
		PropUtilities->RequestForceRefresh();
	}
}

FActorIOExpressionContainer* FActorIOExpressionContainerCustomization::GetContainerData() const
{
	void* RawData = nullptr;
	if (PropStruct.IsValid() && PropStruct->GetValueData(RawData) == FPropertyAccess::Success)
	{
		return static_cast<FActorIOExpressionContainer*>(RawData);
	}

	return nullptr;
}

TSharedPtr<IPropertyHandle> FActorIOExpressionContainerCustomization::GetExpressionProperty(int32 Idx) const
{
	if (PropExpressionArray.IsValid() && Idx >= 0)
	{
		TSharedPtr<IPropertyHandleArray> PropArray = PropExpressionArray->AsArray();
		uint32 NumExpressions = 0;
		PropArray->GetNumElements(NumExpressions);

		if (Idx < (int32)NumExpressions)
		{
			return PropArray->GetElement(Idx);
		}
	}

	return nullptr;
}

FText FActorIOExpressionContainerCustomization::GetHeaderText() const
{
	if (PropStruct->GetNumOuterObjects() > 1)
	{
		return LOCTEXT("ExpressionEd_MultipleValues", "Multiple Values");
	}

	uint32 NumExpressions = 0;
	PropExpressionArray->AsArray()->GetNumElements(NumExpressions);

	// Do not count hidden root expression.
	if (bHideRootExpression && NumExpressions > 0)
	{
		NumExpressions--;
	}

	return FText::Format(LOCTEXT("ExpressionEd_ExprContainerHeaderText", "{0} Expression elements"), FText::AsNumber(NumExpressions));
}

FText FActorIOExpressionContainerCustomization::GetHeaderTooltip() const
{
	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (ExprContainer)
	{
		return FText::FromString(ExprContainer->ToString());
	}

	return FText::GetEmpty();
}

TSharedRef<SWidget> FActorIOExpressionContainerCustomization::GenerateAddExpressionMenu()
{
	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (!ExprContainer) return SNullWidget::NullWidget;

	FMenuBuilder MenuBuilder(true, NULL, NULL);
	MenuBuilder.BeginSection(TEXT("AddExpression"), LOCTEXT("ExpressionEd_AddExpression_SectionText", "Add Expression"));

	const FActorIOExpressionBase* RootExpr = ExprContainer->GetExpressionPtr(0);
	const bool bCanAddNew = !RootExpr || (RootExpr->CanContainChildExpressions() && RootExpr->CanEditChildExpressions());
	if (!bCanAddNew)
	{
		MenuBuilder.AddWidget
		(
			SNew(STextBlock)
			.Text(LOCTEXT("ExpressionEd_AddExpression_RootCantContainNew", "The current root cannot contain new children."))
			.ColorAndOpacity(FAppStyle::GetColor("ErrorReporting.WarningBackgroundColor"))
			.Margin(FMargin(16.0f, 4.0f))
			.Font(FAppStyle::GetFontStyle("BoldFont")),
			FText::GetEmpty(),
			true
		);
	}

	FActorIOExpressionRegistry& ExprRegistry = FActorIOExpressionRegistry::Get();
	FActorIOExpressionBuilderRegistry& ExprBuilderRegistry = FActorIOExpressionBuilderRegistry::Get();

	for (const auto& Elem : ExprRegistry.GetExpressions())
	{
		const FActorIOExpressionDesc ExprDesc = Elem.Value;
		const FActorIOExpressionBuilderDesc* ExprBuilderDesc = ExprBuilderRegistry.GetExpressionBuilder(Elem.Key);

		const bool bCanAddToContainer = ExprContainer->IsConditionContainer() ? ExprBuilderDesc->bCanAddToConditionContainer : ExprBuilderDesc->bCanAddToActionContainer;
		if (bCanAddToContainer)
		{
			MenuBuilder.AddMenuEntry
			(
				FText::Format(LOCTEXT("ExpressionEd_AddExpression_Entry", "Add {0}"), ExprDesc.DisplayName),
				FText::GetEmpty(),
				FSlateIcon(),
				FUIAction
				(
					FExecuteAction::CreateSP(this, &FActorIOExpressionContainerCustomization::OnClick_AddExpression, ExprDesc.Keywords[0]),
					FCanExecuteAction::CreateLambda([bCanAddNew]() { return bCanAddNew; })
				)
			);
		}
	}

	MenuBuilder.EndSection();
	return MenuBuilder.MakeWidget();
}

void FActorIOExpressionContainerCustomization::OnClick_AddExpression(FString InKeyword)
{
	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (!ExprContainer || !PropExpressionArray.IsValid()) return;

	TInstancedStruct<FActorIOExpressionBase> NewExprInstance = FActorIOExpressionParser::NewExpressionFromKeyword(InKeyword);
	if (!NewExprInstance.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("AddActorIOExpression", "Add ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpressionArray->NotifyPreChange();

	int32 ExprParentIdx = ExprContainer->IsEmpty() ? INDEX_NONE : 0;
	ExprContainer->AddExpression(NewExprInstance, ExprParentIdx);

	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ArrayAdd);

#if UE_VERSION_NEWER_THAN(5, 5, ENGINE_PATCH_VERSION)
	PropStruct->SetExpanded(true); // Only available from UE 5.5+
#endif
}

void FActorIOExpressionContainerCustomization::OnClick_ClearExpressions()
{
	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (!ExprContainer || !PropExpressionArray.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("ClearActorIOExpression", "Clear ActorIO Expressions"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpressionArray->NotifyPreChange();

	if (bHideRootExpression)
	{
		ExprContainer->RemoveChildExpressions(0);
	}
	else
	{
		ExprContainer->Empty();
	}

	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ArrayClear);
}

void FActorIOExpressionContainerCustomization::OnClick_DebugExpressions()
{
	FActorIOExpressionContainer* ExprContainer = GetContainerData();
	if (!ExprContainer) return;

	ExprContainer->DebugDumpContainerData();
}

//=======================================================
//~ Begin FActorIOExpressionDetailBuilder
//=======================================================

FActorIOExpressionDetailBuilder::FActorIOExpressionDetailBuilder()
{
	Expr = nullptr;
	ParentCustomization = nullptr;
	bAllowEdit = true;
	bAllowRemove = true;
	bAllowDragDrop = true;
	bAllowDragDropOnto = false;
}

void FActorIOExpressionDetailBuilder::GenerateHeaderRowContent(FDetailWidgetRow& NodeRow)
{
	if (WholeRowHeader())
	{
		NodeRow
		.WholeRowContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SAssignNew(NegatePrefix, STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFontBold())
				.Text(LOCTEXT("ExpressionEd_NegatePrefix", "[NOT]"))
				.Margin(FMargin(0.0f, 0.0f, 5.0f, 0.0f))
			]
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.FillWidth(1.0f)
			[
				SAssignNew(HeaderText, STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SAssignNew(ExtensionBox, SHorizontalBox)
			]
		];
	}
	else
	{
		NodeRow
		.NameContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.AutoWidth()
			[
				SAssignNew(NegatePrefix, STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFontBold())
				.Text(LOCTEXT("ExpressionEd_NegatePrefix", "[NOT]"))
				.Margin(FMargin(0.0f, 0.0f, 5.0f, 0.0f))
			]
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			[
				SAssignNew(HeaderText, STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]
		]
		.ExtensionContent()
		[
			SAssignNew(ExtensionBox, SHorizontalBox)
		];
	}

	if (bAllowDragDrop && PropExpression.IsValid())
	{
		int32 ExpressionIdx = PropExpression->GetIndexInArray();
		NodeRow.DragDropHandler(MakeShared<FActorIOExpressionDragDropHandler>(ParentCustomization, ExpressionIdx, bAllowDragDropOnto));
	}

	ExtensionBox->AddSlot()
	.Padding(4.0f, 1.0f, 0.0f, 1.0f)
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Center)
	.AutoWidth()
	[
		SAssignNew(ErrorButton, SButton)
		.ButtonStyle(FAppStyle::Get(), "SimpleButton")
		.ContentPadding(0.0f)
		.OnClicked(FOnClicked::CreateSP(this, &FActorIOExpressionDetailBuilder::OnClick_FixErrors))
		[
			SNew(SImage)
#if UE_VERSION_NEWER_THAN(5, 5, ENGINE_PATCH_VERSION)
			.Image(FAppStyle::GetBrush("Icons.Error.Solid"))
#else
			.Image(FAppStyle::GetBrush("Icons.ErrorWithColor"))
#endif
		]
	];

	FActorIOFunctionExpressionBase* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOFunctionExpressionBase>() : nullptr;
	if (FunctionExpr && FunctionExpr->GetContainer() && FunctionExpr->GetContainer()->IsConditionContainer())
	{
		ExtensionBox->AddSlot()
		.Padding(4.0f, 1.0f, 0.0f, 1.0f)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.AutoWidth()
		[
#if UE_VERSION_NEWER_THAN(5, 5, ENGINE_PATCH_VERSION)
			PropertyCustomizationHelpers::MakeCustomButton(FCoreStyle::Get().GetBrush("Icons.Rotate180"), FSimpleDelegate::CreateSP(this, &FActorIOExpressionDetailBuilder::OnClick_Negate),
				LOCTEXT("ExpressionEd_Negate", "Negate Expression"))
#else
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.WidthOverride(22.0f)
			.HeightOverride(22.0f)
			.ToolTipText(LOCTEXT("ExpressionEd_Negate", "Negate Expression"))
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "SimpleButton")
				.OnClicked(FOnClicked::CreateSPLambda(this, [this]() -> FReply
				{
					OnClick_Negate();
					return FReply::Handled();
				}))
				.ContentPadding(0.0f)
				.IsFocusable(false)
				[
					SNew(SImage)
					.Image(FCoreStyle::Get().GetBrush("Icons.Rotate180"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			]
#endif
		];
	}

	if (bAllowRemove)
	{
		ExtensionBox->AddSlot()
		.Padding(4.0f, 1.0f, 0.0f, 1.0f)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.AutoWidth()
		[
#if UE_VERSION_NEWER_THAN(5, 5, ENGINE_PATCH_VERSION)
			PropertyCustomizationHelpers::MakeCustomButton(FCoreStyle::Get().GetBrush("EditableComboBox.Delete"), FSimpleDelegate::CreateSP(this, &FActorIOExpressionDetailBuilder::OnClick_Remove),
				LOCTEXT("ExpressionEd_RemoveExpression", "Remove Expression"))
#else
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.WidthOverride(22.0f)
			.HeightOverride(22.0f)
			.ToolTipText(LOCTEXT("ExpressionEd_RemoveExpression", "Remove Expression"))
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "SimpleButton")
				.OnClicked(FOnClicked::CreateSPLambda(this, [this]() -> FReply
				{
					OnClick_Remove();
					return FReply::Handled();
				}))
				.ContentPadding(0.0f)
				.IsFocusable(false)
				[
					SNew(SImage)
					.Image(FCoreStyle::Get().GetBrush("EditableComboBox.Delete"))
					.ColorAndOpacity(FSlateColor::UseForeground())
				]
			]
#endif
		];
	}

	if (Expr && Expr->IsValid())
	{
		FUIAction Action_Duplicate(FExecuteAction::CreateSP(this, &FActorIOExpressionDetailBuilder::OnClick_Duplicate));
		NodeRow.AddCustomContextMenuAction(Action_Duplicate,
			LOCTEXT("ExpressionEd_DuplicateExpression", "Duplicate Expression"),
			LOCTEXT("ExpressionEd_DuplicateExpressionTooltip", "Duplicate the selected expression"),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Duplicate")
		);
	}
	
	NodeRow.IsEnabled(bAllowEdit);
	RefreshHeader();
}

void FActorIOExpressionDetailBuilder::RefreshHeader()
{
	if (HeaderTextOverride.IsSet())
	{
		HeaderText->SetText(HeaderTextOverride.GetValue());
	}

	FActorIOFunctionExpressionBase* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOFunctionExpressionBase>() : nullptr;
	if (FunctionExpr)
	{
		const bool bNegated = FunctionExpr->IsNegated();
		NegatePrefix->SetVisibility(bNegated ? EVisibility::Visible : EVisibility::Collapsed);
	}
	else
	{
		NegatePrefix->SetVisibility(EVisibility::Collapsed);
	}

	RefreshError();
}

void FActorIOExpressionDetailBuilder::RefreshError()
{
	const FActorIOExpressionBase* ExprBase = Expr ? Expr->GetPtr() : nullptr;
	if (ExprBase)
	{
		ErrorCode = ExprBase->CheckForErrors();
		ErrorButton->SetVisibility(ErrorCode.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible);
		ErrorButton->SetToolTipText(FText::FromString(ErrorCode));
	}
	else
	{
		ErrorCode = TEXT("ExprInvalid");
		ErrorButton->SetVisibility(EVisibility::Visible);
		ErrorButton->SetToolTipText(LOCTEXT("ExpressionEd_ExprInvalidError", "Expression reference is null!"));
	}
}

void FActorIOExpressionDetailBuilder::SetExpression(const TSharedPtr<IPropertyHandle>& InProperty, TInstancedStruct<FActorIOExpressionBase>* InExpr)
{
	PropExpression = InProperty;
	PropExpressionArray = InProperty->GetParentHandle();
	Expr = InExpr;
}

FReply FActorIOExpressionDetailBuilder::OnClick_FixErrors()
{
	return FReply::Handled();
}

void FActorIOExpressionDetailBuilder::OnClick_Remove()
{
	// Get container from ParentCustomization because removal needs to work for invalid expressions too.
	FActorIOExpressionContainer* ExprContainer = ParentCustomization ? ParentCustomization->GetContainerData() : nullptr;
	if (!ExprContainer || !PropExpression.IsValid() || !PropExpressionArray.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("RemoveActorIOExpression", "Remove ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpressionArray->NotifyPreChange();

	const int32 ExprIdx = PropExpression->GetIndexInArray();
	ExprContainer->RemoveExpression(ExprIdx);

	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ArrayRemove);
}

void FActorIOExpressionDetailBuilder::OnClick_Negate()
{
	FActorIOFunctionExpressionBase* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOFunctionExpressionBase>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = FunctionExpr ? FunctionExpr->GetContainer() : nullptr;
	if (!FunctionExpr || !ExprContainer || !PropExpression.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpression->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("NegateActorIOExpression", "Negate ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpression->NotifyPreChange();

	bool bNegate = !FunctionExpr->IsNegated();
	FunctionExpr->SetNegated(bNegate);

	PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);

	RefreshHeader();
}

void FActorIOExpressionDetailBuilder::OnClick_Duplicate()
{
	FActorIOExpressionBase* ExprBase = Expr ? Expr->GetMutablePtr() : nullptr;
	FActorIOExpressionContainer* ExprContainer = ExprBase ? ExprBase->GetContainer() : nullptr;
	if (!ExprBase || !ExprContainer || !PropExpressionArray.IsValid()) return;

	const int32 ExprIdx = ExprContainer->GetExpressionIdx(ExprBase);
	const int32 ExprParentIdx = ExprContainer->GetExpressionParentIdx(ExprIdx);
	const int32 ExprSlotIdx = ExprContainer->GetExpressionSlotIdx(ExprIdx);
	if (ExprParentIdx == INDEX_NONE)
	{
		return;
	}

	FActorIOExpressionBase* ParentExpr = ExprContainer->GetExpressionPtr(ExprParentIdx);
	if (!ParentExpr || !ParentExpr->CanEditChildExpressions())
	{
		return;
	}

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("DuplicateActorIOExpression", "Duplicate ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpressionArray->NotifyPreChange();

	FString ExprAsString = ExprBase->ToString();
	ExprContainer->AddExpressionFromString(ExprAsString, ExprParentIdx, ExprSlotIdx + 1);

	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ArrayAdd);
}

//=======================================================
//~ Begin FActorIOExpressionDragDropHandler
//=======================================================

TSharedPtr<FDragDropOperation> FActorIOExpressionDragDropHandler::CreateDragDropOperation() const
{
	TSharedPtr<FActorIOExpressionDragDropOp> DragOp = MakeShared<FActorIOExpressionDragDropOp>(ExpressionIdx);
	return DragOp;
}

bool FActorIOExpressionDragDropHandler::AcceptDrop(const FDragDropEvent& DragDropEvent, EItemDropZone DropZone) const
{
	const TSharedPtr<FActorIOExpressionDragDropOp> DragOp = DragDropEvent.GetOperationAs<FActorIOExpressionDragDropOp>();
	if (!DragOp.IsValid())
	{
		return false;
	}

	TSharedPtr<IPropertyHandle> PropExpressionArray = ParentCustomization->GetExpressionArrayProperty();
	FActorIOExpressionContainer* ExprContainer = ParentCustomization->GetContainerData();
	if (!ExprContainer || !PropExpressionArray.IsValid())
	{
		return false;
	}

	int32 ParentIdx = ExprContainer->GetExpressionParentIdx(ExpressionIdx);
	int32 SlotIdx = ExprContainer->GetExpressionSlotIdx(ExpressionIdx);
	if (DropZone == EItemDropZone::OntoItem)
	{
		ParentIdx = ExpressionIdx;
		SlotIdx = INDEX_NONE;
	}

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("MoveActorIOExpression", "Move ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpressionArray->NotifyPreChange();

	ExprContainer->MoveExpressionTo(DragOp->ExpressionIdx, ParentIdx, SlotIdx);

	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ArrayMove);

	return true;
}

TOptional<EItemDropZone> FActorIOExpressionDragDropHandler::CanAcceptDrop(const FDragDropEvent& DragDropEvent, EItemDropZone DropZone) const
{
	TOptional<EItemDropZone> ReturnedDropZone;

	const TSharedPtr<FActorIOExpressionDragDropOp> DragDropOp = DragDropEvent.GetOperationAs<FActorIOExpressionDragDropOp>();
	const FActorIOExpressionContainer* ExprContainer = ParentCustomization->GetContainerData();
	if (!DragDropOp.IsValid() || !ExprContainer)
	{
		return ReturnedDropZone;
	}

	if (!ExprContainer->IsValidIndex(ExpressionIdx) || !ExprContainer->IsValidIndex(DragDropOp->ExpressionIdx))
	{
		return ReturnedDropZone;
	}

	if (DropZone == EItemDropZone::OntoItem)
	{
		// Can't drop onto the expression unless allowed.
		if (!bAllowDropOnto)
		{
			return ReturnedDropZone;
		}

		// Can't drop onto our own parent.
		if (ExprContainer->GetExpressionParentIdx(DragDropOp->ExpressionIdx) == ExpressionIdx)
		{
			return ReturnedDropZone;
		}
	}
	else
	{
		// Can't drop above/below the root expression.
		if (ExpressionIdx == 0)
		{
			return ReturnedDropZone;
		}
	}

	// Can't drop above/below/onto any of our own childs.
	if (ExprContainer->IsExpressionDescendantOf(ExpressionIdx, DragDropOp->ExpressionIdx))
	{
		return ReturnedDropZone;
	}

	ReturnedDropZone = DropZone;
	return ReturnedDropZone;
}

//=======================================================
//~ Begin FActorIOLiteralExpressionBuilder
//=======================================================

TSharedRef<FActorIOExpressionDetailBuilder> FActorIOLiteralExpressionBuilder::MakeInstance()
{
	return MakeShareable(new FActorIOLiteralExpressionBuilder);
}

void FActorIOLiteralExpressionBuilder::GenerateHeaderRowContent(FDetailWidgetRow& NodeRow)
{
	FActorIOExpressionDetailBuilder::GenerateHeaderRowContent(NodeRow);

	FActorIOLiteralExpression* LiteralExpr = Expr ? Expr->GetMutablePtr<FActorIOLiteralExpression>() : nullptr;
	if (!LiteralExpr) return;

	FString PropType;
	LiteralExpr->GetMetadata(TEXT("PropType"), PropType);
	if (!PropType.IsEmpty())
	{
		HeaderText->SetToolTipText(FText::Format(LOCTEXT("ExpressionEd_LiteralValueType", "Value Type: {0}"), FText::FromString(PropType)));
	}

	if (SelectableValues.IsSet())
	{
		NodeRow
		.ValueContent()
		[
			GenerateValueSelectorWidget(LiteralExpr)
		];
	}
	else if (PropType == TEXT("Int32") || PropType == TEXT("Int64"))
	{
		NodeRow
		.ValueContent()
		[
			GenerateNumericValueWidget(LiteralExpr, true)
		];
	}
	else if (PropType == TEXT("Float") || PropType == TEXT("Double"))
	{
		NodeRow
		.ValueContent()
		[
			GenerateNumericValueWidget(LiteralExpr, false)
		];
	}
	else if (PropType == TEXT("Bool"))
	{
		NodeRow
		.ValueContent()
		[
			GenerateBoolValueWidget(LiteralExpr)
		];
	}
	else if (PropType == TEXT("FVector"))
	{
		NodeRow
		.ValueContent()
		.MinDesiredWidth(375.0f)
		.MaxDesiredWidth(375.0f)
		[
			GenerateVectorValueWidget(LiteralExpr, false)
		];
	}
	else if (PropType == TEXT("FVector2D"))
	{
		NodeRow
		.ValueContent()
		.MinDesiredWidth(250.0f)
		.MaxDesiredWidth(250.0f)
		[
			GenerateVectorValueWidget(LiteralExpr, true)
		];
	}
	else if (PropType == TEXT("FRotator"))
	{
		NodeRow
		.ValueContent()
		.MinDesiredWidth(375.0f)
		.MaxDesiredWidth(375.0f)
		[
			GenerateRotatorValueWidget(LiteralExpr)
		];
	}
	else
	{
		NodeRow
		.ValueContent()
		[
			GenerateDefaultValueWidget(LiteralExpr)
		];
	}
}

void FActorIOLiteralExpressionBuilder::RefreshHeader()
{
	FActorIOExpressionDetailBuilder::RefreshHeader();

	if (!HeaderTextOverride.IsSet())
	{
		HeaderText->SetText(LOCTEXT("ExpressionEd_LiteralValue", "Literal Value"));
	}
}

void FActorIOLiteralExpressionBuilder::RefreshError()
{
	FActorIOExpressionDetailBuilder::RefreshError();

	FActorIOLiteralExpression* LiteralExpr = Expr ? Expr->GetMutablePtr<FActorIOLiteralExpression>() : nullptr;
	if (!LiteralExpr) return;

	if (ErrorCode == TEXT("InvalidValueForPropType"))
	{
		FString PropType;
		LiteralExpr->GetMetadata(TEXT("PropType"), PropType);
		ErrorButton->SetToolTipText(FText::Format(LOCTEXT("ExpressionEd_InvalidValueForPropTypeTooltip", "The current value ({0}) is invalid for type: {1}. Click to fix."),
			FText::FromString(LiteralExpr->GetLiteralValue()),
			FText::FromString(PropType)));
	}
	else if (ErrorCode == TEXT("UnquotedWhitespace"))
	{
		ErrorButton->SetToolTipText(LOCTEXT("ExpressionEd_UnquotedWhitespace", "Whitespace character requires string to be quoted!"));
	}
}

FReply FActorIOLiteralExpressionBuilder::OnClick_FixErrors()
{
	FActorIOLiteralExpression* LiteralExpr = Expr ? Expr->GetMutablePtr<FActorIOLiteralExpression>() : nullptr;
	if (!LiteralExpr || !PropExpression.IsValid()) return FReply::Handled();

	if (ErrorCode == TEXT("InvalidValueForPropType"))
	{
		TArray<UObject*> OuterObjects;
		PropExpression->GetOuterObjects(OuterObjects);

		const FScopedTransaction Transaction(LOCTEXT("FixActorIOExpression", "Fix ActorIO Expression"));
		for (UObject* OuterObject : OuterObjects)
		{
			OuterObject->Modify();
		}

		PropExpression->NotifyPreChange();

		LiteralExpr->SetLiteralValueToDefault();

		PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
	}
	else if (ErrorCode == TEXT("UnquotedWhitespace"))
	{
		TArray<UObject*> OuterObjects;
		PropExpression->GetOuterObjects(OuterObjects);

		const FScopedTransaction Transaction(LOCTEXT("FixActorIOExpression", "Fix ActorIO Expression"));
		for (UObject* OuterObject : OuterObjects)
		{
			OuterObject->Modify();
		}

		PropExpression->NotifyPreChange();

		FString ValueStr = LiteralExpr->GetLiteralValue();
		FActorIOExpressionParser::AppendQuotes(ValueStr);
		LiteralExpr->SetLiteralValue(ValueStr);

		PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
	}

	return FReply::Handled();
}

void FActorIOLiteralExpressionBuilder::SetLiteralValue(const FString& InValue)
{
	FActorIOLiteralExpression* LiteralExpr = Expr ? Expr->GetMutablePtr<FActorIOLiteralExpression>() : nullptr;
	if (!LiteralExpr || !PropExpression.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpression->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("ModifyActorIOExpression", "Modify ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpression->NotifyPreChange();

	LiteralExpr->SetLiteralValue(InValue);

	PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
}

void FActorIOLiteralExpressionBuilder::SetSelectableValues(const TArray<FString>& InValues)
{
	SelectableValues = TArray<TSharedPtr<FString>>();
	for (const FString& ValueStr : InValues)
	{
		SelectableValues->Emplace(new FString(ValueStr));
	}
}

void FActorIOLiteralExpressionBuilder::ClearSelectableValues()
{
	SelectableValues.Reset();
}

TSharedRef<SWidget> FActorIOLiteralExpressionBuilder::GenerateDefaultValueWidget(FActorIOLiteralExpression* LiteralExpr)
{
	CurrentValue = LiteralExpr->GetLiteralValue();
	return SAssignNew(DefaultEditableTextBox, SEditableTextBox)
		.Font(IDetailLayoutBuilder::GetDetailFont())
		.Text(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSPLambda(this, [this]()
		{
			return FText::FromString(CurrentValue.GetValue<FString>());
		})))
		.OnTextChanged(FOnTextChanged::CreateSPLambda(this, [this](const FText& InText)
		{
			const FString Str = InText.ToString();
			if (!Str.IsEmpty() && Str.Contains(TEXT(" ")))
			{
				const int32 LastCharIndex = Str.Len() - 1;
				if (Str[0] != '"' || Str[LastCharIndex] != '"')
				{
					DefaultEditableTextBox->SetError(LOCTEXT("ExpressionEd_UnquotedWhitespace", "Whitespace character requires string to be quoted!"));
					return;
				}
			}

			DefaultEditableTextBox->SetError(TEXT(""));
		}))
		.OnTextCommitted(FOnTextCommitted::CreateSPLambda(this, [this](const FText& InText, ETextCommit::Type InCommitType)
		{
			CurrentValue = InText.ToString();
			SetLiteralValue(InText.ToString());
		}));
}

TSharedRef<SWidget> FActorIOLiteralExpressionBuilder::GenerateValueSelectorWidget(FActorIOLiteralExpression* LiteralExpr)
{
	CurrentValue = LiteralExpr->GetLiteralValue();
	return SNew(SComboBox<TSharedPtr<FString>>)
		.OptionsSource(&SelectableValues.GetValue())
		.OnGenerateWidget(SComboBox<TSharedPtr<FString>>::FOnGenerateWidget::CreateSPLambda(this, [](TSharedPtr<FString> InItem)
		{
			return SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text(FText::FromString(*InItem));
		}))
		.OnSelectionChanged(SComboBox<TSharedPtr<FString>>::FOnSelectionChanged::CreateSPLambda(this, [this](TSharedPtr<FString> InItem, ESelectInfo::Type InSelectType)
		{
			CurrentValue = *InItem;
			SetLiteralValue(*InItem);
		}))
		.Content()
		[
			SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.Text(FText::FromString(LiteralExpr->GetLiteralValue()))
			.ColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSPLambda(this, [this]()
			{
				const FString ValueStr = CurrentValue.GetValue<FString>();
				if (!ValueStr.IsEmpty())
				{
					// Check whether the list of selectable values contain the current value.
					const bool bIsValidValue = SelectableValues->ContainsByPredicate([ValueStr](const TSharedPtr<FString>& Other)
					{
						return *Other == ValueStr;
					});

					if (!bIsValidValue)
					{
						return FStyleColors::Error;
					}
				}

				return FSlateColor::UseForeground();
			})))
		];
}

TSharedRef<SWidget> FActorIOLiteralExpressionBuilder::GenerateNumericValueWidget(FActorIOLiteralExpression* LiteralExpr, bool bInteger)
{
	if (bInteger)
	{
		TOptional<int32> ValueFromStr = LiteralExpr->GetLiteralValueAsInt32();
		CurrentValue = ValueFromStr.IsSet() ? *ValueFromStr : int32(0);

		return SNew(SNumericEntryBox<int32>)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.AllowSpin(false)
			.Value(TAttribute<TOptional<int32>>::Create(TAttribute<TOptional<int32>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<int32>();
			})))
			.OnValueChanged(SNumericEntryBox<int32>::FOnValueChanged::CreateSPLambda(this, [this](const int32 InNewValue)
			{
				CurrentValue = InNewValue;
			}))
			.OnValueCommitted(SNumericEntryBox<int32>::FOnValueCommitted::CreateSPLambda(this, [this](const int32 InNewValue, ETextCommit::Type InCommitType)
			{
				CurrentValue = InNewValue;
				SetLiteralValue(FString::FromInt(InNewValue));
			}));
	}
	else
	{
		TOptional<float> ValueFromStr = LiteralExpr->GetLiteralValueAsFloat();
		CurrentValue = ValueFromStr.IsSet() ? *ValueFromStr : 0.0f;

		return SNew(SNumericEntryBox<float>)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.AllowSpin(true)
			.MinValue(TOptional<float>()) // clear all min-max values because otherwise there will be a slider! this literally took 45 minutes to figure out...
			.MaxValue(TOptional<float>())
			.MinSliderValue(TOptional<float>())
			.MaxSliderValue(TOptional<float>())
			.Value(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<float>();
			})))
			.OnValueChanged(SNumericEntryBox<float>::FOnValueChanged::CreateSPLambda(this, [this](const float InNewValue)
			{
				CurrentValue = InNewValue;
			}))
			.OnValueCommitted(SNumericEntryBox<float>::FOnValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
			{
				CurrentValue = InNewValue;
				SetLiteralValue(FString::SanitizeFloat(InNewValue));
			}));
	}
}

TSharedRef<SWidget> FActorIOLiteralExpressionBuilder::GenerateBoolValueWidget(FActorIOLiteralExpression* LiteralExpr)
{
	TOptional<bool> ValueFromStr = LiteralExpr->GetLiteralValueAsBool();
	CurrentValue = ValueFromStr.IsSet() ? *ValueFromStr : false;

	return SNew(SCheckBox)
		.IsChecked(TAttribute<ECheckBoxState>::Create(TAttribute<ECheckBoxState>::FGetter::CreateSPLambda(this, [this]()
		{
			return CurrentValue.GetValue<bool>() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
		})))
		.OnCheckStateChanged(FOnCheckStateChanged::CreateSPLambda(this, [this](ECheckBoxState InNewState)
		{
			CurrentValue = InNewState == ECheckBoxState::Checked;
			SetLiteralValue(InNewState == ECheckBoxState::Checked ? TEXT("True") : TEXT("False"));
		}));
}

TSharedRef<SWidget> FActorIOLiteralExpressionBuilder::GenerateVectorValueWidget(FActorIOLiteralExpression* LiteralExpr, bool bVector2D)
{
	using SNumericVectorInputBox2D = SNumericVectorInputBox<float, UE::Math::TVector2<float>, 2>;
	using SNumericVectorInputBox3D = SNumericVectorInputBox<float, UE::Math::TVector<float>, 3>;

	if (bVector2D)
	{
		TOptional<FVector2D> ValueFromStr = LiteralExpr->GetLiteralValueAsVector2D();
		CurrentValue = ValueFromStr.IsSet() ? *ValueFromStr : FVector2D::ZeroVector;

		return SNew(SNumericVectorInputBox2D)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.bColorAxisLabels(true)
			.AllowSpin(true)
			.X(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<FVector2D>().X;
			})))
			.Y(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<FVector2D>().Y;
			})))
			.OnXChanged(SNumericVectorInputBox2D::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
			{
				FVector2D Vector = CurrentValue.GetValue<FVector2D>();
				Vector.X = InNewValue;
				CurrentValue = Vector;
			}))
			.OnYChanged(SNumericVectorInputBox2D::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
			{
				FVector2D Vector = CurrentValue.GetValue<FVector2D>();
				Vector.Y = InNewValue;
				CurrentValue = Vector;
			}))
			.OnXCommitted(SNumericVectorInputBox2D::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
			{
				FVector2D Vector = CurrentValue.GetValue<FVector2D>();
				Vector.X = InNewValue;
				CurrentValue = Vector;

				FString ValueStr = Vector.ToString();
				ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
				FActorIOExpressionParser::AppendBracket(ValueStr, true);
				SetLiteralValue(ValueStr);
			}))
			.OnYCommitted(SNumericVectorInputBox2D::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
			{
				FVector2D Vector = CurrentValue.GetValue<FVector2D>();
				Vector.Y = InNewValue;
				CurrentValue = Vector;

				FString ValueStr = Vector.ToString();
				ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
				FActorIOExpressionParser::AppendBracket(ValueStr, true);
				SetLiteralValue(ValueStr);
			}));
	}
	else
	{
		TOptional<FVector> ValueFromStr = LiteralExpr->GetLiteralValueAsVector();
		CurrentValue = ValueFromStr.IsSet() ? *ValueFromStr : FVector::ZeroVector;

		return SNew(SNumericVectorInputBox3D)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.bColorAxisLabels(true)
			.AllowSpin(true)
			.X(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<FVector>().X;
			})))
			.Y(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<FVector>().Y;
			})))
			.Z(TAttribute<TOptional<float>>::Create(TAttribute<TOptional<float>>::FGetter::CreateSPLambda(this, [this]()
			{
				return CurrentValue.GetValue<FVector>().Z;
			})))
			.OnXChanged(SNumericVectorInputBox3D::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
			{
				FVector Vector = CurrentValue.GetValue<FVector>();
				Vector.X = InNewValue;
				CurrentValue = Vector;
			}))
			.OnYChanged(SNumericVectorInputBox3D::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
			{
				FVector Vector = CurrentValue.GetValue<FVector>();
				Vector.Y = InNewValue;
				CurrentValue = Vector;
			}))
			.OnZChanged(SNumericVectorInputBox3D::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
			{
				FVector Vector = CurrentValue.GetValue<FVector>();
				Vector.Z = InNewValue;
				CurrentValue = Vector;
			}))
			.OnXCommitted(SNumericVectorInputBox3D::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
			{
				FVector Vector = CurrentValue.GetValue<FVector>();
				Vector.X = InNewValue;
				CurrentValue = Vector;

				FString ValueStr = Vector.ToString();
				ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
				FActorIOExpressionParser::AppendBracket(ValueStr, true);
				SetLiteralValue(ValueStr);
			}))
			.OnYCommitted(SNumericVectorInputBox3D::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
			{
				FVector Vector = CurrentValue.GetValue<FVector>();
				Vector.Y = InNewValue;
				CurrentValue = Vector;

				FString ValueStr = Vector.ToString();
				ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
				FActorIOExpressionParser::AppendBracket(ValueStr, true);
				SetLiteralValue(ValueStr);
			}))
			.OnZCommitted(SNumericVectorInputBox3D::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
			{
				FVector Vector = CurrentValue.GetValue<FVector>();
				Vector.Z = InNewValue;
				CurrentValue = Vector;

				FString ValueStr = Vector.ToString();
				ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
				FActorIOExpressionParser::AppendBracket(ValueStr, true);
				SetLiteralValue(ValueStr);
			}));
	}
}

TSharedRef<SWidget> FActorIOLiteralExpressionBuilder::GenerateRotatorValueWidget(FActorIOLiteralExpression* LiteralExpr)
{
	TOptional<FRotator> ValueFromStr = LiteralExpr->GetLiteralValueAsRotator();
	CurrentValue = ValueFromStr.IsSet() ? *ValueFromStr : FRotator::ZeroRotator;

	return SNew(SNumericRotatorInputBox<FRotator::FReal>)
		.Font(IDetailLayoutBuilder::GetDetailFont())
		.bColorAxisLabels(true)
		.AllowSpin(true)
		.Roll(TAttribute<TOptional<double>>::Create(TAttribute<TOptional<double>>::FGetter::CreateSPLambda(this, [this]()
		{
			return CurrentValue.GetValue<FRotator>().Roll;
		})))
		.Pitch(TAttribute<TOptional<double>>::Create(TAttribute<TOptional<double>>::FGetter::CreateSPLambda(this, [this]()
		{
			return CurrentValue.GetValue<FRotator>().Pitch;
		})))
		.Yaw(TAttribute<TOptional<double>>::Create(TAttribute<TOptional<double>>::FGetter::CreateSPLambda(this, [this]()
		{
			return CurrentValue.GetValue<FRotator>().Yaw;
		})))
		.OnRollChanged(SNumericRotatorInputBox<FRotator::FReal>::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
		{
			FRotator Rotator = CurrentValue.GetValue<FRotator>();
			Rotator.Roll = InNewValue;
			CurrentValue = Rotator;
		}))
		.OnPitchChanged(SNumericRotatorInputBox<FRotator::FReal>::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
		{
			FRotator Rotator = CurrentValue.GetValue<FRotator>();
			Rotator.Pitch = InNewValue;
			CurrentValue = Rotator;
		}))
		.OnYawChanged(SNumericRotatorInputBox<FRotator::FReal>::FOnNumericValueChanged::CreateSPLambda(this, [this](const float InNewValue)
		{
			FRotator Rotator = CurrentValue.GetValue<FRotator>();
			Rotator.Yaw = InNewValue;
			CurrentValue = Rotator;
		}))
		.OnRollCommitted(SNumericRotatorInputBox<FRotator::FReal>::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
		{
			FRotator Rotator = CurrentValue.GetValue<FRotator>();
			Rotator.Roll = InNewValue;
			CurrentValue = Rotator;

			FString ValueStr = Rotator.ToString();
			ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
			FActorIOExpressionParser::AppendBracket(ValueStr, true);
			SetLiteralValue(ValueStr);
		}))
		.OnPitchCommitted(SNumericRotatorInputBox<FRotator::FReal>::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
		{
			FRotator Rotator = CurrentValue.GetValue<FRotator>();
			Rotator.Pitch = InNewValue;
			CurrentValue = Rotator;

			FString ValueStr = Rotator.ToString();
			ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
			FActorIOExpressionParser::AppendBracket(ValueStr, true);
			SetLiteralValue(ValueStr);
		}))
		.OnYawCommitted(SNumericRotatorInputBox<FRotator::FReal>::FOnNumericValueCommitted::CreateSPLambda(this, [this](const float InNewValue, ETextCommit::Type InCommitType)
		{
			FRotator Rotator = CurrentValue.GetValue<FRotator>();
			Rotator.Yaw = InNewValue;
			CurrentValue = Rotator;

			FString ValueStr = Rotator.ToString();
			ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
			FActorIOExpressionParser::AppendBracket(ValueStr, true);
			SetLiteralValue(ValueStr);
		}));
}

//=======================================================
//~ Begin FActorIOBlueprintFunctionExpressionBuilder
//=======================================================

TSharedRef<FActorIOExpressionDetailBuilder> FActorIOBlueprintFunctionExpressionBuilder::MakeInstance()
{
	return MakeShareable(new FActorIOBlueprintFunctionExpressionBuilder);
}

void FActorIOBlueprintFunctionExpressionBuilder::GenerateHeaderRowContent(FDetailWidgetRow& NodeRow)
{
	FActorIOExpressionDetailBuilder::GenerateHeaderRowContent(NodeRow);

	FUIAction Action_ReplaceFunction(FExecuteAction::CreateSP(this, &FActorIOBlueprintFunctionExpressionBuilder::OnClick_ReplaceFunction));
	NodeRow.AddCustomContextMenuAction(Action_ReplaceFunction,
		LOCTEXT("ExpressionEd_ReplaceFunction", "Replace Function"),
		LOCTEXT("ExpressionEd_ReplaceFunctionTooltip", "Replace the selected function"),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "GraphEditor.OverrideFunction_16x")
	);
}

void FActorIOBlueprintFunctionExpressionBuilder::GenerateChildContent(IDetailChildrenBuilder& ChildrenBuilder)
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = FunctionExpr ? FunctionExpr->GetContainer() : nullptr;
	if (!FunctionExpr || !ExprContainer) return;

	UFunction* FunctionPtr = FunctionExpr->ResolveUFunction();
	if (FunctionPtr)
	{
		UClass* FunctionClass = FunctionExpr->GetFunctionClass();
		TArray<FProperty*> FunctionParams = IActorIO::GetUFunctionInputParams(FunctionPtr);

		const int32 ExprIdx = ExprContainer->GetExpressionIdx(FunctionExpr);
		const TArray<int32> ChildExpressionIdxs = ExprContainer->GetChildExpressionIdxs(ExprIdx);
		for (int32 Idx = 0; Idx != ChildExpressionIdxs.Num(); ++Idx)
		{
			TInstancedStruct<FActorIOExpressionBase>& ChildExpr = ExprContainer->GetExpression(ChildExpressionIdxs[Idx]);
			TSharedPtr<IPropertyHandle> PropChildExpr = ParentCustomization->GetExpressionProperty(ChildExpressionIdxs[Idx]);

			FString ChildExprPropName;
			if (ChildExpr.IsValid())
			{
				ChildExpr.GetPtr()->GetMetadata(TEXT("PropName"), ChildExprPropName);
			}

			// Find the function parameter that this child expression represents.
			FProperty* Param = nullptr;
			if (!ChildExprPropName.IsEmpty())
			{
				for (FProperty* P : FunctionParams)
				{
					if (P->GetAuthoredName() == ChildExprPropName)
					{
						Param = P;
						break;
					}
				}
			}

			const FText ChildExprDisplayName = Param ? Param->GetDisplayNameText() : LOCTEXT("ExpressionEd_UnknownParamName", "<Unknown>");

			TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(ChildExpr.IsValid() ? ChildExpr.GetPtr()->GetTypeName() : NAME_None);
			Builder->SetExpression(PropChildExpr, &ChildExpr);
			Builder->SetParentCustomization(ParentCustomization);
			Builder->SetHeaderTextOverride(ChildExprDisplayName);
			Builder->SetAllowRemove(false);
			Builder->SetAllowDragDrop(false);

			if (!ChildExprPropName.IsEmpty())
			{
				// Auto assign a value provider if its ID matches the function param.
				// If set, the row will display a value selector combo box.
				// Required ID format for auto assigning: /Path/To/Class:FunctionName.ParamName

				const FString ProviderID = FunctionExpr->GetFunctionPath() + TEXT(".") + ChildExprPropName;
				FActorIOExpressionValueProviderDesc* ValueProvider = FActorIOExpressionValueProvider::Get().GetValueProvider(ProviderID);
				if (ValueProvider && ValueProvider->ValueProviderDelegate.IsBound())
				{
					TSharedRef<FActorIOLiteralExpressionBuilder> LiteralBuilder = StaticCastSharedRef<FActorIOLiteralExpressionBuilder>(Builder);
					TArray<FString> SelectableValues = ValueProvider->ValueProviderDelegate.Execute();
					LiteralBuilder->SetSelectableValues(SelectableValues);
				}
			}

			ChildrenBuilder.AddCustomBuilder(Builder);
		}
	}
	else
	{
		ChildrenBuilder.AddCustomRow(LOCTEXT("ExpressionEd_SelectFuncClassSearchText", "Class"))
		.NameContent()
		[
			SNew(SBox)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ExpressionEd_SelectFuncClass", "Class"))
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]
		]
		.ValueContent()
		[
			SNew(SClassPropertyEntryBox)
			.MetaClass(UBlueprintFunctionLibrary::StaticClass())
			.AllowNone(false)
			.AllowAbstract(false)
			.SelectedClass(this, &FActorIOBlueprintFunctionExpressionBuilder::OnGetFunctionClass)
			.OnSetClass(this, &FActorIOBlueprintFunctionExpressionBuilder::OnSetFunctionClass)
		];

		ChildrenBuilder.AddCustomRow(LOCTEXT("ExpressionEd_SelectFuncNameSearchText", "Function"))
		.NameContent()
		[
			SNew(SBox)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ExpressionEd_SelectFuncName", "Function"))
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]
		]
		.ValueContent()
		[
			SNew(SComboBox<FName>)
			.OptionsSource(&SelectableFunctions)
			.OnGenerateWidget(this, &FActorIOBlueprintFunctionExpressionBuilder::OnGenerateFunctionComboBoxWidget)
			.OnComboBoxOpening(this, &FActorIOBlueprintFunctionExpressionBuilder::OnFunctionComboBoxOpening)
			.OnSelectionChanged(this, &FActorIOBlueprintFunctionExpressionBuilder::OnFunctionComboBoxSelectionChanged)
			[
				SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text(GetFunctionDisplayName(FunctionExpr->GetFunctionName()))
				.ToolTipText(GetFunctionTooltip(FunctionExpr->GetFunctionName()))
				.ColorAndOpacity(GetFunctionDisplayColor(FunctionExpr->GetFunctionName()))
			]
		];
	}
}

void FActorIOBlueprintFunctionExpressionBuilder::RefreshHeader()
{
	FActorIOExpressionDetailBuilder::RefreshHeader();

	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (!FunctionExpr) return;

	if (!HeaderTextOverride.IsSet())
	{
		UFunction* FunctionPtr = FunctionExpr->ResolveUFunction();
		if (FunctionPtr)
		{
			FText ClassDisplayName = FunctionExpr->GetFunctionClass()->GetDisplayNameText();
			FText FuncDisplayName = FunctionPtr->GetDisplayNameText();
			FText FuncTooltip = FunctionPtr->GetToolTipText();
			if (FuncTooltip.IdenticalTo(FuncDisplayName, ETextIdenticalModeFlags::DeepCompare))
			{
				// Do not show tooltip if its just the auto generated name of the function.
				FuncTooltip = FText::GetEmpty();
			}

			HeaderText->SetText(FText::Format(LOCTEXT("ExpressionEd_FuncName", "{0} ({1})"), FuncDisplayName, ClassDisplayName));
			HeaderText->SetToolTip(SNew(SActorIOTooltip)
				.MainText(FuncTooltip)
				.Label(FText::FromString(FunctionExpr->GetFunctionClass()->GetName() + TEXT(".") + FunctionPtr->GetName())));
		}
		else
		{
			HeaderText->SetText(LOCTEXT("ExpressionEd_SelectFunc", "Select a function..."));
			HeaderText->SetToolTipText(FText::GetEmpty());
		}
	}
}

void FActorIOBlueprintFunctionExpressionBuilder::RefreshError()
{
	FActorIOExpressionDetailBuilder::RefreshError();

	if (ErrorCode == TEXT("FunctionNotFound"))
	{
		ErrorButton->SetToolTipText(LOCTEXT("ExpressionEd_FuncNotFoundTooltip", "The selected function cannot be found."));
	}
	else if (ErrorCode == TEXT("ArgumentsNeedUpdate"))
	{
		ErrorButton->SetToolTipText(LOCTEXT("ExpressionEd_FixChildExpressionsTooltip", "Child expressions are out of date. Click to fix."));
	}
}

FReply FActorIOBlueprintFunctionExpressionBuilder::OnClick_FixErrors()
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (!FunctionExpr || !PropExpression.IsValid() || !PropExpressionArray.IsValid()) return FReply::Handled();

	if (ErrorCode == TEXT("FunctionNotFound"))
	{
		// Can't really fix. User needs to select a new function.
	}
	else if (ErrorCode == TEXT("ArgumentsNeedUpdate"))
	{
		TArray<UObject*> OuterObjects;
		PropExpressionArray->GetOuterObjects(OuterObjects);

		const FScopedTransaction Transaction(LOCTEXT("FixActorIOExpression", "Fix ActorIO Expression"));
		for (UObject* OuterObject : OuterObjects)
		{
			OuterObject->Modify();
		}

		PropExpression->NotifyPreChange();
		PropExpressionArray->NotifyPreChange();

		FunctionExpr->UpdateArguments();

		PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
		PropExpressionArray->NotifyPostChange(EPropertyChangeType::ValueSet);
	}

	return FReply::Handled();
}

const UClass* FActorIOBlueprintFunctionExpressionBuilder::OnGetFunctionClass() const
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	return FunctionExpr ? FunctionExpr->GetFunctionClass() : nullptr;
}

void FActorIOBlueprintFunctionExpressionBuilder::OnSetFunctionClass(const UClass* SelectedClass)
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (!FunctionExpr || !PropExpression.IsValid() || !PropExpressionArray.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("ModifyActorIOExpression", "Modify ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpression->NotifyPreChange();
	PropExpressionArray->NotifyPreChange();

	FunctionExpr->SetFunctionClass(const_cast<UClass*>(SelectedClass), true);

	PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ValueSet);
}

TSharedRef<SWidget> FActorIOBlueprintFunctionExpressionBuilder::OnGenerateFunctionComboBoxWidget(FName InName)
{
	return SNew(STextBlock)
		.Font(IDetailLayoutBuilder::GetDetailFont())
		.Text(GetFunctionDisplayName(InName))
		.ToolTipText(GetFunctionTooltip(InName));
}

void FActorIOBlueprintFunctionExpressionBuilder::OnFunctionComboBoxOpening()
{
	UpdateSelectableFunctions();
}

void FActorIOBlueprintFunctionExpressionBuilder::OnFunctionComboBoxSelectionChanged(FName InName, ESelectInfo::Type InSelectType)
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (!FunctionExpr || !PropExpression.IsValid() || !PropExpressionArray.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("ModifyActorIOExpression", "Modify ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpression->NotifyPreChange();
	PropExpressionArray->NotifyPreChange();

	FunctionExpr->SetFunctionName(InName);

	PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ValueSet);
}

FText FActorIOBlueprintFunctionExpressionBuilder::GetFunctionDisplayName(FName InFunctionName) const
{
	return FText::FromName(InFunctionName);
}

FSlateColor FActorIOBlueprintFunctionExpressionBuilder::GetFunctionDisplayColor(FName InFunctionName) const
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (FunctionExpr)
	{
		const UClass* ClassPtr = FunctionExpr->GetFunctionClass();
		const UFunction* FunctionPtr = ClassPtr ? ClassPtr->FindFunctionByName(InFunctionName) : nullptr;
		if (ClassPtr && !FunctionPtr && InFunctionName != NAME_None)
		{
			return FStyleColors::Error;
		}
	}

	return FSlateColor::UseForeground();
}

FText FActorIOBlueprintFunctionExpressionBuilder::GetFunctionTooltip(FName InFunctionName) const
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (FunctionExpr)
	{
		const UClass* ClassPtr = FunctionExpr->GetFunctionClass();
		const UFunction* FunctionPtr = ClassPtr ? ClassPtr->FindFunctionByName(InFunctionName) : nullptr;
		if (FunctionPtr)
		{
			return FunctionPtr->GetToolTipText();
		}
	}

	return FText::GetEmpty();
}

void FActorIOBlueprintFunctionExpressionBuilder::UpdateSelectableFunctions()
{
	SelectableFunctions.Reset();

	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = FunctionExpr ? FunctionExpr->GetContainer() : nullptr;
	if (!FunctionExpr || !ExprContainer) return;

	const UClass* ClassPtr = FunctionExpr->GetFunctionClass();
	if (ClassPtr)
	{
		TArray<FName> FunctionNames;
		for (TFieldIterator<UFunction> FunctIt(ClassPtr, EFieldIteratorFlags::IncludeSuper); FunctIt; ++FunctIt)
		{
			UFunction* FunctionPtr = *FunctIt;
			if (ExprContainer->IsConditionContainer())
			{
				FProperty* ReturnProp = IActorIO::GetUFunctionReturnProperty(FunctionPtr);
				if (!CastField<FBoolProperty>(ReturnProp))
				{
					continue;
				}
			}
			else
			{
				if (!FunctionPtr->HasAnyFunctionFlags(FUNC_BlueprintCallable) || FunctionPtr->HasAnyFunctionFlags(FUNC_Delegate | FUNC_BlueprintPure))
				{
					continue;
				}
			}

			FunctionNames.Emplace(FunctionPtr->GetFName());
		}

		// Reverse iterate function names to get A-Z order.
		for (int32 Idx = FunctionNames.Num() - 1; Idx >= 0; --Idx)
		{
			SelectableFunctions.AddUnique(FunctionNames[Idx]);
		}
	}
}

void FActorIOBlueprintFunctionExpressionBuilder::OnClick_ReplaceFunction()
{
	FActorIOBlueprintFunctionExpression* FunctionExpr = Expr ? Expr->GetMutablePtr<FActorIOBlueprintFunctionExpression>() : nullptr;
	if (!FunctionExpr || !PropExpression.IsValid() || !PropExpressionArray.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("ModifyActorIOExpression", "Modify ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpression->NotifyPreChange();
	PropExpressionArray->NotifyPreChange();

	FunctionExpr->SetFunctionName(NAME_None);

	PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ValueSet);
}

//=======================================================
//~ Begin FActorIOCompareExpressionBuilder
//=======================================================

TSharedRef<FActorIOExpressionDetailBuilder> FActorIOCompareExpressionBuilder::MakeInstance()
{
	return MakeShareable(new FActorIOCompareExpressionBuilder);
}

void FActorIOCompareExpressionBuilder::GenerateHeaderRowContent(FDetailWidgetRow& NodeRow)
{
	FActorIOExpressionDetailBuilder::GenerateHeaderRowContent(NodeRow);

	ComparisonOps.Empty();
	for (int64 Index = 0; Index < StaticEnum<EActorIOComparisonOp>()->GetMaxEnumValue(); ++Index)
	{
		ComparisonOps.Add(MakeShareable(new EActorIOComparisonOp(static_cast<EActorIOComparisonOp>(Index))));
	}
}

void FActorIOCompareExpressionBuilder::GenerateChildContent(IDetailChildrenBuilder& ChildrenBuilder)
{
	FActorIOCompareExpression* CompareExpr = Expr ? Expr->GetMutablePtr<FActorIOCompareExpression>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = CompareExpr ? CompareExpr->GetContainer() : nullptr;
	if (!CompareExpr || !ExprContainer) return;

	const int32 ExprIdx = ExprContainer->GetExpressionIdx(CompareExpr);
	const TArray<int32> ChildExpressionIdxs = ExprContainer->GetChildExpressionIdxs(ExprIdx);
	if (ChildExpressionIdxs.Num() != 2)
	{
		return;
	}

	// Add row: Value A
	{
		TInstancedStruct<FActorIOExpressionBase>& ChildExpr = ExprContainer->GetExpression(ChildExpressionIdxs[0]);
		TSharedPtr<IPropertyHandle> PropChildExpr = ParentCustomization->GetExpressionProperty(ChildExpressionIdxs[0]);

		TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(ChildExpr.IsValid() ? ChildExpr.GetPtr()->GetTypeName() : NAME_None);
		Builder->SetExpression(PropChildExpr, &ChildExpr);
		Builder->SetParentCustomization(ParentCustomization);
		Builder->SetHeaderTextOverride(LOCTEXT("ExpressionEd_ComparisonValueA", "Value A"));
		Builder->SetAllowRemove(false);
		Builder->SetAllowDragDrop(false);
		ChildrenBuilder.AddCustomBuilder(Builder);
	}

	// Add row: Comparison Operator
	{
		int32 CurrentComparisonOpIdx = 0;
		for (int32 OpIdx = 0; OpIdx != ComparisonOps.Num(); ++OpIdx)
		{
			if (CompareExpr->GetComparisonOp() == *ComparisonOps[OpIdx])
			{
				CurrentComparisonOpIdx = OpIdx;
				break;
			}
		}

		FDetailWidgetRow& Row = ChildrenBuilder.AddCustomRow(LOCTEXT("ExpressionEd_ComparisonOpSearchText", "Comparison Operator"));
		Row.NameContent()
		[
			SNew(STextBlock)
			.Font(IDetailLayoutBuilder::GetDetailFont())
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			.Text(LOCTEXT("ExpressionEd_ComparisonOpName", "Comparison Operator"))
		]
		.ValueContent()
		[
			SNew(SComboBox<TSharedPtr<EActorIOComparisonOp>>)
			.OptionsSource(&ComparisonOps)
			.InitiallySelectedItem(ComparisonOps[CurrentComparisonOpIdx])
			.OnGenerateWidget(this, &FActorIOCompareExpressionBuilder::OnGenerateComparisonOpComboBoxWidget)
			.OnSelectionChanged(this, &FActorIOCompareExpressionBuilder::OnComparisonOpSelectionChanged)
			[
				SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text(GetComparisonOpDisplayName(ComparisonOps[CurrentComparisonOpIdx]))
				.ToolTipText(GetComparisonOpTooltip(ComparisonOps[CurrentComparisonOpIdx]))
			]
		];
	}

	// Add row: Value B
	{
		TInstancedStruct<FActorIOExpressionBase>& ChildExpr = ExprContainer->GetExpression(ChildExpressionIdxs[1]);
		TSharedPtr<IPropertyHandle> PropChildExpr = ParentCustomization->GetExpressionProperty(ChildExpressionIdxs[1]);

		TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(ChildExpr.IsValid() ? ChildExpr.GetPtr()->GetTypeName() : NAME_None);
		Builder->SetExpression(PropChildExpr, &ChildExpr);
		Builder->SetParentCustomization(ParentCustomization);
		Builder->SetHeaderTextOverride(LOCTEXT("ExpressionEd_ComparisonValueB", "Value B"));
		Builder->SetAllowRemove(false);
		Builder->SetAllowDragDrop(false);
		ChildrenBuilder.AddCustomBuilder(Builder);
	}
}

void FActorIOCompareExpressionBuilder::RefreshHeader()
{
	FActorIOExpressionDetailBuilder::RefreshHeader();

	if (!HeaderTextOverride.IsSet())
	{
		HeaderText->SetText(LOCTEXT("ExpressionEd_CompareName", "Compare"));
	}
}

void FActorIOCompareExpressionBuilder::RefreshError()
{
	FActorIOExpressionDetailBuilder::RefreshError();

	if (ErrorCode == TEXT("InvalidArgumentCount"))
	{
		ErrorButton->SetToolTipText(LOCTEXT("ExpressionEd_CompareInvalidArgCountTooltip", "Child expression count is invalid! You most likely have to re-create this expression."));
	}
}

TSharedRef<SWidget> FActorIOCompareExpressionBuilder::OnGenerateComparisonOpComboBoxWidget(TSharedPtr<EActorIOComparisonOp> InComparisonOp)
{
	return SNew(STextBlock)
		.Font(IDetailLayoutBuilder::GetDetailFont())
		.Text(GetComparisonOpDisplayName(InComparisonOp))
		.ToolTipText(GetComparisonOpTooltip(InComparisonOp));
}

FText FActorIOCompareExpressionBuilder::GetComparisonOpDisplayName(TSharedPtr<EActorIOComparisonOp> InComparisonOp) const
{
	switch (*InComparisonOp)
	{
	case EActorIOComparisonOp::Less:
		return FText::FromString(TEXT("<"));
	case EActorIOComparisonOp::LessOrEqual:
		return FText::FromString(TEXT("<="));
	case EActorIOComparisonOp::Equal:
		return FText::FromString(TEXT("=="));
	case EActorIOComparisonOp::NotEqual:
		return FText::FromString(TEXT("!="));
	case EActorIOComparisonOp::GreaterOrEqual:
		return FText::FromString(TEXT(">="));
	case EActorIOComparisonOp::Greater:
		return FText::FromString(TEXT(">"));
	default:
		return FText::FromString(TEXT("??"));
	}
}

FText FActorIOCompareExpressionBuilder::GetComparisonOpTooltip(TSharedPtr<EActorIOComparisonOp> InComparisonOp) const
{
	switch (*InComparisonOp)
	{
	case EActorIOComparisonOp::Less:
		return LOCTEXT("ExpressionEd_ComparisonOpTooltip_Less", "Less Than");
	case EActorIOComparisonOp::LessOrEqual:
		return LOCTEXT("ExpressionEd_ComparisonOpTooltip_LessOrEqual", "Less Than or Equal");
	case EActorIOComparisonOp::Equal:
		return LOCTEXT("ExpressionEd_ComparisonOpTooltip_Equal", "Equal");
	case EActorIOComparisonOp::NotEqual:
		return LOCTEXT("ExpressionEd_ComparisonOpTooltip_NotEqual", "Not Equal");
	case EActorIOComparisonOp::GreaterOrEqual:
		return LOCTEXT("ExpressionEd_ComparisonOpTooltip_GreaterOrEqual", "Greater Than or Equal");
	case EActorIOComparisonOp::Greater:
		return LOCTEXT("ExpressionEd_ComparisonOpTooltip_Greater", "Greater Than");
	default:
		return FText::GetEmpty();
	}
}

void FActorIOCompareExpressionBuilder::OnComparisonOpSelectionChanged(TSharedPtr<EActorIOComparisonOp> InComparisonOp, ESelectInfo::Type InSelectType)
{
	FActorIOCompareExpression* CompareExpr = Expr ? Expr->GetMutablePtr<FActorIOCompareExpression>() : nullptr;
	if (!CompareExpr || !InComparisonOp.IsValid() || !PropExpression.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpression->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("ModifyActorIOExpression", "Modify ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpression->NotifyPreChange();

	CompareExpr->SetComparisonOp(*InComparisonOp);

	PropExpression->NotifyPostChange(EPropertyChangeType::ValueSet);
}

//=======================================================
//~ Begin FActorIOGroupExpressionBuilder
//=======================================================

TSharedRef<FActorIOExpressionDetailBuilder> FActorIOGroupExpressionBuilder::MakeInstance()
{
	TSharedRef<FActorIOGroupExpressionBuilder> Builder = MakeShareable(new FActorIOGroupExpressionBuilder);
	Builder->SetAllowDragDropOnto(true);
	return Builder;
}

void FActorIOGroupExpressionBuilder::GenerateHeaderRowContent(FDetailWidgetRow& NodeRow)
{
	FActorIOExpressionDetailBuilder::GenerateHeaderRowContent(NodeRow);

	if (ExtensionBox.IsValid())
	{
		ExtensionBox->InsertSlot(1)
		.Padding(4.0f, 1.0f, 0.0f, 1.0f)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.AutoWidth()
		[
			SNew(SComboButton)
			.ComboButtonStyle(FAppStyle::Get(), "SimpleComboButtonWithIcon")
			.HasDownArrow(false)
			.MenuPlacement(EMenuPlacement::MenuPlacement_CenteredAboveAnchor)
			.MenuContent()
			[
				GenerateAddExpressionMenu()
			]
			.ButtonContent()
			[
				SNew(SImage)
				.Image(FAppStyle::GetBrush("Icons.PlusCircle"))
				.ColorAndOpacity(FSlateColor::UseForeground())
				.ToolTipText(LOCTEXT("ExpressionEd_AddExpression", "Add Expression"))
			]
		];
	}
}

void FActorIOGroupExpressionBuilder::GenerateChildContent(IDetailChildrenBuilder& ChildrenBuilder)
{
	FActorIOGroupExpression* GroupExpr = Expr ? Expr->GetMutablePtr<FActorIOGroupExpression>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = GroupExpr ? GroupExpr->GetContainer() : nullptr;
	if (!GroupExpr || !ExprContainer) return;

	const int32 ExprIdx = ExprContainer->GetExpressionIdx(GroupExpr);
	for (int32 ChildIdx : ExprContainer->GetChildExpressionIdxs(ExprIdx))
	{
		TInstancedStruct<FActorIOExpressionBase>& ChildExpr = ExprContainer->GetExpression(ChildIdx);
		TSharedPtr<IPropertyHandle> PropChildExpr = ParentCustomization->GetExpressionProperty(ChildIdx);

		TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(ChildExpr.IsValid() ? ChildExpr.GetPtr()->GetTypeName() : NAME_None);
		Builder->SetExpression(PropChildExpr, &ChildExpr);
		Builder->SetParentCustomization(ParentCustomization);
		ChildrenBuilder.AddCustomBuilder(Builder);
	}
}

void FActorIOGroupExpressionBuilder::RefreshHeader()
{
	FActorIOExpressionDetailBuilder::RefreshHeader();

	if (!HeaderTextOverride.IsSet())
	{
		if (NegatePrefix.IsValid())
		{
			NegatePrefix->SetVisibility(EVisibility::Collapsed);
		}

		FActorIOGroupExpression* GroupExpr = Expr ? Expr->GetMutablePtr<FActorIOGroupExpression>() : nullptr;
		if (GroupExpr && GroupExpr->IsNegated())
		{
			HeaderText->SetText(LOCTEXT("ExpressionEd_GroupNameNegated", "OR"));
			HeaderText->SetToolTipText(LOCTEXT("ExpressionEd_GroupTooltipNegated", "OR group: True if ANY of its child expressions are true."));
		}
		else
		{
			HeaderText->SetText(LOCTEXT("ExpressionEd_GroupName", "AND"));
			HeaderText->SetToolTipText(LOCTEXT("ExpressionEd_GroupTooltip", "AND group: True if ALL of its child expressions are true."));
		}
	}
}

TSharedRef<SWidget> FActorIOGroupExpressionBuilder::GenerateAddExpressionMenu()
{
	FActorIOGroupExpression* GroupExpr = Expr ? Expr->GetMutablePtr<FActorIOGroupExpression>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = GroupExpr ? GroupExpr->GetContainer() : nullptr;
	if (!GroupExpr || !ExprContainer) return SNullWidget::NullWidget;

	FMenuBuilder MenuBuilder(true, NULL, NULL);
	MenuBuilder.BeginSection(TEXT("AddExpression"), LOCTEXT("ExpressionEd_AddExpression_SectionText", "Add Expression"));

	FActorIOExpressionRegistry& ExprRegistry = FActorIOExpressionRegistry::Get();
	FActorIOExpressionBuilderRegistry& ExprBuilderRegistry = FActorIOExpressionBuilderRegistry::Get();

	for (const auto& Elem : ExprRegistry.GetExpressions())
	{
		const FActorIOExpressionDesc ExprDesc = Elem.Value;
		const FActorIOExpressionBuilderDesc* ExprBuilderDesc = ExprBuilderRegistry.GetExpressionBuilder(Elem.Key);

		const bool bCanAddToContainer = ExprContainer->IsConditionContainer() ? ExprBuilderDesc->bCanAddToConditionContainer : ExprBuilderDesc->bCanAddToActionContainer;
		if (bCanAddToContainer)
		{
			MenuBuilder.AddMenuEntry
			(
				FText::Format(LOCTEXT("ExpressionEd_AddExpression_Entry", "Add {0}"), ExprDesc.DisplayName),
				FText::GetEmpty(),
				FSlateIcon(),
				FExecuteAction::CreateSP(this, &FActorIOGroupExpressionBuilder::OnClick_AddExpression, ExprDesc.Keywords[0])
			);
		}
	}

	MenuBuilder.EndSection();
	return MenuBuilder.MakeWidget();
}

void FActorIOGroupExpressionBuilder::OnClick_AddExpression(FString InKeyword)
{
	FActorIOGroupExpression* GroupExpr = Expr ? Expr->GetMutablePtr<FActorIOGroupExpression>() : nullptr;
	FActorIOExpressionContainer* ExprContainer = GroupExpr ? GroupExpr->GetContainer() : nullptr;
	if (!GroupExpr || !ExprContainer || !PropExpressionArray.IsValid()) return;

	TInstancedStruct<FActorIOExpressionBase> NewExprInstance = FActorIOExpressionParser::NewExpressionFromKeyword(InKeyword);
	if (!NewExprInstance.IsValid()) return;

	TArray<UObject*> OuterObjects;
	PropExpressionArray->GetOuterObjects(OuterObjects);

	const FScopedTransaction Transaction(LOCTEXT("AddActorIOExpression", "Add ActorIO Expression"));
	for (UObject* OuterObject : OuterObjects)
	{
		OuterObject->Modify();
	}

	PropExpressionArray->NotifyPreChange();

	const int32 ExprIdx = ExprContainer->GetExpressionIdx(GroupExpr);
	ExprContainer->AddExpression(NewExprInstance, ExprIdx);

	PropExpressionArray->NotifyPostChange(EPropertyChangeType::ArrayAdd);
}

//=======================================================
//~ Begin FActorIOInvalidExpressionBuilder
//=======================================================

TSharedRef<FActorIOExpressionDetailBuilder> FActorIOInvalidExpressionBuilder::MakeInstance()
{
	TSharedRef<FActorIOInvalidExpressionBuilder> Builder = MakeShareable(new FActorIOInvalidExpressionBuilder);
	Builder->SetAllowDragDrop(false);
	return Builder;
}

void FActorIOInvalidExpressionBuilder::GenerateChildContent(IDetailChildrenBuilder& ChildrenBuilder)
{
	FActorIOExpressionContainer* ExprContainer = ParentCustomization ? ParentCustomization->GetContainerData() : nullptr;
	if (!ExprContainer || !PropExpression.IsValid() || !PropExpressionArray.IsValid()) return;

	const int32 ExprIdx = PropExpression->GetIndexInArray();
	for (int32 ChildIdx : ExprContainer->GetChildExpressionIdxs(ExprIdx))
	{
		TInstancedStruct<FActorIOExpressionBase>& ChildExpr = ExprContainer->GetExpression(ChildIdx);
		TSharedPtr<IPropertyHandle> PropChildExpr = ParentCustomization->GetExpressionProperty(ChildIdx);

		TSharedRef<FActorIOExpressionDetailBuilder> Builder = FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(ChildExpr.IsValid() ? ChildExpr.GetPtr()->GetTypeName() : NAME_None);
		Builder->SetExpression(PropChildExpr, &ChildExpr);
		Builder->SetParentCustomization(ParentCustomization);
		Builder->SetAllowEdit(false);
		Builder->SetAllowRemove(false);
		Builder->SetAllowDragDrop(false);
		ChildrenBuilder.AddCustomBuilder(Builder);
	}
}

void FActorIOInvalidExpressionBuilder::RefreshHeader()
{
	FActorIOExpressionDetailBuilder::RefreshHeader();

	HeaderText->SetText(LOCTEXT("ExpressionEd_InvalidExpression", "Unknown expression!"));
	HeaderText->SetColorAndOpacity(FStyleColors::Error);
}

//=======================================================
//~ Begin FActorIODetailCustomizationHelper
//=======================================================

TSharedRef<FActorIOExpressionDetailBuilder> FActorIODetailCustomizationHelper::NewExpressionDetailBuilderOfType(FName TypeName)
{
	FActorIOExpressionBuilderRegistry& Registry = FActorIOExpressionBuilderRegistry::Get();
	FActorIOExpressionBuilderDesc* Desc = Registry.GetExpressionBuilder(TypeName);
	if (Desc)
	{
		return Desc->DetailBuilderDelegate.Execute();
	}

	return FActorIOInvalidExpressionBuilder::MakeInstance();
}

#undef LOCTEXT_NAMESPACE
