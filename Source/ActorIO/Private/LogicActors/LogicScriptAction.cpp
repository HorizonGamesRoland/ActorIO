// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#include "LogicActors/LogicScriptAction.h"
#include "Expressions/ActorIOExpressions.h"
#include "Logging/MessageLog.h"
#include "Misc/UObjectToken.h"

#define LOCTEXT_NAMESPACE "ActorIO"

ALogicScriptAction::ALogicScriptAction()
{
	Actions.SetIsConditionContainer(false);
	Actions.AddExpression(FActorIOGroupExpression::MakeInstance(TEXT("and")), INDEX_NONE);

#if WITH_EDITORONLY_DATA
	ConstructorHelpers::FObjectFinderOptional<UTexture2D> SpriteTexture(TEXT("/ActorIO/AssetIcons/S_ScriptAction"));
	if (SpriteComponent && SpriteTexture.Succeeded())
	{
		SpriteComponent->SetSprite(SpriteTexture.Get());
		SpriteComponent->SetRelativeScale3D_Direct(FVector(1.0f));
	}
#endif
}

void ALogicScriptAction::RegisterIOEvents(FActorIOEventList& EventRegistry)
{
	EventRegistry.RegisterEvent(FActorIOEvent()
		.SetId(TEXT("ALogicScriptAction::OnExecute"))
		.SetDisplayName(LOCTEXT("LogicScriptAction.OnExecute", "OnExecute"))
		.SetTooltipText(LOCTEXT("LogicScriptAction.OnExecuteTooltip", "Event when the actions are executed."))
		.SetMulticastDelegate(this, &OnExecute));
}

void ALogicScriptAction::RegisterIOFunctions(FActorIOFunctionList& FunctionRegistry)
{
	FunctionRegistry.RegisterFunction(FActorIOFunction()
		.SetId(TEXT("ALogicScriptAction::Execute"))
		.SetDisplayName(LOCTEXT("LogicScriptAction.Execute", "Execute"))
		.SetTooltipText(LOCTEXT("LogicScriptAction.ExecuteTooltip", "Execute the actions and fire the 'OnExecute' event."))
		.SetFunction(TEXT("Execute")));
}

#if WITH_EDITOR
void ALogicScriptAction::CheckForErrors()
{
	Super::CheckForErrors();

	TArray<TTuple<int32, FString>> ErrorCodes = Actions.GetErrors();
	if (!ErrorCodes.IsEmpty())
	{
		FMessageLog("MapCheck").Error()
			->AddToken(FTextToken::Create(LOCTEXT("MapCheck_Message_IOPrefix", "[I/O]")))
			->AddToken(FUObjectToken::Create(this))
			->AddToken(FTextToken::Create(FText::Format(LOCTEXT("MapCheck_Message_IOExpressionContainerError", "contains {0} expression(s) with errors."), FText::AsNumber(ErrorCodes.Num()))));
	}
}
#endif

bool ALogicScriptAction::Execute()
{
	bool bResult = Actions.Evaluate(this);
	OnExecute.Broadcast();

	return bResult;
}

#undef LOCTEXT_NAMESPACE
