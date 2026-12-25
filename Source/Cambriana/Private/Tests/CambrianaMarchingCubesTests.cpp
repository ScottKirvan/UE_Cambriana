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
using Cambriana::Tests::EditProperty;
using Cambriana::Tests::LoadFixture;
using Cambriana::Tests::MakeGrammar;

namespace CambrianaMarchingCubesTests
{
	const FName PolygoniserName = GET_MEMBER_NAME_CHECKED(ACambrianaLiveActor, Polygoniser);

	FCambrianaBuildResult BuildBlobs(const FString& Text, ECambrianaPolygoniser Polygoniser, int32 Resolution = 96, double Blend = 2.0)
	{
		FCambrianaBuildInput Input;
		Input.GrammarText = Text;
		Input.Settings.Surface = ECambrianaSurface::Blobs;
		Input.Settings.BlobResolution = Resolution;
		Input.Settings.BlobBlend = Blend;
		Input.Settings.Polygoniser = Polygoniser;
		return Cambriana::BuildMesh(Input);
	}

	int32 CountDuplicatedPositions(const UE::Geometry::FDynamicMesh3& Mesh)
	{
		TArray<FVector3d> Positions = PositionsOf(Mesh);
		Positions.Sort([](const FVector3d& A, const FVector3d& B)
		{
			return A.X != B.X ? A.X < B.X : (A.Y != B.Y ? A.Y < B.Y : A.Z < B.Z);
		});
		int32 Duplicated = 0;
		for (int32 Index = 1; Index < Positions.Num(); ++Index)
		{
			Duplicated += Positions[Index] == Positions[Index - 1] ? 1 : 0;
		}
		return Duplicated;
	}

	/** Triangles whose front face, by the core's rule that {a, b, c} faces cross(c - a, b - a), points toward the capsule's segment. */
	int32 CountInwardTriangles(const UE::Geometry::FDynamicMesh3& Mesh, const FCapsule& Capsule)
	{
		int32 Inward = 0;
		for (const int32 Tid : Mesh.TriangleIndicesItr())
		{
			FVector3d A, B, C;
			Mesh.GetTriVertices(Tid, A, B, C);
			const FVector3d Normal = (C - A).Cross(B - A);
			const FVector3d Centroid = (A + B + C) / 3.0;
			const FVector3d Axis = Capsule.End - Capsule.Start;
			const double T = FMath::Clamp((Centroid - Capsule.Start).Dot(Axis) / Axis.SquaredLength(), 0.0, 1.0);
			Inward += Normal.Dot(Centroid - (Capsule.Start + T * Axis)) > 0.0 ? 0 : 1;
		}
		return Inward;
	}
}

using namespace CambrianaMarchingCubesTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaMarchingCubesSkSkinTest,
	"Cambriana.BlobSkin.MarchingCubes.ALiveActorPlacedFromAnSkAssetShowsOneClosedSkinOnTheBonesFieldWithEitherPolygoniser",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaMarchingCubesSkSkinTest::RunTest(const FString& Parameters)
{
	// ATS-26: Surface Nets and then Marching Cubes each show one closed skin, every vertex within one voxel of the field's surface.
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
	TestTrue(TEXT("Placed with Surface Nets"), Actor->GetLastBuildReport().Polygoniser == ECambrianaPolygoniser::SurfaceNets);
	const TArray<FVector3d> SurfaceNets = PositionsOf(*Actor->GetDynamicMeshComponent()->GetMesh());

	Actor->bOverridePolygoniser = true;
	Actor->Polygoniser = ECambrianaPolygoniser::MarchingCubes;
	Actor->Rebuild();
	TestTrue(TEXT("Built with Marching Cubes"), Actor->GetLastBuildReport().Polygoniser == ECambrianaPolygoniser::MarchingCubes);
	const UE::Geometry::FDynamicMesh3& Mesh = *Actor->GetDynamicMeshComponent()->GetMesh();
	const TArray<FCapsule> Capsules = CapsulesOf(Cambriana::BuildMesh(Actor->GetLastBuildInput()).Bones, 2.0);
	TestTrue(TEXT("The build has drawn bones"), Capsules.Num() > 0);
	TestTrue(TEXT("The skin has triangles"), Mesh.TriangleCount() > 0);
	TestEqual(TEXT("Every edge is in two triangles"), CountOpenEdges(Mesh), 0);
	TestEqual(TEXT("Vertices more than one voxel from the field's surface"), CountVerticesOffTheSurface(Mesh, Capsules, ThresholdOf(2.0), VoxelSizeOf(Capsules, 96)), 0);
	TestEqual(TEXT("No two vertices share a position"), CountDuplicatedPositions(Mesh), 0);
	TestTrue(TEXT("Marching Cubes triangulates the field differently from Surface Nets"), PositionsOf(Mesh) != SurfaceNets);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaMarchingCubesLoneBoneTest,
	"Cambriana.BlobSkin.MarchingCubes.ALoneBonesSkinIsItsCapsuleFacingOutWithSharedVerticesAndWeightsSummingToOne",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaMarchingCubesLoneBoneTest::RunTest(const FString& Parameters)
{
	// ATS-27: every vertex within one voxel of the capsule of the bone's radius, and its skin weights sum to 1.
	for (const double Blend : { 2.0, 4.0 })
	{
		const FCambrianaBuildResult Result = BuildBlobs(TEXT("axiom F\n"), ECambrianaPolygoniser::MarchingCubes, 32, Blend);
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
		TestEqual(Label + TEXT(": no two vertices share a position"), CountDuplicatedPositions(Result.Mesh), 0);
		TestEqual(Label + TEXT(": triangles facing the bone"), CountInwardTriangles(Result.Mesh, Capsules[0]), 0);
	}
	const FCambrianaBuildResult First = BuildBlobs(TEXT("axiom F\n"), ECambrianaPolygoniser::MarchingCubes, 32);
	const FCambrianaBuildResult Second = BuildBlobs(TEXT("axiom F\n"), ECambrianaPolygoniser::MarchingCubes, 32);
	TestTrue(TEXT("The same input builds the same vertices"), PositionsOf(First.Mesh) == PositionsOf(Second.Mesh));
	TestTrue(TEXT("The build reports Marching Cubes"), First.Report.Polygoniser == ECambrianaPolygoniser::MarchingCubes);
	const FCambrianaBuildResult SurfaceNets = BuildBlobs(TEXT("axiom F\n"), ECambrianaPolygoniser::SurfaceNets, 32);
	const TArray<FCapsule> Capsules = CapsulesOf(SurfaceNets.Bones, 2.0);
	if (TestEqual(TEXT("Surface Nets: one drawn bone"), Capsules.Num(), 1))
	{
		TestEqual(TEXT("Surface Nets faces out by the same rule"), CountInwardTriangles(SurfaceNets.Mesh, Capsules[0]), 0);
	}
	TestTrue(TEXT("Marching Cubes triangulates the field differently from Surface Nets"),
		PositionsOf(First.Mesh) != PositionsOf(BuildBlobs(TEXT("axiom F\n"), ECambrianaPolygoniser::SurfaceNets, 32).Mesh));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaPolygoniserSettingTest,
	"Cambriana.BlobSkin.ThePolygoniserComesFromTheActorsOverrideThenTheAssetThenSurfaceNetsAndIsUsedOnlyForBlobs",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCambrianaPolygoniserSettingTest::RunTest(const FString& Parameters)
{
	// SDD-unreal.md, Live actor: the polygoniser is never in grammar text; it comes from the actor's override, else the asset, else Surface Nets.
	TestTrue(TEXT("The actor's polygoniser defaults to Surface Nets"), GetDefault<ACambrianaLiveActor>()->Polygoniser == ECambrianaPolygoniser::SurfaceNets);
	TestFalse(TEXT("The actor's polygoniser override is off by default"), GetDefault<ACambrianaLiveActor>()->bOverridePolygoniser);
	TestTrue(TEXT("The asset's polygoniser defaults to Surface Nets"), GetDefault<UCambrianaGrammar>()->Polygoniser == ECambrianaPolygoniser::SurfaceNets);
	TestTrue(TEXT("Build settings default to Surface Nets"), FCambrianaBuildSettings().Polygoniser == ECambrianaPolygoniser::SurfaceNets);

	FCambrianaTestWorld World;
	ACambrianaLiveActor* Actor = World.Get()->SpawnActor<ACambrianaLiveActor>();
	if (!TestNotNull(TEXT("A live actor spawns"), Actor))
	{
		return false;
	}
	UCambrianaGrammar* Grammar = MakeGrammar(TEXT("axiom F\n"));
	Grammar->Surface = ECambrianaSurface::Blobs;
	Grammar->BlobResolution = 16;
	Grammar->Polygoniser = ECambrianaPolygoniser::MarchingCubes;
	Actor->PlaceFromGrammar(Grammar);
	TestTrue(TEXT("Placement starts the actor's polygoniser from the asset"), Actor->Polygoniser == ECambrianaPolygoniser::MarchingCubes);
	TestTrue(TEXT("The asset's polygoniser is used"), Actor->GetLastBuildReport().Polygoniser == ECambrianaPolygoniser::MarchingCubes);
	TestFalse(TEXT("With the override off the actor's own polygoniser is not used"), Actor->UsesOwnValue(PolygoniserName));

	Actor->bOverridePolygoniser = true;
	Actor->Polygoniser = ECambrianaPolygoniser::SurfaceNets;
	Actor->Rebuild();
	TestTrue(TEXT("The actor's overridden polygoniser is used"), Actor->GetLastBuildReport().Polygoniser == ECambrianaPolygoniser::SurfaceNets);
	TestTrue(TEXT("With the override on and blobs the actor's polygoniser is used"), Actor->UsesOwnValue(PolygoniserName));
	TestFalse(TEXT("The moved polygoniser is not at its starting value"), Actor->IsAtStartingValue(PolygoniserName));
	Actor->ResetToStartingValue(PolygoniserName);
	TestTrue(TEXT("The polygoniser resets to the asset's"), Actor->Polygoniser == ECambrianaPolygoniser::MarchingCubes);

	Grammar->Surface = ECambrianaSurface::Tubes;
	TestFalse(TEXT("A build without blobs does not use the polygoniser"), Actor->UsesOwnValue(PolygoniserName));

	Actor->SetGrammar(nullptr);
	Actor->InlineGrammar = TEXT("surface blobs\nblobresolution 16\naxiom F\n");
	Actor->bOverridePolygoniser = false;
	TestTrue(TEXT("Without an asset the actor's polygoniser is used"), Actor->UsesOwnValue(PolygoniserName));
	TestTrue(TEXT("Without an asset the polygoniser starts from Surface Nets"), Actor->GetStartingSettings().Polygoniser == ECambrianaPolygoniser::SurfaceNets);
	Actor->Polygoniser = ECambrianaPolygoniser::MarchingCubes;
	Actor->Rebuild();
	TestTrue(TEXT("Without an asset the actor's polygoniser is used with its override off"),
		Actor->GetLastBuildReport().Polygoniser == ECambrianaPolygoniser::MarchingCubes);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaPolygoniserSwitchRebuildsTest,
	"Cambriana.BlobSkin.SwitchingThePolygoniserOnTheAssetOrTheActorRebuildsTheActor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaPolygoniserSwitchRebuildsTest::RunTest(const FString& Parameters)
{
	// ATS-26: switching the polygoniser in the asset's or the actor's Details rebuilds the actor.
	FCambrianaTestWorld World;
	ACambrianaLiveActor* Actor = World.Get()->SpawnActor<ACambrianaLiveActor>();
	if (!TestNotNull(TEXT("A live actor spawns"), Actor))
	{
		return false;
	}
	UCambrianaGrammar* Grammar = MakeGrammar(TEXT("axiom F\n"));
	Grammar->Surface = ECambrianaSurface::Blobs;
	Grammar->BlobResolution = 16;
	Actor->PlaceFromGrammar(Grammar);
	const TArray<FVector3d> SurfaceNets = PositionsOf(*Actor->GetDynamicMeshComponent()->GetMesh());

	int32 Before = Actor->GetBuildCount();
	EditProperty(Grammar, GET_MEMBER_NAME_CHECKED(UCambrianaGrammar, Polygoniser), [Grammar] { Grammar->Polygoniser = ECambrianaPolygoniser::MarchingCubes; });
	TestEqual(TEXT("Switching the asset's polygoniser rebuilds the actor once"), Actor->GetBuildCount(), Before + 1);
	const TArray<FVector3d> MarchingCubes = PositionsOf(*Actor->GetDynamicMeshComponent()->GetMesh());
	TestTrue(TEXT("The actor shows the Marching Cubes skin"), MarchingCubes != SurfaceNets);

	Before = Actor->GetBuildCount();
	EditProperty(Actor, PolygoniserName, [Actor] { Actor->bOverridePolygoniser = true; Actor->Polygoniser = ECambrianaPolygoniser::SurfaceNets; });
	TestTrue(TEXT("Switching the actor's polygoniser rebuilds it"), Actor->GetBuildCount() > Before);
	TestTrue(TEXT("The actor shows the Surface Nets skin again"), PositionsOf(*Actor->GetDynamicMeshComponent()->GetMesh()) == SurfaceNets);
	return true;
}

#endif
