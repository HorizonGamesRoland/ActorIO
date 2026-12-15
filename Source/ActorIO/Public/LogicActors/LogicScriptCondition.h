// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#pragma once

#include "ActorIO.h"
#include "LogicActors/LogicActorBase.h"
#include "Expressions/ActorIOExpressionContainer.h"
#include "LogicScriptCondition.generated.h"

/**
 * An actor that evaluates a list of conditions and fires the appropriate pass or fail output event.
 * Each condition is an expression that can execute blueprint functions.
 */
UCLASS()
class ACTORIO_API ALogicScriptCondition : public ALogicActorBase
{
	GENERATED_BODY()

public:

	/** Default constructor. */
	ALogicScriptCondition();

public:

	/** Event when the condition passes after 'Test' is called. */
	UPROPERTY(BlueprintAssignable, Category = "Events")
	FSimpleActionDelegate OnPass;

	/** Event when the condition fails after 'Test' is called. */
	UPROPERTY(BlueprintAssignable, Category = "Events")
	FSimpleActionDelegate OnFail;

protected:

	/** Expressions that make up the condition. */
	UPROPERTY(EditInstanceOnly, Category = "Script Condition", meta = (HideRootExpression))
	FActorIOExpressionContainer Conditions;

public:

	//~ Begin ALogicActorBase Interface
	virtual void RegisterIOEvents(FActorIOEventList& EventRegistry) override;
	virtual void RegisterIOFunctions(FActorIOFunctionList& FunctionRegistry) override;
#if WITH_EDITOR
	virtual void CheckForErrors() override;
#endif
	//~ End ALogicActorBase Interface

public:

	/** Test the condition and fire 'OnPass' or 'OnFail' based on the result. */
	UFUNCTION(BlueprintCallable, Category = "LogicActors|LogicScriptCondition")
	void Test();
};
