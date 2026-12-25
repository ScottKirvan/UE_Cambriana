#include "CambrianaBuild.h"
#include "CambrianaEditorTestUtilities.h"
#include "CambrianaGrammar.h"
#include "CambrianaLiveActor.h"
#include "DetailWidgetRow.h"
#include "IDetailPropertyRow.h"
#include "IDetailTreeNode.h"
#include "IPropertyRowGenerator.h"
#include "Misc/AutomationTest.h"
#include "Widgets/Input/SCheckBox.h"

#if WITH_DEV_AUTOMATION_TESTS

using Cambriana::Editor::Tests::CloseGrammarEditor;
using Cambriana::Editor::Tests::CreateGrammarWithFactory;
using Cambriana::Editor::Tests::DestroyActor;
using Cambriana::Editor::Tests::FindNode;
using Cambriana::Editor::Tests::MakeRows;
using Cambriana::Editor::Tests::OpenGrammarEditor;
using Cambriana::Editor::Tests::PlaceInCurrentLevel;
using Cambriana::Editor::Tests::PreviewVertexCount;
using Cambriana::Editor::Tests::SpawnLiveActor;

namespace CambrianaBlobSkinEditorTests
{
	struct FBlobSetting
	{
		FName Value;
		FName Toggle;
	};

	const FBlobSetting BlobSettings[] = {
		{ GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, BlobResolution), GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, bOverrideBlobResolution) },
		{ GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, BlobBlend), GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, bOverrideBlobBlend) },
	};

	const TCHAR* GrowText = TEXT("axiom A\n\ngrow {\n    A -> F A\n}\n");
	const TCHAR* GrowBlobsText = TEXT("surface blobs\naxiom A\n\ngrow {\n    A -> F A\n}\n");

	bool& OverrideOf(ACambrianaLiveActor& Actor, FName Toggle)
	{
		FBoolProperty* Property = CastFieldChecked<FBoolProperty>(ACambrianaLiveActor::StaticClass()->FindPropertyByName(Toggle));
		return *Property->ContainerPtrToValuePtr<bool>(&Actor);
	}

	bool IsWholeTreeEnabled(const TSharedPtr<SWidget>& Widget)
	{
		if (!Widget.IsValid() || !Widget->IsEnabled())
		{
			return false;
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			if (!IsWholeTreeEnabled(Children->GetChildAt(Index)))
			{
				return false;
			}
		}
		return true;
	}

	void FindVisibleCheckBoxes(const TSharedRef<SWidget>& Widget, TArray<TSharedRef<SCheckBox>>& Out)
	{
		if (!Widget->GetVisibility().IsVisible())
		{
			return;
		}
		if (Widget->GetType() == TEXT("SCheckBox"))
		{
			Out.Add(StaticCastSharedRef<SCheckBox>(Widget));
			return;
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			FindVisibleCheckBoxes(Children->GetChildAt(Index), Out);
		}
	}

	/** A setting's Details row as the details panel builds its widgets, with its reset-to-default arrow. */
	struct FRow
	{
		FNodeWidgets Widgets;
		TSharedPtr<IPropertyHandle> Handle;
		TOptional<FResetToDefaultOverride> Reset;
		bool bFound = false;

		FRow(const IPropertyRowGenerator& Rows, FName PropertyName)
		{
			const TSharedPtr<IDetailTreeNode> Node = FindNode(Rows.GetRootTreeNodes(), PropertyName);
			if (!Node)
			{
				return;
			}
			Widgets = Node->CreateNodeWidgets();
			// Slate caches bound enabled and visibility attributes and updates them in the prepass, which a headless test does not run.
			for (const TSharedPtr<SWidget>& Widget : { Widgets.NameWidget, Widgets.ValueWidget })
			{
				if (Widget)
				{
					Widget->SlatePrepass(1.0f);
				}
			}
			if (const TSharedPtr<IDetailPropertyRow> Row = Node->GetRow())
			{
				Handle = Row->GetPropertyHandle();
				FDetailWidgetRow WidgetRow;
				TSharedPtr<SWidget> NameWidget;
				TSharedPtr<SWidget> ValueWidget;
				Row->GetDefaultWidgets(NameWidget, ValueWidget, WidgetRow);
				Reset = WidgetRow.GetCustomResetToDefault();
			}
			bFound = true;
		}

		bool IsEditable() const
		{
			return IsWholeTreeEnabled(Widgets.ValueWidget) && IsWholeTreeEnabled(Widgets.NameWidget);
		}

		TArray<TSharedRef<SCheckBox>> CheckBoxes() const
		{
			TArray<TSharedRef<SCheckBox>> Found;
			if (Widgets.NameWidget)
			{
				FindVisibleCheckBoxes(Widgets.NameWidget.ToSharedRef(), Found);
			}
			return Found;
		}

		bool IsArrowShown() const
		{
			return Reset && Handle ? Reset->IsResetToDefaultVisible(Handle.ToSharedRef()) : false;
		}

		void ClickArrow() const
		{
			if (Reset && Handle)
			{
				Reset->OnResetToDefaultClicked(Handle.ToSharedRef());
			}
		}
	};
}

using namespace CambrianaBlobSkinEditorTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobActorDetailsTest,
	"Cambriana.Editor.BlobSkin.LiveActorDetails.BlobSettingsShowTheirOverrideInlineAndAreGreyedUnlessTheBuildUsesThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobActorDetailsTest::RunTest(const FString& Parameters)
{
	// SDD-unreal.md, Live actor: Blob Resolution and Blob Blend each have an override like sides, greyed while the build's surface is not Blobs.
	struct FCase
	{
		const TCHAR* Label;
		const TCHAR* InlineText;
		ECambrianaSurface Surface;
		bool bEditable;
	};
	const FCase Cases[] = {
		{ TEXT("inline text, surface tubes"), GrowText, ECambrianaSurface::Tubes, false },
		{ TEXT("inline text, surface blobs"), GrowText, ECambrianaSurface::Blobs, true },
		{ TEXT("inline text stating surface blobs"), GrowBlobsText, ECambrianaSurface::Tubes, true },
	};
	for (const FCase& Case : Cases)
	{
		ACambrianaLiveActor* Actor = SpawnLiveActor(nullptr, Case.InlineText);
		if (!TestNotNull(TEXT("A live actor spawns"), Actor))
		{
			continue;
		}
		Actor->Surface = Case.Surface;
		const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Actor });
		for (const FBlobSetting& Setting : BlobSettings)
		{
			const FString Label = FString::Printf(TEXT("%s, %s"), Case.Label, *Setting.Value.ToString());
			const FRow Row(*Rows, Setting.Value);
			if (!TestTrue(Label + TEXT(" has a Details row"), Row.bFound))
			{
				continue;
			}
			TestEqual(Label + TEXT(" is editable"), Row.IsEditable(), Case.bEditable);
			const TArray<TSharedRef<SCheckBox>> CheckBoxes = Row.CheckBoxes();
			if (TestEqual(Label + TEXT(" shows one checkbox left of its value"), CheckBoxes.Num(), 1))
			{
				CheckBoxes[0]->ToggleCheckedState();
				TestTrue(Label + TEXT("'s checkbox turns its override on"), OverrideOf(*Actor, Setting.Toggle));
				CheckBoxes[0]->ToggleCheckedState();
				TestFalse(Label + TEXT("'s checkbox turns its override off"), OverrideOf(*Actor, Setting.Toggle));
			}
		}
		DestroyActor(Actor);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobActorResetTest,
	"Cambriana.Editor.BlobSkin.LiveActorDetails.BlobSettingsResetToTheTextThenTheAsset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobActorResetTest::RunTest(const FString& Parameters)
{
	UCambrianaGrammar* Grammar = CreateGrammarWithFactory();
	Grammar->GrammarText = TEXT("surface blobs\nblobresolution 40\naxiom F\n");
	Grammar->Surface = ECambrianaSurface::Blobs;
	Grammar->BlobResolution = 50;
	Grammar->BlobBlend = 3.0;
	ACambrianaLiveActor* Actor = PlaceInCurrentLevel(Grammar);
	if (!TestNotNull(TEXT("A live actor was placed from the grammar"), Actor))
	{
		return false;
	}
	TestEqual(TEXT("Placement gives the text's blob resolution"), Actor->BlobResolution, 40);
	TestEqual(TEXT("Placement gives the asset's blob blend"), Actor->BlobBlend, 3.0);
	const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Actor });
	for (const FBlobSetting& Setting : BlobSettings)
	{
		const FRow Row(*Rows, Setting.Value);
		if (TestTrue(FString::Printf(TEXT("%s has a Details row"), *Setting.Value.ToString()), Row.bFound))
		{
			TestFalse(FString::Printf(TEXT("%s's arrow is hidden at its placement value"), *Setting.Value.ToString()), Row.IsArrowShown());
		}
	}
	Actor->BlobResolution = 77;
	Actor->BlobBlend = 5.0;
	for (const FBlobSetting& Setting : BlobSettings)
	{
		const FRow Row(*Rows, Setting.Value);
		if (TestTrue(FString::Printf(TEXT("%s has a Details row"), *Setting.Value.ToString()), Row.bFound))
		{
			TestTrue(FString::Printf(TEXT("%s's arrow shows while it differs"), *Setting.Value.ToString()), Row.IsArrowShown());
			Row.ClickArrow();
			TestFalse(FString::Printf(TEXT("%s's arrow hides after the reset"), *Setting.Value.ToString()), Row.IsArrowShown());
		}
	}
	TestEqual(TEXT("Blob resolution resets to the text's"), Actor->BlobResolution, 40);
	TestEqual(TEXT("Blob blend resets to the asset's"), Actor->BlobBlend, 3.0);
	DestroyActor(Actor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobAssetDetailsTest,
	"Cambriana.Editor.BlobSkin.GrammarAssetDetails.BlobSettingsAreGreyedUnlessTheAssetsBuildIsBlobs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobAssetDetailsTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		const TCHAR* Label;
		const TCHAR* Text;
		ECambrianaSurface Surface;
		bool bEditable;
	};
	const FCase Cases[] = {
		{ TEXT("asset surface tubes"), GrowText, ECambrianaSurface::Tubes, false },
		{ TEXT("asset surface blocks"), GrowText, ECambrianaSurface::Blocks, false },
		{ TEXT("asset surface blobs"), GrowText, ECambrianaSurface::Blobs, true },
		{ TEXT("asset surface tubes, text stating surface blobs"), GrowBlobsText, ECambrianaSurface::Tubes, true },
	};
	for (const FCase& Case : Cases)
	{
		UCambrianaGrammar* Grammar = CreateGrammarWithFactory();
		Grammar->GrammarText = Case.Text;
		Grammar->Surface = Case.Surface;
		const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Grammar });
		for (const FName Name : { GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, BlobResolution), GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, BlobBlend) })
		{
			const FRow Row(*Rows, Name);
			if (TestTrue(FString::Printf(TEXT("%s: %s has a Details row"), Case.Label, *Name.ToString()), Row.bFound))
			{
				TestEqual(FString::Printf(TEXT("%s: %s is editable"), Case.Label, *Name.ToString()), Row.IsEditable(), Case.bEditable);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobGrammarEditorPreviewTest,
	"Cambriana.Editor.BlobSkin.GrammarEditorPreviewShowsTheAssetsBlobSkin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobGrammarEditorPreviewTest::RunTest(const FString& Parameters)
{
	UCambrianaGrammar* Grammar = CreateGrammarWithFactory();
	Grammar->GrammarText = TEXT("axiom F\n");
	Grammar->Surface = ECambrianaSurface::Blobs;
	Grammar->BlobResolution = 24;
	FCambrianaGrammarEditorToolkit* Toolkit = OpenGrammarEditor(Grammar);
	if (!TestNotNull(TEXT("The grammar editor opens"), Toolkit))
	{
		return false;
	}
	const FCambrianaBuildResult Blobs = Cambriana::BuildMesh(ACambrianaLiveActor::MakeBuildInputFor(*Grammar));
	TestTrue(TEXT("The asset builds a blob skin"), Blobs.Report.Surface == ECambrianaSurface::Blobs && Blobs.Mesh.VertexCount() > 0);
	TestEqual(TEXT("The preview shows the asset's blob skin"), PreviewVertexCount(*Toolkit), Blobs.Mesh.VertexCount());
	UCambrianaGrammar* Tubes = DuplicateObject(Grammar, GetTransientPackage());
	Tubes->Surface = ECambrianaSurface::Tubes;
	TestNotEqual(TEXT("The blob skin is not the tubes"), PreviewVertexCount(*Toolkit),
		Cambriana::BuildMesh(ACambrianaLiveActor::MakeBuildInputFor(*Tubes)).Mesh.VertexCount());
	Tubes->Surface = ECambrianaSurface::Blocks;
	TestNotEqual(TEXT("The blob skin is not the blocks"), PreviewVertexCount(*Toolkit),
		Cambriana::BuildMesh(ACambrianaLiveActor::MakeBuildInputFor(*Tubes)).Mesh.VertexCount());
	CloseGrammarEditor(Grammar);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaPolygoniserActorDetailsTest,
	"Cambriana.Editor.BlobSkin.LiveActorDetails.PolygoniserShowsItsOverrideInlineAndIsGreyedUnlessTheBuildUsesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaPolygoniserActorDetailsTest::RunTest(const FString& Parameters)
{
	// SDD-unreal.md, Live actor: Polygoniser has an override like sides, greyed while the build's surface is not Blobs; with an asset
	// and its override off the asset's polygoniser is used.
	const FName Polygoniser = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, Polygoniser);
	const FName Toggle = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, bOverridePolygoniser);
	UCambrianaGrammar* BlobAsset = CreateGrammarWithFactory();
	BlobAsset->GrammarText = GrowText;
	BlobAsset->Surface = ECambrianaSurface::Blobs;
	struct FCase
	{
		const TCHAR* Label;
		UCambrianaGrammar* Grammar;
		ECambrianaSurface Surface;
		bool bOverride;
		bool bEditable;
	};
	const FCase Cases[] = {
		{ TEXT("inline text, surface tubes"), nullptr, ECambrianaSurface::Tubes, false, false },
		{ TEXT("inline text, surface blobs"), nullptr, ECambrianaSurface::Blobs, false, true },
		{ TEXT("an asset with surface blobs, override off"), BlobAsset, ECambrianaSurface::Tubes, false, false },
		{ TEXT("an asset with surface blobs, override on"), BlobAsset, ECambrianaSurface::Tubes, true, true },
	};
	for (const FCase& Case : Cases)
	{
		ACambrianaLiveActor* Actor = SpawnLiveActor(Case.Grammar, GrowText);
		if (!TestNotNull(TEXT("A live actor spawns"), Actor))
		{
			continue;
		}
		Actor->Surface = Case.Surface;
		Actor->bOverridePolygoniser = Case.bOverride;
		const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Actor });
		const FRow Row(*Rows, Polygoniser);
		if (TestTrue(FString::Printf(TEXT("%s: Polygoniser has a Details row"), Case.Label), Row.bFound))
		{
			TestEqual(FString::Printf(TEXT("%s: Polygoniser is editable"), Case.Label), Row.IsEditable(), Case.bEditable);
			const TArray<TSharedRef<SCheckBox>> CheckBoxes = Row.CheckBoxes();
			if (TestEqual(FString::Printf(TEXT("%s: Polygoniser shows one checkbox left of its value"), Case.Label), CheckBoxes.Num(), 1))
			{
				CheckBoxes[0]->ToggleCheckedState();
				TestEqual(FString::Printf(TEXT("%s: the checkbox toggles the override"), Case.Label), OverrideOf(*Actor, Toggle), !Case.bOverride);
			}
		}
		DestroyActor(Actor);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaPolygoniserAssetDetailsTest,
	"Cambriana.Editor.BlobSkin.GrammarAssetDetails.PolygoniserIsGreyedUnlessTheAssetsBuildIsBlobs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaPolygoniserAssetDetailsTest::RunTest(const FString& Parameters)
{
	for (const ECambrianaSurface Surface : { ECambrianaSurface::Tubes, ECambrianaSurface::Blocks, ECambrianaSurface::Blobs })
	{
		UCambrianaGrammar* Grammar = CreateGrammarWithFactory();
		Grammar->GrammarText = GrowText;
		Grammar->Surface = Surface;
		const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Grammar });
		const FRow Row(*Rows, GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, Polygoniser));
		const FString Label = FString::Printf(TEXT("Asset surface %d"), int32(Surface));
		if (TestTrue(Label + TEXT(": Polygoniser has a Details row"), Row.bFound))
		{
			TestEqual(Label + TEXT(": Polygoniser is editable"), Row.IsEditable(), Surface == ECambrianaSurface::Blobs);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaSidesActorDetailsTest,
	"Cambriana.Editor.BlobSkin.LiveActorDetails.SidesIsGreyedUnlessTheBuildsSurfaceIsTubes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaSidesActorDetailsTest::RunTest(const FString& Parameters)
{
	// grammar-spec.md: sides has no effect on blocks or blobs, so Sides is greyed while the build's surface is not Tubes;
	// its override checkbox stays editable.
	const FName Sides = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, Sides);
	const FName Toggle = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, bOverrideSides);
	struct FCase
	{
		const TCHAR* Label;
		const TCHAR* InlineText;
		ECambrianaSurface Surface;
		bool bEditable;
	};
	const FCase Cases[] = {
		{ TEXT("inline text, surface tubes"), GrowText, ECambrianaSurface::Tubes, true },
		{ TEXT("inline text, surface blocks"), GrowText, ECambrianaSurface::Blocks, false },
		{ TEXT("inline text, surface blobs"), GrowText, ECambrianaSurface::Blobs, false },
		{ TEXT("inline text stating surface blobs"), GrowBlobsText, ECambrianaSurface::Tubes, false },
	};
	for (const FCase& Case : Cases)
	{
		ACambrianaLiveActor* Actor = SpawnLiveActor(nullptr, Case.InlineText);
		if (!TestNotNull(TEXT("A live actor spawns"), Actor))
		{
			continue;
		}
		Actor->Surface = Case.Surface;
		const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Actor });
		const FRow Row(*Rows, Sides);
		if (TestTrue(FString::Printf(TEXT("%s: Sides has a Details row"), Case.Label), Row.bFound))
		{
			TestEqual(FString::Printf(TEXT("%s: Sides is editable"), Case.Label), Row.IsEditable(), Case.bEditable);
			const TArray<TSharedRef<SCheckBox>> CheckBoxes = Row.CheckBoxes();
			if (TestEqual(FString::Printf(TEXT("%s: Sides shows one checkbox"), Case.Label), CheckBoxes.Num(), 1))
			{
				CheckBoxes[0]->ToggleCheckedState();
				TestTrue(FString::Printf(TEXT("%s: the checkbox turns the override on"), Case.Label), OverrideOf(*Actor, Toggle));
			}
		}
		DestroyActor(Actor);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaSidesAssetDetailsTest,
	"Cambriana.Editor.BlobSkin.GrammarAssetDetails.SidesIsGreyedUnlessTheAssetsBuildIsTubes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaSidesAssetDetailsTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		const TCHAR* Label;
		const TCHAR* Text;
		ECambrianaSurface Surface;
		bool bEditable;
	};
	const FCase Cases[] = {
		{ TEXT("asset surface tubes"), GrowText, ECambrianaSurface::Tubes, true },
		{ TEXT("asset surface blocks"), GrowText, ECambrianaSurface::Blocks, false },
		{ TEXT("asset surface blobs"), GrowText, ECambrianaSurface::Blobs, false },
		{ TEXT("asset surface tubes, text stating surface blobs"), GrowBlobsText, ECambrianaSurface::Tubes, false },
	};
	for (const FCase& Case : Cases)
	{
		UCambrianaGrammar* Grammar = CreateGrammarWithFactory();
		Grammar->GrammarText = Case.Text;
		Grammar->Surface = Case.Surface;
		const TSharedRef<IPropertyRowGenerator> Rows = MakeRows({ Grammar });
		const FRow Row(*Rows, GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, Sides));
		if (TestTrue(FString::Printf(TEXT("%s: Sides has a Details row"), Case.Label), Row.bFound))
		{
			TestEqual(FString::Printf(TEXT("%s: Sides is editable"), Case.Label), Row.IsEditable(), Case.bEditable);
		}
	}
	return true;
}

#endif
