// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#include "Expressions/ActorIOExpressionRegistry.h"
#include "ActorIOModule.h"

FActorIOExpressionRegistry& FActorIOExpressionRegistry::Get()
{
	return *FActorIOModule::Get().GetExpressionRegistry();
}

void FActorIOExpressionRegistry::RegisterExpression(FName TypeName, const FText& DisplayName, const FOnGetExpressionInstance& InstanceDelegate, const FString& Keywords)
{
	if (TypeName == NAME_None || !InstanceDelegate.IsBound() || Keywords.IsEmpty())
	{
		ensureAlwaysMsgf(false, TEXT("Expression type, instance delegate, and at least one keyword must be provided."));
		return;
	}

	FActorIOExpressionDesc Desc;
	Desc.DisplayName = DisplayName;
	Desc.InstanceDelegate = InstanceDelegate;
	Keywords.ParseIntoArray(Desc.Keywords, TEXT(","));

	ExpressionsMap.Add(TypeName, Desc);
}

void FActorIOExpressionRegistry::UnregisterExpression(FName TypeName)
{
	ExpressionsMap.Remove(TypeName);
}
