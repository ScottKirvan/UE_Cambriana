#include "CambrianaGrammar.h"

#include "CambrianaClosedForm.h"
#include "EditorFramework/AssetImportData.h"

UCambrianaGrammar::FOnGrammarChanged& UCambrianaGrammar::OnGrammarChanged()
{
	static FOnGrammarChanged Delegate;
	return Delegate;
}

void UCambrianaGrammar::StartSettingsFromGrammarText()
{
	const UCambrianaGrammar* Default = GetDefault<UCambrianaGrammar>();
	const FCambrianaStatedSettings Stated = Cambriana::ReadStatedSettings(GrammarText);
	SizeMode = Stated.SizeMode.Get(Default->SizeMode);
	SizeValue = Stated.SizeValue.Get(Default->SizeValue);
	Sides = Stated.Sides.Get(Default->Sides);
	Surface = Stated.Surface.Get(Default->Surface);
	MinThickness = Stated.MinThickness.Get(Default->MinThickness);
	BlobResolution = Stated.BlobResolution.Get(Default->BlobResolution);
	BlobBlend = Stated.BlobBlend.Get(Default->BlobBlend);
}

ECambrianaSurface UCambrianaGrammar::GetSurfaceUsed() const
{
	if (!GrammarText.Equals(StatedSettingsText, ESearchCase::CaseSensitive))
	{
		StatedSettings = Cambriana::ReadStatedSettings(GrammarText);
		StatedSettingsText = GrammarText;
	}
	return StatedSettings.Surface.Get(Surface);
}

void UCambrianaGrammar::PostInitProperties()
{
	Super::PostInitProperties();
#if WITH_EDITORONLY_DATA
	// As UTexture: a grammar being loaded takes its import data from its package; PostLoad fills the gap if the package has none.
	if (!HasAnyFlags(RF_ClassDefaultObject | RF_NeedLoad))
	{
		AssetImportData = NewObject<UAssetImportData>(this, TEXT("AssetImportData"));
	}
#endif
}

void UCambrianaGrammar::PostLoad()
{
	Super::PostLoad();
	Cambriana::ConvertClosedForm(bClosedForm_DEPRECATED, Surface);
#if WITH_EDITORONLY_DATA
	if (!AssetImportData)
	{
		AssetImportData = NewObject<UAssetImportData>(this, TEXT("AssetImportData"));
	}
#endif
}

#if WITH_EDITORONLY_DATA
void UCambrianaGrammar::GetAssetRegistryTags(FAssetRegistryTagsContext Context) const
{
	if (AssetImportData)
	{
		Context.AddTag(FAssetRegistryTag(SourceFileTagName(), AssetImportData->GetSourceData().ToJson(), FAssetRegistryTag::TT_Hidden));
	}
	Super::GetAssetRegistryTags(Context);
}
#endif

#if WITH_EDITOR
void UCambrianaGrammar::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	OnGrammarChanged().Broadcast(this);
}

void UCambrianaGrammar::PostEditUndo()
{
	Super::PostEditUndo();
	OnGrammarChanged().Broadcast(this);
}
#endif
