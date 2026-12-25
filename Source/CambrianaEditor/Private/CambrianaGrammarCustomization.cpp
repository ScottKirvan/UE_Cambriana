#include "CambrianaGrammarCustomization.h"

#include "CambrianaGrammar.h"
#include "CambrianaSeedCustomization.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailPropertyRow.h"
#include "PropertyHandle.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "CambrianaGrammarCustomization"

namespace
{
	/** A parameter tier's Details category. */
	struct FTierCategory
	{
		ECambrianaParameterTier Tier;
		FName Name;
		FText Text;
	};

	/** The categories in the order they are shown. */
	const TArray<FTierCategory>& TierCategories()
	{
		static const TArray<FTierCategory> Categories = {
			{ ECambrianaParameterTier::Pose, TEXT("Pose Parameters"), LOCTEXT("PoseParameters", "Pose Parameters") },
			{ ECambrianaParameterTier::Shape, TEXT("Shape Parameters"), LOCTEXT("ShapeParameters", "Shape Parameters") },
			{ ECambrianaParameterTier::Structure, TEXT("Structure Parameters"), LOCTEXT("StructureParameters", "Structure Parameters") },
			{ ECambrianaParameterTier::None, TEXT("Parameters"), LOCTEXT("Parameters", "Parameters") },
		};
		return Categories;
	}

	bool SameRows(const TArray<FCambrianaParameter>& A, const TArray<FCambrianaParameter>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			if (A[Index].Tier != B[Index].Tier || !A[Index].Name.Equals(B[Index].Name, ESearchCase::CaseSensitive))
			{
				return false;
			}
		}
		return true;
	}

	int32 FindStoredIndex(const UCambrianaGrammar& Grammar, const FString& Name)
	{
		return Grammar.ParameterValues.IndexOfByPredicate([&Name](const FCambrianaParameterValue& Stored)
		{
			return Stored.Name.Equals(Name, ESearchCase::CaseSensitive);
		});
	}

	void EditParameterValues(UCambrianaGrammar& Grammar, const FText& Description, TFunctionRef<void(TArray<FCambrianaParameterValue>&)> Edit)
	{
		const FScopedTransaction Transaction(Description);
		FProperty* Property = UCambrianaGrammar::StaticClass()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, ParameterValues));
		Grammar.PreEditChange(Property);
		Edit(Grammar.ParameterValues);
		FPropertyChangedEvent Event(Property, EPropertyChangeType::ValueSet);
		Grammar.PostEditChangeProperty(Event);
	}

	/** Greys each named setting while no grammar shown builds a surface that uses it, keeping its default name and value widgets. */
	void GreySettingsUnlessSurfaceUsesThem(IDetailLayoutBuilder& DetailBuilder, std::initializer_list<FName> Names, TFunction<bool(ECambrianaSurface)> UsesSurface)
	{
		for (const FName Name : Names)
		{
			const TSharedRef<IPropertyHandle> Handle = DetailBuilder.GetProperty(Name);
			IDetailPropertyRow* Row = DetailBuilder.EditDefaultProperty(Handle);
			if (!Row)
			{
				continue;
			}
			const TAttribute<bool> Applies = TAttribute<bool>::CreateLambda([Handle, UsesSurface]
			{
				TArray<UObject*> Objects;
				Handle->GetOuterObjects(Objects);
				return Objects.ContainsByPredicate([UsesSurface](const UObject* Object)
				{
					const UCambrianaGrammar* Grammar = Cast<UCambrianaGrammar>(Object);
					return Grammar && UsesSurface(Grammar->GetSurfaceUsed());
				});
			});
			TSharedPtr<SWidget> NameWidget;
			TSharedPtr<SWidget> ValueWidget;
			FDetailWidgetRow Defaults;
			Row->GetDefaultWidgets(NameWidget, ValueWidget, Defaults);
			Row->CustomWidget()
				.NameContent()
				[
					SNew(SBox).IsEnabled(Applies)[NameWidget.ToSharedRef()]
				]
				.ValueContent()
				.MinDesiredWidth(Defaults.ValueWidget.MinWidth)
				.MaxDesiredWidth(Defaults.ValueWidget.MaxWidth)
				[
					SNew(SBox).IsEnabled(Applies)[ValueWidget.ToSharedRef()]
				];
		}
	}

	/** As the Static Mesh Editor's Details (FStaticMeshDetails::CustomizeDetails): the import data's rows, without its class picker. */
	void AddImportSettings(IDetailLayoutBuilder& DetailBuilder)
	{
		const TSharedRef<IPropertyHandle> ImportData = DetailBuilder.GetProperty(GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, AssetImportData));
		ImportData->MarkResetToDefaultCustomized();
		DetailBuilder.EditCategory(TEXT("ImportSettings")).AddProperty(ImportData).CustomWidget(true)
			.NameContent()
			[
				ImportData->CreatePropertyNameWidget()
			];
	}
}

namespace Cambriana::Editor
{
	void SetParameterValue(UCambrianaGrammar& Grammar, const FString& Name, double Value)
	{
		const int32 Index = FindStoredIndex(Grammar, Name);
		if (Index != INDEX_NONE && Grammar.ParameterValues[Index].Value == Value)
		{
			return;
		}
		EditParameterValues(Grammar, LOCTEXT("SetParameter", "Edit Grammar Parameter"), [&](TArray<FCambrianaParameterValue>& Values)
		{
			if (Index == INDEX_NONE)
			{
				FCambrianaParameterValue& Stored = Values.AddDefaulted_GetRef();
				Stored.Name = Name;
				Stored.Value = Value;
			}
			else
			{
				Values[Index].Value = Value;
			}
		});
	}

	void ResetParameterValue(UCambrianaGrammar& Grammar, const FString& Name)
	{
		const int32 Index = FindStoredIndex(Grammar, Name);
		if (Index == INDEX_NONE)
		{
			return;
		}
		EditParameterValues(Grammar, LOCTEXT("ResetParameter", "Reset Grammar Parameter"), [Index](TArray<FCambrianaParameterValue>& Values)
		{
			Values.RemoveAt(Index);
		});
	}
}

TSharedRef<IDetailCustomization> FCambrianaGrammarCustomization::MakeInstance()
{
	return MakeShareable(new FCambrianaGrammarCustomization());
}

FCambrianaGrammarCustomization::~FCambrianaGrammarCustomization()
{
	UCambrianaGrammar::OnGrammarChanged().Remove(GrammarChangedHandle);
}

void FCambrianaGrammarCustomization::CustomizeDetails(const TSharedPtr<IDetailLayoutBuilder>& DetailBuilder)
{
	LayoutBuilder = DetailBuilder;
	CustomizeDetails(*DetailBuilder);
}

void FCambrianaGrammarCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	Cambriana::Editor::CustomizeSeedRow(DetailBuilder, GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, Seed), UCambrianaGrammar::StaticClass());
	GreySettingsUnlessSurfaceUsesThem(DetailBuilder,
		{ GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, BlobResolution), GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, BlobBlend), GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, Polygoniser) },
		[](ECambrianaSurface Surface) { return Surface == ECambrianaSurface::Blobs; });
	GreySettingsUnlessSurfaceUsesThem(DetailBuilder, { GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, Sides) },
		[](ECambrianaSurface Surface) { return Surface == ECambrianaSurface::Tubes; });
	AddParameterRows(DetailBuilder);
	AddImportSettings(DetailBuilder);
}

void FCambrianaGrammarCustomization::AddParameterRows(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> Objects;
	DetailBuilder.GetObjectsBeingCustomized(Objects);
	Grammar = Objects.Num() == 1 ? Cast<UCambrianaGrammar>(Objects[0].Get()) : nullptr;
	if (!Grammar.IsValid())
	{
		return;
	}
	Parameters = Cambriana::ReadParameters(Grammar->GrammarText, Grammar->ParameterValues);
	GrammarChangedHandle = UCambrianaGrammar::OnGrammarChanged().AddRaw(this, &FCambrianaGrammarCustomization::HandleGrammarChanged);

	for (const FTierCategory& Tier : TierCategories())
	{
		IDetailCategoryBuilder* Category = nullptr;
		for (const FCambrianaParameter& Parameter : Parameters)
		{
			if (Parameter.Tier != Tier.Tier)
			{
				continue;
			}
			if (!Category)
			{
				Category = &DetailBuilder.EditCategory(Tier.Name, Tier.Text);
			}
			const FString Name = Parameter.Name;
			const FText NameText = FText::FromString(Name);
			Category->AddCustomRow(NameText)
				.RowTag(FName(*Name))
				.NameContent()
				[
					SNew(STextBlock)
					.Text(NameText)
					.Font(IDetailLayoutBuilder::GetDetailFont())
				]
				.ValueContent()
				[
					SNew(SNumericEntryBox<double>)
					.Font(IDetailLayoutBuilder::GetDetailFont())
					.Value_Lambda([this, Name]
					{
						const FCambrianaParameter* Shown = FindParameter(Name);
						return Shown ? TOptional<double>(Shown->Value) : TOptional<double>();
					})
					.OnValueCommitted_Lambda([this, Name](double NewValue, ETextCommit::Type)
					{
						if (UCambrianaGrammar* Edited = Grammar.Get())
						{
							Cambriana::Editor::SetParameterValue(*Edited, Name, NewValue);
						}
					})
				]
				.OverrideResetToDefault(FResetToDefaultOverride::Create(
					TAttribute<bool>::CreateLambda([this, Name]
					{
						const FCambrianaParameter* Shown = FindParameter(Name);
						return Shown && Shown->bStored;
					}),
					FSimpleDelegate::CreateLambda([this, Name]
					{
						if (UCambrianaGrammar* Edited = Grammar.Get())
						{
							Cambriana::Editor::ResetParameterValue(*Edited, Name);
						}
					})));
		}
	}
}

void FCambrianaGrammarCustomization::HandleGrammarChanged(const UCambrianaGrammar* ChangedGrammar)
{
	if (ChangedGrammar != Grammar.Get())
	{
		return;
	}
	TArray<FCambrianaParameter> Read = Cambriana::ReadParameters(ChangedGrammar->GrammarText, ChangedGrammar->ParameterValues);
	const bool bRowsChanged = !SameRows(Read, Parameters);
	Parameters = MoveTemp(Read);
	// Refreshing replaces this customization, so nothing may use it afterwards. The refresh
	// checks that the details view holds the only reference to the layout, so none is kept here.
	if (IDetailLayoutBuilder* Builder = bRowsChanged ? LayoutBuilder.Pin().Get() : nullptr)
	{
		Builder->ForceRefreshDetails();
	}
}

const FCambrianaParameter* FCambrianaGrammarCustomization::FindParameter(const FString& Name) const
{
	return Parameters.FindByPredicate([&Name](const FCambrianaParameter& Parameter)
	{
		return Parameter.Name.Equals(Name, ESearchCase::CaseSensitive);
	});
}

#undef LOCTEXT_NAMESPACE
