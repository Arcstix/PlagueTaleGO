#include "BoardLevelSequence.h"
#include "Engine/World.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "BoardLevelSequence"

int32 UBoardLevelSequence::FindLevelIndex(const FString& PackageName) const
{
	if (PackageName.IsEmpty())
	{
		return INDEX_NONE;
	}
	const FString CleanPackageName = UWorld::RemovePIEPrefix(PackageName);
	return Levels.IndexOfByPredicate([&CleanPackageName](const FBoardLevelEntry& Entry)
	{
		return GetPackageName(Entry) == CleanPackageName;
	});
}

FString UBoardLevelSequence::GetPackageName(const FBoardLevelEntry& Entry)
{
	return GetPackageName(Entry.Level);
}

FString UBoardLevelSequence::GetPackageName(const TSoftObjectPtr<UWorld>& Level)
{
	return UWorld::RemovePIEPrefix(Level.ToSoftObjectPath().GetLongPackageName());
}

#if WITH_EDITOR
EDataValidationResult UBoardLevelSequence::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	TSet<FString> Seen;
	for (int32 Index = 0; Index < Levels.Num(); ++Index)
	{
		const FString PackageName = GetPackageName(Levels[Index]);
		if (PackageName.IsEmpty())
		{
			Context.AddError(FText::Format(LOCTEXT("MissingMap", "Level {0} has no map."), FText::AsNumber(Index + 1)));
			Result = EDataValidationResult::Invalid;
		}
		else if (Seen.Contains(PackageName))
		{
			Context.AddError(FText::Format(LOCTEXT("DuplicateMap", "{0} appears several times in the sequence."), FText::FromString(PackageName)));
			Result = EDataValidationResult::Invalid;
		}
		Seen.Add(PackageName);
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
