#include "CambrianaBlobSkinTestUtilities.h"
#include "CambrianaBuild.h"
#include "CambrianaGrammar.h"
#include "CambrianaLiveActor.h"
#include "CambrianaTestUtilities.h"
#include "CambrianaTestWorld.h"
#include "Components/DynamicMeshComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Cambriana::Tests::Blobs;
using Cambriana::Tests::LoadFixture;
using Cambriana::Tests::MakeGrammar;

namespace CambrianaBlobSkinTests
{
	const FName BlobResolutionName = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, BlobResolution);
	const FName BlobBlendName = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, BlobBlend);

	const TCHAR* LoneBone = TEXT("axiom F\n");

	FString Grow(const TCHAR* Settings)
	{
		return FString(Settings) + TEXT("axiom A\n\ngrow {\n    A -> F A\n}\n");
	}

	FCambrianaBuildResult BuildBlobs(const FString& Text, int32 Resolution = 96, double Blend = 2.0)
	{
		FCambrianaBuildInput Input;
		Input.GrammarText = Text;
		Input.Settings.Surface = ECambrianaSurface::Blobs;
		Input.Settings.BlobResolution = Resolution;
		Input.Settings.BlobBlend = Blend;
		return Cambriana::BuildMesh(Input);
	}

	const TCHAR* SurfaceName(ECambrianaSurface Surface)
	{
		switch (Surface)
		{
		case ECambrianaSurface::Tubes: return TEXT("tubes");
		case ECambrianaSurface::Blocks: return TEXT("blocks");
		case ECambrianaSurface::Blobs: return TEXT("blobs");
		default: return TEXT("unknown");
		}
	}

	FString DescribeStated(const FCambrianaStatedSettings& Stated)
	{
		const auto Number = [](const auto& Value) { return Value ? FString::Printf(TEXT("%g"), double(*Value)) : FString(TEXT("unset")); };
		return FString::Printf(TEXT("surface %s, blob resolution %s, blob blend %s"), Stated.Surface ? SurfaceName(*Stated.Surface) : TEXT("unset"),
			*Number(Stated.BlobResolution), *Number(Stated.BlobBlend));
	}

	/** Checks a blob skin as ATS-26 states it: closed, every vertex within one voxel of the surface of the bones' summed field. */
	void TestBlobSkin(FAutomationTestBase& Test, const FString& Label, const UE::Geometry::FDynamicMesh3& Mesh, TConstArrayView<FCambrianaBone> Bones,
		int32 Resolution, double Blend)
	{
		const TArray<FCapsule> Capsules = CapsulesOf(Bones, Blend);
		Test.TestTrue(Label + TEXT(": the build has drawn bones"), Capsules.Num() > 0);
		Test.TestTrue(Label + TEXT(": the skin has triangles"), Mesh.TriangleCount() > 0);
		Test.TestEqual(Label + TEXT(": every edge is in two triangles"), CountOpenEdges(Mesh), 0);
		Test.TestEqual(Label + TEXT(": vertices more than one voxel from the field's surface"),
			CountVerticesOffTheSurface(Mesh, Capsules, ThresholdOf(Blend), VoxelSizeOf(Capsules, Resolution)), 0);
	}
}

using namespace CambrianaBlobSkinTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobStatedSettingsTest,
	"Cambriana.Build.StatedSettings.LsysTextStatesSurfaceBlobsBlobResolutionAndBlobBlend",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobStatedSettingsTest::RunTest(const FString& Parameters)
{
	// FMT-grammar.md: surface tubes, blocks or blobs; blobresolution a whole number 8 to 1024; blobblend greater than 1, at most 16.
	struct FCase
	{
		FString Text;
		const TCHAR* Expected;
	};
	const FCase Cases[] = {
		{ Grow(TEXT("surface blobs\nblobresolution 40\nblobblend 3\n")), TEXT("surface blobs, blob resolution 40, blob blend 3") },
		{ Grow(TEXT("surface tubes\n")), TEXT("surface tubes, blob resolution unset, blob blend unset") },
		{ Grow(TEXT("surface blocks\nblobblend 1.5\n")), TEXT("surface blocks, blob resolution unset, blob blend 1.5") },
		{ Grow(TEXT("")), TEXT("surface unset, blob resolution unset, blob blend unset") },
	};
	for (const FCase& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("Settings stated by \"%s\""), *Case.Text.Left(48).ReplaceCharWithEscapedChar()),
			DescribeStated(Cambriana::ReadStatedSettings(Case.Text)), FString(Case.Expected));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobSurfaceNetsSkinTest,
	"Cambriana.BlobSkin.SurfaceNets.ALiveActorPlacedFromAnSkAssetWithSurfaceBlobsShowsOneClosedSkinOnTheBonesField",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobSurfaceNetsSkinTest::RunTest(const FString& Parameters)
{
	// ATS-26 (Surface Nets): the asset's Surface Blobs reaches the core, which skins the bones' summed field.
	const FString Text = LoadFixture(TEXT("sk.lsys"));
	if (!TestFalse(TEXT("sk.lsys fixture loaded"), Text.IsEmpty()))
	{
		return false;
	}
	UCambrianaGrammar* Grammar = MakeGrammar(Text);
	Grammar->Surface = ECambrianaSurface::Blobs;
	FCambrianaTestWorld World;
	ACambrianaLiveActor* Actor = World.Get()->SpawnActor<ACambrianaLiveActor>();
	if (!TestNotNull(TEXT("A live actor spawns"), Actor))
	{
		return false;
	}
	Actor->PlaceFromGrammar(Grammar);
	TestTrue(TEXT("The build's surface is blobs"), Actor->GetLastBuildReport().Surface == ECambrianaSurface::Blobs);
	TestEqual(TEXT("The build's blob resolution is the default 96"), Actor->GetLastBuildReport().BlobResolution, 96);
	TestEqual(TEXT("The build's blob blend is the default 2"), Actor->GetLastBuildReport().BlobBlend, 2.0);
	const FCambrianaBuildResult Built = Cambriana::BuildMesh(Actor->GetLastBuildInput());
	TestBlobSkin(*this, TEXT("sk.lsys"), *Actor->GetDynamicMeshComponent()->GetMesh(), Built.Bones, 96, 2.0);

	Grammar->Surface = ECambrianaSurface::Tubes;
	Actor->Rebuild();
	TestNotEqual(TEXT("The blob skin is not the tubes"), Built.Mesh.VertexCount(), Actor->GetDynamicMeshComponent()->GetMesh()->VertexCount());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobLoneBoneTest,
	"Cambriana.BlobSkin.SurfaceNets.ALoneBonesSkinIsItsCapsuleWithWeightsSummingToOne",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobLoneBoneTest::RunTest(const FString& Parameters)
{
	// SDD-surfacing.md, Bone capsules: a lone bone's skin is the capsule of its own radius, whatever the blend.
	for (const double Blend : { 2.0, 4.0 })
	{
		const FCambrianaBuildResult Result = BuildBlobs(LoneBone, 32, Blend);
		const TArray<FCapsule> Capsules = CapsulesOf(Result.Bones, Blend);
		const FString Label = FString::Printf(TEXT("Blend %g"), Blend);
		if (!TestEqual(Label + TEXT(": one drawn bone"), Capsules.Num(), 1))
		{
			continue;
		}
		TestTrue(Label + TEXT(": the skin has triangles"), Result.Mesh.TriangleCount() > 0);
		TestEqual(Label + TEXT(": every edge is in two triangles"), CountOpenEdges(Result.Mesh), 0);
		TestEqual(Label + TEXT(": vertices more than one voxel from the capsule"), CountVerticesOffTheCapsule(Result.Mesh, Capsules[0], VoxelSizeOf(Capsules, 32)), 0);
		TestEqual(Label + TEXT(": vertices whose weights do not sum to 1"), CountVerticesWhoseWeightsDoNotSumToOne(Result), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobSettingsReachTheCoreTest,
	"Cambriana.BlobSkin.BlobResolutionAndBlobBlendReachTheCoreAndTheTextsWinUnlessOverridden",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobSettingsReachTheCoreTest::RunTest(const FString& Parameters)
{
	const TArray<FVector3d> At16 = PositionsOf(BuildBlobs(LoneBone, 16).Mesh);
	const TArray<FVector3d> At24 = PositionsOf(BuildBlobs(LoneBone, 24).Mesh);
	const TArray<FVector3d> Blend3 = PositionsOf(BuildBlobs(LoneBone, 16, 3.0).Mesh);
	TestTrue(TEXT("A blob skin was built"), At16.Num() > 0);
	TestTrue(TEXT("Another blob resolution builds another skin"), At16 != At24);
	TestTrue(TEXT("Another blob blend builds another skin"), At16 != Blend3);

	const FString Stating = FString(TEXT("blobresolution 16\nblobblend 3\n")) + LoneBone;
	TestTrue(TEXT("The text's blob resolution and blend win over the settings'"), PositionsOf(BuildBlobs(Stating, 24, 2.0).Mesh) == Blend3);

	FCambrianaBuildInput Input;
	Input.GrammarText = Stating;
	Input.Settings.Surface = ECambrianaSurface::Blobs;
	Input.Settings.BlobResolution = 24;
	Input.Settings.BlobBlend = 2.0;
	Input.Settings.bOverrideGrammarBlobResolution = true;
	Input.Settings.bOverrideGrammarBlobBlend = true;
	const FCambrianaBuildResult Overridden = Cambriana::BuildMesh(Input);
	TestTrue(TEXT("Overridden, the settings' blob resolution and blend win"), PositionsOf(Overridden.Mesh) == At24);
	TestEqual(TEXT("The report gives the blob resolution used"), Overridden.Report.BlobResolution, 24);
	TestEqual(TEXT("The report gives the blob blend used"), Overridden.Report.BlobBlend, 2.0);
	const FCambrianaBuildResult Stated = BuildBlobs(Stating, 24, 2.0);
	TestEqual(TEXT("The report gives the text's blob resolution"), Stated.Report.BlobResolution, 16);
	TestEqual(TEXT("The report gives the text's blob blend"), Stated.Report.BlobBlend, 3.0);

	TestTrue(TEXT("Text stating surface blobs builds a blob skin from tubes settings"),
		Cambriana::BuildMesh({ FString(TEXT("surface blobs\nblobresolution 16\nblobblend 3\n")) + LoneBone }).Report.Surface == ECambrianaSurface::Blobs);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobSettingDefaultsTest,
	"Cambriana.BlobSkin.BlobSettingDefaultsAreTheCoresDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobSettingDefaultsTest::RunTest(const FString& Parameters)
{
	// SDD-surfacing.md, Bone capsules: blob resolution default 96, blob blend default 2.
	const ACambrianaLiveActor* Actor = GetDefault<ACambrianaLiveActor>();
	const UCambrianaGrammar* Grammar = GetDefault<UCambrianaGrammar>();
	TestEqual(TEXT("Actor blob resolution"), Actor->BlobResolution, 96);
	TestEqual(TEXT("Actor blob blend"), Actor->BlobBlend, 2.0);
	TestFalse(TEXT("Actor blob resolution override off"), Actor->bOverrideBlobResolution);
	TestFalse(TEXT("Actor blob blend override off"), Actor->bOverrideBlobBlend);
	TestEqual(TEXT("Asset blob resolution"), Grammar->BlobResolution, 96);
	TestEqual(TEXT("Asset blob blend"), Grammar->BlobBlend, 2.0);
	const FCambrianaBuildSettings Settings;
	TestEqual(TEXT("Build settings blob resolution"), Settings.BlobResolution, 96);
	TestEqual(TEXT("Build settings blob blend"), Settings.BlobBlend, 2.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobAssetStartsFromTextTest,
	"Cambriana.BlobSkin.AnAssetStartsItsSurfaceBlobResolutionAndBlobBlendFromItsText",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobAssetStartsFromTextTest::RunTest(const FString& Parameters)
{
	UCambrianaGrammar* Grammar = MakeGrammar(Grow(TEXT("surface blobs\nblobresolution 40\nblobblend 3\n")));
	Grammar->StartSettingsFromGrammarText();
	TestTrue(TEXT("Surface is the text's"), Grammar->Surface == ECambrianaSurface::Blobs);
	TestEqual(TEXT("Blob resolution is the text's"), Grammar->BlobResolution, 40);
	TestEqual(TEXT("Blob blend is the text's"), Grammar->BlobBlend, 3.0);

	Grammar->GrammarText = Grow(TEXT(""));
	Grammar->StartSettingsFromGrammarText();
	TestTrue(TEXT("Without a statement the surface is the default"), Grammar->Surface == ECambrianaSurface::Tubes);
	TestEqual(TEXT("Without a statement the blob resolution is the default"), Grammar->BlobResolution, 96);
	TestEqual(TEXT("Without a statement the blob blend is the default"), Grammar->BlobBlend, 2.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobActorSettingsTest,
	"Cambriana.BlobSkin.ALiveActorsBlobSettingsComeFromItsOverrideThenTheTextThenTheAssetThenTheDefault",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobActorSettingsTest::RunTest(const FString& Parameters)
{
	// SDD-unreal.md, Live actor: blob resolution and blob blend follow the text, asset, default order, the actor's override winning.
	FCambrianaTestWorld World;
	ACambrianaLiveActor* Actor = World.Get()->SpawnActor<ACambrianaLiveActor>();
	if (!TestNotNull(TEXT("A live actor spawns"), Actor))
	{
		return false;
	}
	UCambrianaGrammar* Grammar = MakeGrammar(Grow(TEXT("surface blobs\nblobresolution 40\n")));
	Grammar->Surface = ECambrianaSurface::Blobs;
	Grammar->BlobResolution = 50;
	Grammar->BlobBlend = 3.0;
	Actor->PlaceFromGrammar(Grammar);
	FCambrianaOverridableSettings Starting = Actor->GetStartingSettings();
	TestEqual(TEXT("Blob resolution starts from the text"), Starting.BlobResolution, 40);
	TestEqual(TEXT("Blob blend starts from the asset"), Starting.BlobBlend, 3.0);
	TestEqual(TEXT("Placement sets the actor's blob resolution"), Actor->BlobResolution, 40);
	TestEqual(TEXT("Placement sets the actor's blob blend"), Actor->BlobBlend, 3.0);

	const FCambrianaBuildSettings& Used = Actor->GetLastBuildInput().Settings;
	TestEqual(TEXT("The asset's blob resolution reaches the build"), Used.BlobResolution, 50);
	TestEqual(TEXT("The asset's blob blend reaches the build"), Used.BlobBlend, 3.0);
	TestFalse(TEXT("The text's blob resolution wins"), Used.bOverrideGrammarBlobResolution);
	TestEqual(TEXT("The build used the text's blob resolution"), Actor->GetLastBuildReport().BlobResolution, 40);
	TestEqual(TEXT("The build used the asset's blob blend"), Actor->GetLastBuildReport().BlobBlend, 3.0);

	Actor->bOverrideBlobResolution = true;
	Actor->BlobResolution = 20;
	Actor->bOverrideBlobBlend = true;
	Actor->BlobBlend = 1.5;
	Actor->Rebuild();
	TestEqual(TEXT("The actor's overridden blob resolution is used"), Actor->GetLastBuildReport().BlobResolution, 20);
	TestEqual(TEXT("The actor's overridden blob blend is used"), Actor->GetLastBuildReport().BlobBlend, 1.5);

	TestFalse(TEXT("The moved blob resolution is not at its starting value"), Actor->IsAtStartingValue(BlobResolutionName));
	Actor->ResetToStartingValue(BlobResolutionName);
	Actor->ResetToStartingValue(BlobBlendName);
	TestEqual(TEXT("Blob resolution resets to the text's"), Actor->BlobResolution, 40);
	TestEqual(TEXT("Blob blend resets to the asset's"), Actor->BlobBlend, 3.0);
	TestTrue(TEXT("Reset keeps the blob resolution override"), Actor->bOverrideBlobResolution);

	Actor->SetGrammar(nullptr);
	Actor->InlineGrammar = Grow(TEXT(""));
	Starting = Actor->GetStartingSettings();
	TestEqual(TEXT("Without text or asset the blob resolution starts from the default"), Starting.BlobResolution, 96);
	TestEqual(TEXT("Without text or asset the blob blend starts from the default"), Starting.BlobBlend, 2.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobUsesOwnValueTest,
	"Cambriana.BlobSkin.ALiveActorUsesItsOwnBlobSettingsOnlyWhenItsBuildsSurfaceIsBlobs",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobUsesOwnValueTest::RunTest(const FString& Parameters)
{
	// SDD-unreal.md, Live actor: Blob Resolution and Blob Blend are greyed while the build does not use them (Surface not Blobs).
	FCambrianaTestWorld World;
	ACambrianaLiveActor* Actor = World.Get()->SpawnActor<ACambrianaLiveActor>();
	if (!TestNotNull(TEXT("A live actor spawns"), Actor))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Label;
		const TCHAR* AssetText;
		ECambrianaSurface AssetSurface;
		FString InlineText;
		ECambrianaSurface ActorSurface;
		bool bOverrideSurface;
		bool bOverrideBlobSettings;
		bool bUsesResolution;
		bool bUsesBlend;
	};
	const FCase Cases[] = {
		{ TEXT("inline text, actor surface tubes"), nullptr, ECambrianaSurface::Tubes, Grow(TEXT("")), ECambrianaSurface::Tubes, false, false, false, false },
		{ TEXT("inline text, actor surface blobs"), nullptr, ECambrianaSurface::Tubes, Grow(TEXT("")), ECambrianaSurface::Blobs, false, false, true, true },
		{ TEXT("inline text stating surface blobs and blob resolution"), nullptr, ECambrianaSurface::Tubes,
			Grow(TEXT("surface blobs\nblobresolution 40\n")), ECambrianaSurface::Tubes, false, false, false, true },
		{ TEXT("inline text stating surface tubes, actor surface overridden to blobs"), nullptr, ECambrianaSurface::Tubes,
			Grow(TEXT("surface tubes\n")), ECambrianaSurface::Blobs, true, false, true, true },
		{ TEXT("an asset with surface blobs, overrides off"), TEXT("axiom F\n"), ECambrianaSurface::Blobs, FString(), ECambrianaSurface::Tubes, false, false, false, false },
		{ TEXT("an asset with surface blobs, blob overrides on"), TEXT("axiom F\n"), ECambrianaSurface::Blobs, FString(), ECambrianaSurface::Tubes, false, true, true, true },
		{ TEXT("an asset with surface tubes, blob overrides on"), TEXT("axiom F\n"), ECambrianaSurface::Tubes, FString(), ECambrianaSurface::Blobs, false, true, false, false },
	};
	for (const FCase& Case : Cases)
	{
		UCambrianaGrammar* Grammar = Case.AssetText ? MakeGrammar(Case.AssetText) : nullptr;
		if (Grammar)
		{
			Grammar->Surface = Case.AssetSurface;
		}
		Actor->Grammar = Grammar;
		Actor->InlineGrammar = Case.InlineText;
		Actor->Surface = Case.ActorSurface;
		Actor->bOverrideSurface = Case.bOverrideSurface;
		Actor->bOverrideBlobResolution = Case.bOverrideBlobSettings;
		Actor->bOverrideBlobBlend = Case.bOverrideBlobSettings;
		TestEqual(FString::Printf(TEXT("%s: uses its blob resolution"), Case.Label), Actor->UsesOwnValue(BlobResolutionName), Case.bUsesResolution);
		TestEqual(FString::Printf(TEXT("%s: uses its blob blend"), Case.Label), Actor->UsesOwnValue(BlobBlendName), Case.bUsesBlend);
	}
	return true;
}

#endif
