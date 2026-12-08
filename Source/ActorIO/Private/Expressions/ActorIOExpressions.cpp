// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

#include "Expressions/ActorIOExpressions.h"
#include "Expressions/ActorIOExpressionContainer.h"
#include "ActorIOSubsystemBase.h"
#include "Misc/EngineVersionComparison.h"

#if UE_VERSION_NEWER_THAN(5, 6, ENGINE_PATCH_VERSION)
#include "Misc/StringOutputDevice.h"
#endif

//=======================================================
//~ Begin FActorIOLiteralExpression
//=======================================================

TInstancedStruct<FActorIOExpressionBase> FActorIOLiteralExpression::MakeInstance(const FString& Keyword)
{
	TInstancedStruct<FActorIOExpressionBase> OutInstance;
	OutInstance.InitializeAs<FActorIOLiteralExpression>();
	return OutInstance;
}

bool FActorIOLiteralExpression::InitFromString(const FString& Str)
{
	// Example valid strings:
	// - val()
	// - val(1.0)
	// - val(Hello World)

	FString Prefix;
	FString Data;
	if (!FActorIOExpressionParser::ParseBracket(Str, Prefix, Data))
	{
		return false;
	}

	if (Prefix != TEXT("val"))
	{
		return false;
	}

	LiteralValue = Data;
	return true;
}

FString FActorIOLiteralExpression::ToString() const
{
	return FString::Printf(TEXT("val(%s)"), *LiteralValue);
}

bool FActorIOLiteralExpression::Evaluate(FExpressionEvaluationContext& InContext, FString& OutReturnValue)
{
	// Replace named argument with its actual value.
	if (LiteralValue.StartsWith(NAMEDARGUMENT_PREFIX) && InContext.NamedArguments.Contains(LiteralValue))
	{
		const FString NamedArgValue = InContext.NamedArguments[LiteralValue];
		OutReturnValue = NamedArgValue;
	}
	else
	{
		OutReturnValue = LiteralValue;
	}

	// Always return an empty quoted string at the very least.
	// This is needed to preserve parameter order when literals are used as function arguments.
	if (OutReturnValue.IsEmpty())
	{
		OutReturnValue = TEXT("\"\"");
	}

	return true;
}

FString FActorIOLiteralExpression::CheckForErrors() const
{
	FString PropType;
	GetMetadata(TEXT("PropType"), PropType);
	if (!PropType.IsEmpty())
	{
		if (!CheckValueValidForPropType(PropType))
		{
			return TEXT("InvalidValueForPropType");
		}
	}

	if (!LiteralValue.IsEmpty() && LiteralValue.Contains(TEXT(" ")))
	{
		const int32 LastCharIndex = LiteralValue.Len() - 1;
		if (LiteralValue[0] != '"' || LiteralValue[LastCharIndex] != '"')
		{
			return TEXT("UnquotedWhitespace");
		}
	}

	return TEXT("");
}

TOptional<int32> FActorIOLiteralExpression::GetLiteralValueAsInt32() const
{
	if (!LiteralValue.IsEmpty() && LiteralValue.IsNumeric())
	{
		return FCString::Atoi(*LiteralValue);
	}

	return TOptional<int32>();
}

TOptional<float> FActorIOLiteralExpression::GetLiteralValueAsFloat() const
{
	if (!LiteralValue.IsEmpty() && LiteralValue.IsNumeric())
	{
		return FCString::Atof(*LiteralValue);
	}

	return TOptional<float>();
}

TOptional<bool> FActorIOLiteralExpression::GetLiteralValueAsBool() const
{
	const FCoreTexts& CoreTexts = FCoreTexts::Get();

	// FString::ToBool supports more edge cases, but these should be enough.
	if (LiteralValue == TEXT("True")
		|| LiteralValue == TEXT("Yes")
		|| LiteralValue == TEXT("On")
		|| LiteralValue == *(CoreTexts.True.ToString())
		|| LiteralValue == *(CoreTexts.Yes.ToString()))
	{
		return LiteralValue.ToBool();
	}
	else if (LiteralValue == TEXT("False")
		|| LiteralValue == TEXT("No")
		|| LiteralValue == TEXT("Off")
		|| LiteralValue == *(CoreTexts.False.ToString())
		|| LiteralValue == *(CoreTexts.No.ToString()))
	{
		return LiteralValue.ToBool();
	}
	
	return TOptional<bool>();
}

TOptional<FVector> FActorIOLiteralExpression::GetLiteralValueAsVector() const
{
	FString Prefix;
	FString Data;
	if (FActorIOExpressionParser::ParseBracket(LiteralValue, Prefix, Data))
	{
		FVector VectorFromStr;
		if (VectorFromStr.InitFromString(Data))
		{
			return VectorFromStr;
		}
	}

	return TOptional<FVector>();
}

TOptional<FVector2D> FActorIOLiteralExpression::GetLiteralValueAsVector2D() const
{
	FString Prefix;
	FString Data;
	if (FActorIOExpressionParser::ParseBracket(LiteralValue, Prefix, Data))
	{
		FVector2D VectorFromStr;
		if (VectorFromStr.InitFromString(Data))
		{
			return VectorFromStr;
		}
	}

	return TOptional<FVector2D>();
}

TOptional<FRotator> FActorIOLiteralExpression::GetLiteralValueAsRotator() const
{
	FString Prefix;
	FString Data;
	if (FActorIOExpressionParser::ParseBracket(LiteralValue, Prefix, Data))
	{
		FRotator RotatorFromStr;
		if (RotatorFromStr.InitFromString(Data))
		{
			return RotatorFromStr;
		}
	}

	return TOptional<FRotator>();
}

void FActorIOLiteralExpression::SetLiteralValueToDefault()
{
	FString PropType;
	GetMetadata(TEXT("PropType"), PropType);
	if (!PropType.IsEmpty())
	{
		TOptional<FString> DefaultValueStr = GetDefaultValueForPropType(PropType);
		if (DefaultValueStr.IsSet())
		{
			SetLiteralValue(*DefaultValueStr);
			return;
		}
	}

	SetLiteralValue(TEXT(""));
}

TOptional<FString> FActorIOLiteralExpression::GetDefaultValueForPropType(const FString& InPropType) const
{
	TOptional<FString> OutValue;
	if (InPropType == TEXT("Int32") || InPropType == TEXT("Int64"))
	{
		OutValue = TEXT("0");
		return OutValue;
	}
	else if (InPropType == TEXT("Float") || InPropType == TEXT("Double"))
	{
		OutValue = TEXT("0.0");
		return OutValue;
	}
	else if (InPropType == TEXT("Bool"))
	{
		OutValue = TEXT("False");
		return OutValue;
	}
	else if (InPropType == TEXT("FVector"))
	{
		FString ValueStr = FVector::ZeroVector.ToString();
		ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
		OutValue = TEXT("(") + ValueStr + TEXT(")");
		return OutValue;
	}
	else if (InPropType == TEXT("FVector2D"))
	{
		FString ValueStr = FVector2D::ZeroVector.ToString();
		ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
		OutValue = TEXT("(") + ValueStr + TEXT(")");
		return OutValue;
	}
	else if (InPropType == TEXT("FRotator"))
	{
		FString ValueStr = FRotator::ZeroRotator.ToString();
		ValueStr.ReplaceInline(TEXT(" "), TEXT(","));
		OutValue = TEXT("(") + ValueStr + TEXT(")");
		return OutValue;
	}

	return OutValue;
}

bool FActorIOLiteralExpression::CheckValueValidForPropType(const FString& InPropType) const
{
	if (InPropType == TEXT("Int32") || InPropType == TEXT("Int64"))
	{
		TOptional<int32> ValueFromStr = GetLiteralValueAsInt32();
		return ValueFromStr.IsSet();
	}
	else if (InPropType == TEXT("Float") || InPropType == TEXT("Double"))
	{
		TOptional<float> ValueFromStr = GetLiteralValueAsFloat();
		return ValueFromStr.IsSet();
	}
	else if (InPropType == TEXT("Bool"))
	{
		TOptional<bool> ValueFromStr = GetLiteralValueAsBool();
		return ValueFromStr.IsSet();
	}
	else if (InPropType == TEXT("FVector"))
	{
		TOptional<FVector> ValueFromStr = GetLiteralValueAsVector();
		return ValueFromStr.IsSet();
	}
	else if (InPropType == TEXT("FVector2D"))
	{
		TOptional<FVector2D> ValueFromStr = GetLiteralValueAsVector2D();
		return ValueFromStr.IsSet();
	}
	else if (InPropType == TEXT("FRotator"))
	{
		TOptional<FRotator> ValueFromStr = GetLiteralValueAsRotator();
		return ValueFromStr.IsSet();
	}

	return true;
}

//=======================================================
//~ Begin FActorIOBlueprintFunctionExpression
//=======================================================

TInstancedStruct<FActorIOExpressionBase> FActorIOBlueprintFunctionExpression::MakeInstance(const FString& Keyword)
{
	TInstancedStruct<FActorIOExpressionBase> OutInstance;
	OutInstance.InitializeAs<FActorIOBlueprintFunctionExpression>();
	return OutInstance;
}

bool FActorIOBlueprintFunctionExpression::InitFromString(const FString& Str)
{
	// Example valid strings:
	// - bpfunc()
	// - bpfunc(/Script/BP_ExpressionLib_C:TestFunction()
	// - bpfunc(not(/Script/BP_ExpressionLib_C:TestFunction(bpfunc(/Script/BP_ExpressionLib_C:ConstTrue),val(1.0))))

	FString Prefix;
	FString Data;
	if (!FActorIOExpressionParser::ParseBracket(Str, Prefix, Data))
	{
		return false;
	}

	if (Prefix != TEXT("bpfunc"))
	{
		return false;
	}

	if (!Data.IsEmpty())
	{
		FString FuncData = Data;
		FString ChildsData;
		if (FActorIOExpressionParser::ParseBracket(FuncData, Prefix, Data))
		{
			bNegated = Prefix == TEXT("not");
			if (bNegated)
			{
				FuncData = Data;
				if (FActorIOExpressionParser::ParseBracket(FuncData, Prefix, Data))
				{
					FuncData = Prefix;
					ChildsData = Data;
				}
			}
			else
			{
				FuncData = Prefix;
				ChildsData = Data;
			}
		}

		FString ClassPathStr;
		FString FunctionNameStr;
		if (!FuncData.Split(TEXT(":"), &ClassPathStr, &FunctionNameStr))
		{
			return false;
		}

		FSoftObjectPath ClassPath = ClassPathStr;
		ClassPath.FixupCoreRedirects();

		UClass* ResolvedClass = nullptr;
		if (ClassPath.IsValid())
		{
			ResolvedClass = Cast<UClass>(ClassPath.ResolveObject());
			if (!ResolvedClass)
			{
				ResolvedClass = Cast<UClass>(ClassPath.TryLoad());
			}
		}

		if (!ResolvedClass)
		{
			UE_LOG(LogActorIO, Error, TEXT("%s - Could not resolve class: %s"), ANSI_TO_TCHAR(__FUNCTION__), *ClassPath.ToString());
			return false;
		}

		FunctionClass = ResolvedClass;
		FunctionName = FName(*FunctionNameStr, FNAME_Find);

		UFunction* FunctionPtr = ResolveUFunction();
		if (FunctionPtr)
		{
			InitChildExpressionsFromString(ChildsData);
		}
	}

	return true;
}

bool FActorIOBlueprintFunctionExpression::InitChildExpressionsFromString(const FString& Str)
{
	if (!Super::InitChildExpressionsFromString(Str))
	{
		return false;
	}

	UFunction* FunctionPtr = ResolveUFunction();
	if (FunctionPtr)
	{
		// Initialize child expression property name and type metadata.
		// This is needed because we are initializing from string directly, which doesn't contain that information.
		// It is possible that the expression's value isn't valid for the given property type. If so, the editor will show an error so we are not handling it here.

		const int32 SelfIdx = GetContainer()->GetExpressionIdx(this);
		TArray<int32> ChildExprIdxs = GetContainer()->GetChildExpressionIdxs(SelfIdx);

		TArray<FProperty*> FunctionParams = IActorIO::GetUFunctionInputParams(FunctionPtr);
		for (int32 ParamIdx = 0; ParamIdx != FunctionParams.Num(); ++ParamIdx)
		{
			if (!ChildExprIdxs.IsValidIndex(ParamIdx))
			{
				break;
			}

			FString ExtendedTypeText;
			FString PropType = FunctionParams[ParamIdx]->GetCPPType(&ExtendedTypeText) + ExtendedTypeText;
			FString PropName = FunctionParams[ParamIdx]->GetAuthoredName();

			FActorIOExpressionBase* ChildExpr = GetContainer()->GetExpressionPtr(ChildExprIdxs[ParamIdx]);
			ChildExpr->SetMetadata(TEXT("PropName"), PropName);
			ChildExpr->SetMetadata(TEXT("PropType"), PropType);
		}
	}

	return true;
}

FString FActorIOBlueprintFunctionExpression::ToString() const
{
	FString FuncData = GetFunctionPath();
	
	FString ChildsData = ChildExpressionsToString();
	if (!ChildsData.IsEmpty())
	{
		FuncData += FString::Printf(TEXT("(%s)"), *ChildsData);
	}

	if (bNegated)
	{
		FString DataToWrap = FuncData;
		FuncData = FString::Printf(TEXT("not(%s)"), *DataToWrap);
	}

	return FString::Printf(TEXT("bpfunc(%s)"), *FuncData);
}

bool FActorIOBlueprintFunctionExpression::Evaluate(FExpressionEvaluationContext& InContext, FString& OutReturnValue)
{
	OutReturnValue.Empty();

	UClass* ClassPtr = FunctionClass.Get();
	UFunction* FunctionPtr = ResolveUFunction();
	if (!FunctionPtr)
	{
		return false;
	}

	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return false;

	UActorIOSubsystemBase* IOSubsystem = UActorIOSubsystemBase::Get(InContext.Executor);
	if (!IOSubsystem) return false;

	// Start building the command by getting the quoted name of the function.
	// Quotes are needed to support function names with whitespaces.
	FString Command = FunctionName.ToString();
	FActorIOExpressionParser::AppendQuotes(Command);

	// Go through child expressions and append their results for use as parameters.
	const int32 SelfIdx = ExprContainer->GetExpressionIdx(this);
	const TArray<int32> ChildExprIdxs = ExprContainer->GetChildExpressionIdxs(SelfIdx);
	for (int32 Idx = 0; Idx != ChildExprIdxs.Num(); ++Idx)
	{
		FActorIOExpressionBase* Expr = ExprContainer->GetExpressionPtr(ChildExprIdxs[Idx]);
		FString ReturnValue;
		if (!Expr || !Expr->Evaluate(InContext, ReturnValue))
		{
			return false;
		}

		Command += TEXT(" ");
		Command += ReturnValue;
	}

	// Property accessor to read the returned value.
	const TFunction<void(FProperty*, uint8*)> ReturnPropertyAccessor = [&](FProperty* ReturnProperty, uint8* Container)
	{
		if (ReturnProperty)
		{
			// Handle bool properties separately to support negation.
			if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(ReturnProperty))
			{
				bool bValue = BoolProperty->GetPropertyValue_InContainer(Container);
				if (bNegated)
				{
					bValue = !bValue;
				}

				OutReturnValue = bValue ? TEXT("True") : TEXT("False");
			}
			else
			{
				ReturnProperty->ExportTextItem_InContainer(OutReturnValue, Container, nullptr, nullptr, PPF_Delimited);
			}
		}
	};

	FStringOutputDevice Ar;
	bool bResult = IOSubsystem->ExecuteCommand(ClassPtr->GetDefaultObject(), *Command, Ar, IOSubsystem, ReturnPropertyAccessor);

	// Log execution errors.
	if (!Ar.IsEmpty())
	{
		IActorIO::ExecutionError(DebugIOActions, ELogVerbosity::Error, Ar);
	}

	return bResult;
}

FString FActorIOBlueprintFunctionExpression::CheckForErrors() const
{
	if (FunctionName != NAME_None)
	{
		UClass* ClassPtr = FunctionClass.Get();
		UFunction* FunctionPtr = ResolveUFunction();
		if (ClassPtr && !FunctionPtr)
		{
			return TEXT("FunctionNotFound");
		}
	}

	if (CheckArgumentsNeedUpdate())
	{
		return TEXT("ArgumentsNeedUpdate");
	}

	return TEXT("");
}

void FActorIOBlueprintFunctionExpression::SetFunctionClass(UClass* InClassPtr, bool bResetFunctionName)
{
	if (FunctionClass != InClassPtr)
	{
		FunctionClass = InClassPtr;
		if (bResetFunctionName)
		{
			FunctionName = NAME_None;
		}

		UpdateArguments();
	}
}

void FActorIOBlueprintFunctionExpression::SetFunctionName(FName InFunctionName)
{
	if (FunctionName != InFunctionName)
	{
		FunctionName = InFunctionName;
		UpdateArguments();
	}
}

FString FActorIOBlueprintFunctionExpression::GetFunctionPath() const
{
	FString OutPath;
	if (FunctionClass && FunctionName != NAME_None)
	{
		OutPath += FunctionClass->GetPathName();
		OutPath += TEXT(':');
		OutPath += FunctionName.ToString();
	}
	
	return OutPath;
}

UFunction* FActorIOBlueprintFunctionExpression::ResolveUFunction() const
{
	if (FunctionClass && FunctionName != NAME_None)
	{
		return FunctionClass->FindFunctionByName(FunctionName);
	}

	return nullptr;
}

bool FActorIOBlueprintFunctionExpression::CheckArgumentsNeedUpdate() const
{
	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return false;

	const int32 SelfIdx = ExprContainer->GetExpressionIdx(this);
	
	UFunction* FunctionPtr = ResolveUFunction();
	if (!FunctionPtr)
	{
		return ExprContainer->GetNumChildExpressions(SelfIdx) > 0;
	}

	TArray<int32> ChildExprIdxs = ExprContainer->GetChildExpressionIdxs(SelfIdx);
	TArray<FProperty*> FunctionParams = IActorIO::GetUFunctionInputParams(FunctionPtr);

	int32 Diff = ChildExprIdxs.Num() - FunctionParams.Num();
	if (Diff != 0)
	{
		return true;
	}

	for (int32 ParamIdx = 0; ParamIdx != FunctionParams.Num(); ++ParamIdx)
	{
		FString ExtendedTypeText;
		FString PropType = FunctionParams[ParamIdx]->GetCPPType(&ExtendedTypeText) + ExtendedTypeText;
		FString PropName = FunctionParams[ParamIdx]->GetAuthoredName();

		const FActorIOExpressionBase* ChildExpr = ExprContainer->GetExpressionPtr(ChildExprIdxs[ParamIdx]);

		FString ChildExprPropName;
		FString ChildExprPropType;
		ChildExpr->GetMetadata(TEXT("PropName"), ChildExprPropName);
		ChildExpr->GetMetadata(TEXT("PropType"), ChildExprPropType);

		if (ChildExprPropName != PropName || ChildExprPropType != PropType)
		{
			return true;
		}
	}

	return false;
}

void FActorIOBlueprintFunctionExpression::UpdateArguments()
{
	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return;

	const int32 SelfIdx = ExprContainer->GetExpressionIdx(this);

	UFunction* FunctionPtr = ResolveUFunction();
	if (!FunctionPtr)
	{
		ExprContainer->RemoveChildExpressions(SelfIdx);
		return;
	}

	TArray<int32> ChildExprIdxs;
	bool bChildExprIdxsDirty = true;

	TArray<FProperty*> FunctionParams = IActorIO::GetUFunctionInputParams(FunctionPtr);
	for (int32 ParamIdx = 0; ParamIdx != FunctionParams.Num(); ++ParamIdx)
	{
		// For each function param, try to find a child expression that matches that param.
		// If it exists, make sure it is at the same index as the param (in case param order changed).
		// Otherwise add a new child expression for that param.

		if (bChildExprIdxsDirty)
		{
			ChildExprIdxs = ExprContainer->GetChildExpressionIdxs(SelfIdx);
			bChildExprIdxsDirty = false;
		}

		FString ExtendedTypeText;
		FString PropType = FunctionParams[ParamIdx]->GetCPPType(&ExtendedTypeText) + ExtendedTypeText;
		FString PropName = FunctionParams[ParamIdx]->GetAuthoredName();

		int32 MatchingChildIdx = INDEX_NONE;
		for (int32 ChildIdx = 0; ChildIdx != ChildExprIdxs.Num(); ++ChildIdx)
		{
			const FActorIOExpressionBase* ChildExpr = ExprContainer->GetExpressionPtr(ChildExprIdxs[ChildIdx]);

			FString ChildExprPropName;
			FString ChildExprPropType;
			ChildExpr->GetMetadata(TEXT("PropName"), ChildExprPropName);
			ChildExpr->GetMetadata(TEXT("PropType"), ChildExprPropType);

			if (ChildExprPropName == PropName && ChildExprPropType == PropType)
			{
				MatchingChildIdx = ChildIdx;
				break;
			}
		}

		if (MatchingChildIdx == INDEX_NONE)
		{
			TInstancedStruct<FActorIOExpressionBase> NewExprInstance;
			NewExprInstance.InitializeAs<FActorIOLiteralExpression>();

			FActorIOLiteralExpression& NewExpr = NewExprInstance.GetMutable<FActorIOLiteralExpression>();
			NewExpr.SetMetadata(TEXT("PropName"), PropName);
			NewExpr.SetMetadata(TEXT("PropType"), PropType);
			NewExpr.SetLiteralValueToDefault();

			ExprContainer->AddExpression(NewExprInstance, SelfIdx, ParamIdx);
			bChildExprIdxsDirty = true;
			continue;
		}
		else
		{
			if (MatchingChildIdx != ParamIdx)
			{
				FActorIOExpressionBase* ChildExpr = ExprContainer->GetExpressionPtr(ChildExprIdxs[MatchingChildIdx]);
				ChildExpr->SetMetadata(TEXT("PropName"), PropName);
				ChildExpr->SetMetadata(TEXT("PropType"), PropType);

				ExprContainer->MoveExpressionTo(ChildExprIdxs[MatchingChildIdx], SelfIdx, ParamIdx);
				bChildExprIdxsDirty = true;
				continue;
			}
		}
	}

	if (bChildExprIdxsDirty)
	{
		ChildExprIdxs = ExprContainer->GetChildExpressionIdxs(SelfIdx);
		bChildExprIdxsDirty = false;
	}

	// At this point all params have a corresponding child expression.
	// We now just have to remove the excess childs.

	int32 Diff = ChildExprIdxs.Num() - FunctionParams.Num();
	while (Diff > 0)
	{
		ExprContainer->RemoveExpression(ChildExprIdxs.Last());
		ChildExprIdxs.RemoveAt(ChildExprIdxs.Num() - 1);
		Diff--;
	}
}

//=======================================================
//~ Begin FActorIOCompareExpression
//=======================================================

FActorIOCompareExpression::FActorIOCompareExpression()
{
	ComparisonOp = EActorIOComparisonOp::Equal;
}

TInstancedStruct<FActorIOExpressionBase> FActorIOCompareExpression::MakeInstance(const FString& Keyword)
{
	TInstancedStruct<FActorIOExpressionBase> OutInstance;
	OutInstance.InitializeAs<FActorIOCompareExpression>();

	FActorIOCompareExpression& CompareExpr = OutInstance.GetMutable<FActorIOCompareExpression>();
	TOptional<EActorIOComparisonOp> Op = FActorIOCompareExpression::OpFromKeyword(Keyword);
	if (Op.IsSet()) CompareExpr.SetComparisonOp(Op.GetValue());
	return OutInstance;
}

bool FActorIOCompareExpression::Init()
{
	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return false;

	const int32 SelfIdx = ExprContainer->GetExpressionIdx(this);
	if (!ExprContainer->IsValidIndex(SelfIdx))
	{
		return false;
	}

	ExprContainer->AddExpressionFromString(TEXT("val()"), SelfIdx);
	ExprContainer->AddExpressionFromString(TEXT("val()"), SelfIdx);
	return true;
}

bool FActorIOCompareExpression::InitFromString(const FString& Str)
{
	FString Prefix;
	FString Data;
	if (!FActorIOExpressionParser::ParseBracket(Str, Prefix, Data))
	{
		return false;
	}

	TOptional<EActorIOComparisonOp> Op = OpFromKeyword(Prefix);
	if (!Op.IsSet())
	{
		return false;
	}

	ComparisonOp = Op.GetValue();

	if (!Data.IsEmpty())
	{
		InitChildExpressionsFromString(Data);
	}

	return true;
}

FString FActorIOCompareExpression::ToString() const
{
	FString OpStr = OpToKeyword(ComparisonOp);
	FString ChildsData = ChildExpressionsToString();
	return FString::Printf(TEXT("%s(%s)"), *OpStr, *ChildsData);
}

bool FActorIOCompareExpression::Evaluate(FExpressionEvaluationContext& InContext, FString& OutReturnValue)
{
	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return false;

	const int32 SelfIdx = ExprContainer->GetExpressionIdx(this);

	TArray<int32> ChildIdxs = ExprContainer->GetChildExpressionIdxs(SelfIdx);
	if (ChildIdxs.Num() != 2)
	{
		return false;
	}

	FString ValueA;
	if (!ExprContainer->GetExpressionPtr(ChildIdxs[0])->Evaluate(InContext, ValueA))
	{
		return false;
	}

	FString ValueB;
	if (!ExprContainer->GetExpressionPtr(ChildIdxs[1])->Evaluate(InContext, ValueB))
	{
		return false;
	}

	bool bReturnValue = false;
	if (ValueA.IsNumeric() && ValueB.IsNumeric())
	{
		const float NumericValueA = FCString::Atof(*ValueA);
		const float NumericValueB = FCString::Atof(*ValueB);
		const float ErrorTolerance = 0.001f;

		switch (ComparisonOp)
		{
		case EActorIOComparisonOp::Less:
			bReturnValue = NumericValueA < NumericValueB;
			break;
		case EActorIOComparisonOp::LessOrEqual:
			bReturnValue = NumericValueA < NumericValueB || FMath::IsNearlyEqual(NumericValueA, NumericValueB, ErrorTolerance);
			break;
		case EActorIOComparisonOp::Equal:
			bReturnValue = FMath::IsNearlyEqual(NumericValueA, NumericValueB, ErrorTolerance);
			break;
		case EActorIOComparisonOp::NotEqual:
			bReturnValue = !FMath::IsNearlyEqual(NumericValueA, NumericValueB, ErrorTolerance);
			break;
		case EActorIOComparisonOp::GreaterOrEqual:
			bReturnValue = NumericValueA > NumericValueB || FMath::IsNearlyEqual(NumericValueA, NumericValueB, ErrorTolerance);
			break;
		case EActorIOComparisonOp::Greater:
			bReturnValue = NumericValueA > NumericValueB;
			break;
		default:
			return false;
		}
	}
	else
	{
		switch (ComparisonOp)
		{
		case EActorIOComparisonOp::Less:
			bReturnValue = ValueA < ValueB;
			break;
		case EActorIOComparisonOp::LessOrEqual:
			bReturnValue = ValueA <= ValueB;
			break;
		case EActorIOComparisonOp::Equal:
			bReturnValue = ValueA == ValueB;
			break;
		case EActorIOComparisonOp::NotEqual:
			bReturnValue = ValueA != ValueB;
			break;
		case EActorIOComparisonOp::GreaterOrEqual:
			bReturnValue = ValueA >= ValueB;
			break;
		case EActorIOComparisonOp::Greater:
			bReturnValue = ValueA > ValueB;
			break;
		default:
			return false;
		}
	}

	if (bNegated)
	{
		bReturnValue = !bReturnValue;
	}

	OutReturnValue = bReturnValue ? TEXT("True") : TEXT("False");
	return true;
}

FString FActorIOCompareExpression::CheckForErrors() const
{
	if (!CheckArgumentCountValid())
	{
		return TEXT("InvalidArgumentCount");
	}

	return TEXT("");
}

FString FActorIOCompareExpression::OpToKeyword(const EActorIOComparisonOp& Op)
{
	switch (Op)
	{
	case EActorIOComparisonOp::Less:
		return TEXT("lt");
	case EActorIOComparisonOp::LessOrEqual:
		return TEXT("le");
	case EActorIOComparisonOp::Equal:
		return TEXT("eq");
	case EActorIOComparisonOp::NotEqual:
		return TEXT("ne");
	case EActorIOComparisonOp::GreaterOrEqual:
		return TEXT("ge");
	case EActorIOComparisonOp::Greater:
		return TEXT("gt");
	default:
		checkNoEntry();
		return TEXT("");
	}
}

TOptional<EActorIOComparisonOp> FActorIOCompareExpression::OpFromKeyword(const FString& Keyword)
{
	if (Keyword == TEXT("lt")) return EActorIOComparisonOp::Less;
	else if (Keyword == TEXT("le")) return EActorIOComparisonOp::LessOrEqual;
	else if (Keyword == TEXT("eq")) return EActorIOComparisonOp::Equal;
	else if (Keyword == TEXT("ne")) return EActorIOComparisonOp::NotEqual;
	else if (Keyword == TEXT("ge")) return EActorIOComparisonOp::GreaterOrEqual;
	else if (Keyword == TEXT("gt")) return EActorIOComparisonOp::Greater;
	return TOptional<EActorIOComparisonOp>();
}

bool FActorIOCompareExpression::CheckArgumentCountValid() const
{
	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return false;

	const int32 SelfIdx = ExprContainer->GetExpressionIdx(this);
	return ExprContainer->GetNumChildExpressions(SelfIdx) == 2;
}

//=======================================================
//~ Begin FActorIOGroupExpression
//=======================================================

TInstancedStruct<FActorIOExpressionBase> FActorIOGroupExpression::MakeInstance(const FString& Keyword)
{
	TInstancedStruct<FActorIOExpressionBase> OutInstance;
	OutInstance.InitializeAs<FActorIOGroupExpression>();

	FActorIOGroupExpression& GroupExpr = OutInstance.GetMutable<FActorIOGroupExpression>();
	GroupExpr.SetNegated(Keyword == TEXT("or"));
	return OutInstance;
}

bool FActorIOGroupExpression::InitFromString(const FString& Str)
{
	// Example valid strings:
	// - and()
	// - or
	// - and(bpfunc(...),bpfunc(...))
	// - or(bpfunc(...),bpfunc(...),eq(...))

	FString Prefix;
	FString Data;
	if (!FActorIOExpressionParser::ParseBracket(Str, Prefix, Data))
	{
		return false;
	}

	if (Prefix != TEXT("and") && Prefix != TEXT("or"))
	{
		return false;
	}

	bNegated = Prefix == TEXT("or");
	InitChildExpressionsFromString(Data);
	return true;
}

FString FActorIOGroupExpression::ToString() const
{
	FString ChildsData = ChildExpressionsToString();
	if (bNegated)
	{
		return FString::Printf(TEXT("or(%s)"), *ChildsData);
	}
	else
	{
		return FString::Printf(TEXT("and(%s)"), *ChildsData);
	}
}

bool FActorIOGroupExpression::Evaluate(FExpressionEvaluationContext& InContext, FString& OutReturnValue)
{
	OutReturnValue.Empty();

	FActorIOExpressionContainer* ExprContainer = GetContainer();
	if (!ExprContainer) return false;

	int32 SelfIdx = ExprContainer->GetExpressionIdx(this);
	TArray<int32> ChildExprIdxs = ExprContainer->GetChildExpressionIdxs(SelfIdx);

	// Empty groups are treated as if they are not even there.
	if (ChildExprIdxs.Num() == 0)
	{
		OutReturnValue = TEXT("True");
		return true;
	}

	bool bReturnValue = true;
	for (int32 Idx = 0; Idx != ChildExprIdxs.Num(); ++Idx)
	{
		FActorIOExpressionBase* Expr = ExprContainer->GetExpressionPtr(ChildExprIdxs[Idx]);
		FString ReturnValue;
		if (!Expr || !Expr->Evaluate(InContext, ReturnValue))
		{
			return false;
		}

		if (ExprContainer->IsConditionContainer())
		{
			// This handles early exit cases when evaluating conditions:
			// - Result is true and we want 'ANY is true' (bNegated true), so its a pass.
			// - Result is false and we want 'ALL is true' (bNegated false), so its a fail.

			const bool bResultAsBool = FCString::ToBool(*ReturnValue);
			if (bResultAsBool == bNegated)
			{
				bReturnValue = bResultAsBool;
				break;
			}
		}
	}

	OutReturnValue = bReturnValue ? TEXT("True") : TEXT("False");
	return true;
}
