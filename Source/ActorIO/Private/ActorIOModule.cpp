// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#include "ActorIOModule.h"
#include "Expressions/ActorIOExpressions.h"
#include "Expressions/ActorIOExpressionRegistry.h"

IMPLEMENT_MODULE(FActorIOModule, ActorIO)

#define LOCTEXT_NAMESPACE "ActorIO"

FActorIOModule& FActorIOModule::Get()
{
	return FModuleManager::GetModuleChecked<FActorIOModule>("ActorIO");
}

void FActorIOModule::StartupModule()
{
	ExpressionRegistry = MakeUnique<FActorIOExpressionRegistry>();
	ExpressionRegistry->RegisterExpression("Literal", LOCTEXT("LiteralExpressionName", "Literal"), FOnGetExpressionInstance::CreateStatic(FActorIOLiteralExpression::MakeInstance), TEXT("val"));
	ExpressionRegistry->RegisterExpression("BlueprintFunction", LOCTEXT("BlueprintFunctionExpressionName", "Blueprint Function"), FOnGetExpressionInstance::CreateStatic(FActorIOBlueprintFunctionExpression::MakeInstance), TEXT("bpfunc"));
	ExpressionRegistry->RegisterExpression("Compare", LOCTEXT("CompareExpressionName", "Compare"), FOnGetExpressionInstance::CreateStatic(FActorIOCompareExpression::MakeInstance), TEXT("eq,ne,lt,le,gt,ge"));
	ExpressionRegistry->RegisterExpression("Group", LOCTEXT("GroupExpressionName", "Group"), FOnGetExpressionInstance::CreateStatic(FActorIOGroupExpression::MakeInstance), TEXT("and,or"));
}

void FActorIOModule::ShutdownModule()
{
	ExpressionRegistry.Reset();
}

#undef LOCTEXT_NAMESPACE
