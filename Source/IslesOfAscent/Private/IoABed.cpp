#include "IoABed.h"

#include "IoARecipeData.h"

FText AIoABed::GetDisplayName() const
{
	const UIoARecipeData* Built = GetRecipe();
	return Built && Built->Result && !Built->Result->DisplayName.IsEmpty() ? Built->Result->DisplayName : FText::FromString(TEXT("Cama"));
}
