#include "CambrianaBuild.h"
#include "CambrianaGrammar.h"
#include "CambrianaGrammarFormat.h"
#include "CambrianaLiveActor.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PackageTools.h"
#include "UObject/Package.h"

#include <cambriana/cambriana.h>

#if WITH_DEV_AUTOMATION_TESTS

// The fixtures were saved by the plugin before the Surface dropdown replaced closed form, so they hold the old bClosedForm and
// bOverrideClosedForm properties: ClosedFormGrammars holds ClosedFormOn and ClosedFormOff (sk.lsys, seed 12345); ClosedFormActors
// holds live actors with inline sk.ls or sk.lsys text and seed 12345.
namespace CambrianaClosedFormLoadTests
{
	using UE::Geometry::FDynamicMesh3;

	FString FixturePath(const TCHAR* FileName)
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("Cambriana"));
		return Plugin ? FPaths::ConvertRelativePathToFull(FPaths::Combine(Plugin->GetBaseDir(), TEXT("Source/CambrianaEditor/Private/Tests/Fixtures"), FileName)) : FString();
	}

	/** Copies a fixture to where its package name resolves, as it was saved, and loads it. */
	UPackage* LoadFixturePackage(const TCHAR* PackageName, const FString& Extension, FString& OutFilename)
	{
		OutFilename = FPaths::ConvertRelativePathToFull(FPackageName::LongPackageNameToFilename(PackageName, Extension));
		const FString Source = FixturePath(*(FPackageName::GetShortName(PackageName) + Extension));
		if (IFileManager::Get().Copy(*OutFilename, *Source) != COPY_OK)
		{
			return nullptr;
		}
		return LoadPackage(nullptr, PackageName, LOAD_None);
	}

	void UnloadFixturePackage(UPackage* Package, const FString& Filename)
	{
		if (Package)
		{
			FText Error;
			UPackageTools::UnloadPackages({ Package }, Error, true);
		}
		IFileManager::Get().Delete(*Filename);
		IFileManager::Get().DeleteDirectory(*FPaths::GetPath(Filename));
	}

	TArray<FVector3d> PositionsOf(const FDynamicMesh3& Mesh)
	{
		TArray<FVector3d> Positions;
		for (const int32 Vertex : Mesh.VertexIndicesItr())
		{
			Positions.Add(Mesh.GetVertex(Vertex));
		}
		return Positions;
	}

	TArray<FVector3d> BuiltPositions(const FCambrianaBuildInput& Input)
	{
		return PositionsOf(Cambriana::BuildMesh(Input).Mesh);
	}

	const TCHAR* Describe(ECambrianaSurface Surface)
	{
		return Surface == ECambrianaSurface::Tubes ? TEXT("Tubes") : TEXT("Blocks");
	}

	struct FCoreCounts
	{
		int32 Vertices = -1;
		int32 Triangles = -1;
	};

	/** The core's counts for inline text at seed 12345 and 8 sides, closed form on or off, the surface override as given. */
	FCoreCounts CoreCounts(const FString& Text, bool bClosedForm, bool bOverrideSurface)
	{
		cambriana_build_settings Settings;
		cambriana_build_settings_init(&Settings, sizeof(Settings));
		Settings.seed = 12345;
		Settings.sides = 8;
		Settings.closed_form = bClosedForm ? 1u : 0u;
		const FTCHARToUTF8 Utf8(*Text);
		cambriana_result* Result = nullptr;
		if (Cambriana::DetectGrammarFormat(Text) == ECambrianaGrammarFormat::Legacy)
		{
			cambriana_build_legacy(Utf8.Get(), Utf8.Length(), &Settings, nullptr, &Result);
		}
		else
		{
			Settings.overrides = CAMBRIANA_OVERRIDE_SEED | (bOverrideSurface ? CAMBRIANA_OVERRIDE_SURFACE : 0u);
			cambriana_build_grammar(Utf8.Get(), Utf8.Length(), nullptr, &Settings, nullptr, &Result);
		}
		FCoreCounts Counts;
		if (Result)
		{
			uint64_t Count = 0;
			cambriana_result_surface_positions(Result, &Count);
			Counts.Vertices = static_cast<int32>(Count);
			cambriana_result_triangles(Result, &Count);
			Counts.Triangles = static_cast<int32>(Count);
			cambriana_result_destroy(Result);
		}
		return Counts;
	}

	// sk.lsys grows four unbranched chains of 20 segments; a tube ring has one vertex per side (SDD-surfacing.md, Tubes).
	constexpr int32 SkTubeVertices = 4 * (20 + 1) * 8;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaClosedFormGrammarLoadTest,
	"Cambriana.Editor.Load.GrammarSavedWithClosedFormLoadsAsTubesOrBlocksAndBuildsTheSameMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaClosedFormGrammarLoadTest::RunTest(const FString& Parameters)
{
	using namespace CambrianaClosedFormLoadTests;
	FString Filename;
	UPackage* Package = LoadFixturePackage(TEXT("/Game/CambrianaFixtures/ClosedFormGrammars"), FPackageName::GetAssetPackageExtension(), Filename);
	if (!TestNotNull(TEXT("The fixture package loads"), Package))
	{
		UnloadFixturePackage(Package, Filename);
		return false;
	}
	struct FCase
	{
		const TCHAR* Name;
		ECambrianaSurface Expected;
		const TCHAR* Statement;
	};
	for (const FCase& Case : { FCase{ TEXT("ClosedFormOn"), ECambrianaSurface::Tubes, TEXT("surface tubes") }, FCase{ TEXT("ClosedFormOff"), ECambrianaSurface::Blocks, TEXT("surface blocks") } })
	{
		const UCambrianaGrammar* Loaded = FindObject<UCambrianaGrammar>(Package, Case.Name);
		if (!TestNotNull(FString::Printf(TEXT("%s is in the package"), Case.Name), Loaded))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s loads with Surface %s"), Case.Name, Describe(Case.Expected)), Describe(Loaded->Surface), Describe(Case.Expected));

		// Closed form on or off built as the text's surface tubes or surface blocks statement does.
		UCambrianaGrammar* Stating = DuplicateObject(Loaded, GetTransientPackage());
		Stating->GrammarText = FString(Case.Statement) + TEXT("\n") + Loaded->GrammarText;
		Stating->Surface = Case.Expected == ECambrianaSurface::Tubes ? ECambrianaSurface::Blocks : ECambrianaSurface::Tubes;
		const TArray<FVector3d> Built = BuiltPositions(ACambrianaLiveActor::MakeBuildInputFor(*Loaded));
		TestTrue(FString::Printf(TEXT("%s builds a mesh"), Case.Name), Built.Num() > 0);
		TestTrue(FString::Printf(TEXT("%s builds the mesh of text stating %s"), Case.Name, Case.Statement), Built == BuiltPositions(ACambrianaLiveActor::MakeBuildInputFor(*Stating)));
		if (Case.Expected == ECambrianaSurface::Tubes)
		{
			TestEqual(TEXT("ClosedFormOn builds sk.lsys as tubes"), Built.Num(), SkTubeVertices);
		}
	}
	UnloadFixturePackage(Package, Filename);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaClosedFormActorLoadTest,
	"Cambriana.Editor.Load.LiveActorSavedWithClosedFormLoadsAsTubesOrBlocksWithItsOverrideAndBuildsTheSameMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaClosedFormActorLoadTest::RunTest(const FString& Parameters)
{
	using namespace CambrianaClosedFormLoadTests;
	FString Filename;
	UPackage* Package = LoadFixturePackage(TEXT("/Game/CambrianaFixtures/ClosedFormActors"), FPackageName::GetMapPackageExtension(), Filename);
	const UWorld* World = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
	if (!TestNotNull(TEXT("The fixture map loads"), World) || !TestNotNull(TEXT("The map has its level"), World->PersistentLevel.Get()))
	{
		UnloadFixturePackage(Package, Filename);
		return false;
	}
	struct FCase
	{
		const TCHAR* Name;
		ECambrianaSurface Expected;
		bool bOverride;
	};
	const FCase Cases[] = {
		{ TEXT("LegacyClosedFormOn"), ECambrianaSurface::Tubes, false },
		{ TEXT("LegacyClosedFormOff"), ECambrianaSurface::Blocks, false },
		{ TEXT("StatesTubesOverriddenToBlocks"), ECambrianaSurface::Blocks, true },
		{ TEXT("StatesBlocksOverriddenToTubes"), ECambrianaSurface::Tubes, true },
	};
	for (const FCase& Case : Cases)
	{
		ACambrianaLiveActor* Actor = FindObject<ACambrianaLiveActor>(World->PersistentLevel, Case.Name);
		if (!TestNotNull(FString::Printf(TEXT("%s is in the map"), Case.Name), Actor) || !TestNotNull(TEXT("Mesh component"), Actor->GetDynamicMeshComponent()))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s loads with Surface %s"), Case.Name, Describe(Case.Expected)), Describe(Actor->Surface), Describe(Case.Expected));
		TestEqual(FString::Printf(TEXT("%s keeps its override"), Case.Name), Actor->bOverrideSurface, Case.bOverride);

		Actor->Rebuild();
		const FDynamicMesh3& Built = *Actor->GetDynamicMeshComponent()->GetMesh();
		const FCoreCounts Expected = CoreCounts(Actor->InlineGrammar, Case.Expected == ECambrianaSurface::Tubes, Case.bOverride);
		TestTrue(FString::Printf(TEXT("%s builds a mesh"), Case.Name), Built.VertexCount() > 0);
		TestEqual(FString::Printf(TEXT("%s builds the core's vertices for closed form %s"), Case.Name, Case.Expected == ECambrianaSurface::Tubes ? TEXT("on") : TEXT("off")), Built.VertexCount(), Expected.Vertices);
		TestEqual(FString::Printf(TEXT("%s builds the core's triangles for closed form %s"), Case.Name, Case.Expected == ECambrianaSurface::Tubes ? TEXT("on") : TEXT("off")), Built.TriangleCount(), Expected.Triangles);
		if (Case.Expected == ECambrianaSurface::Tubes)
		{
			TestEqual(FString::Printf(TEXT("%s builds sk as tubes"), Case.Name), Built.VertexCount(), SkTubeVertices);
		}
	}
	UnloadFixturePackage(Package, Filename);
	return true;
}

#endif
