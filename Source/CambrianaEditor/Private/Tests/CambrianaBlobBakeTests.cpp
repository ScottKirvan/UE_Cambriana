#include "Animation/SkeletalMeshActor.h"
#include "BoneWeights.h"
#include "CambrianaBakeTestFixture.h"
#include "CambrianaBuild.h"
#include "CambrianaEditorTestUtilities.h"
#include "CambrianaLiveActor.h"
#include "CambrianaMeshComparison.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GPUSkinVertexFactory.h"
#include "Misc/AutomationTest.h"
#include "Rendering/SkeletalMeshModel.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Cambriana::Editor::Tests;

namespace CambrianaBlobBakeTests
{
	const TCHAR* PolygoniserName(ECambrianaPolygoniser Polygoniser)
	{
		return Polygoniser == ECambrianaPolygoniser::MarchingCubes ? TEXT("Marching Cubes") : TEXT("Surface Nets");
	}

	void MakeBlobs(UCambrianaGrammar& Grammar, ECambrianaPolygoniser Polygoniser, int32 Resolution, double Blend)
	{
		Grammar.GrammarText = LoadFile(FixturePath(TEXT("sk.lsys")));
		Grammar.Seed = 7177;
		Grammar.Surface = ECambrianaSurface::Blobs;
		Grammar.Polygoniser = Polygoniser;
		Grammar.BlobResolution = Resolution;
		Grammar.BlobBlend = Blend;
	}

	/**
	 * The influences a baked vertex keeps (SDD-rigging.md, Skinning): the strongest 12, then the strongest the skeletal mesh build
	 * keeps, 8 (EXTRA_BONE_INFLUENCES) unless the platform uses unlimited bone influences, and no more than the asset's or project's
	 * bone influence limit (MeshUtilities.cpp, the skeletal mesh build's influence count).
	 */
	int32 BakedInfluenceLimit(const USkeletalMesh& Mesh)
	{
		const FSkeletalMeshLODInfo* Lod = Mesh.GetLODInfo(0);
		const int32 AssetLimit = FGPUBaseSkinVertexFactory::GetBoneInfluenceLimitForAsset(Lod ? Lod->BuildSettings.BoneInfluenceLimit : 0);
		const int32 Limit = FMath::Min(MAX_TOTAL_INFLUENCES, AssetLimit);
		return Limit > EXTRA_BONE_INFLUENCES && !FGPUBaseSkinVertexFactory::UseUnlimitedBoneInfluences(Limit, nullptr) ? EXTRA_BONE_INFLUENCES : Limit;
	}

	/** ATS-28: a vertex keeps its strongest influences, up to Limit, renormalised to sum to 1. */
	TMap<int32, double> StrongestRenormalised(TConstArrayView<FCambrianaInfluence> Influences, int32 Limit)
	{
		TArray<FCambrianaInfluence> Sorted(Influences.GetData(), Influences.Num());
		Sorted.StableSort([](const FCambrianaInfluence& A, const FCambrianaInfluence& B) { return A.Weight > B.Weight; });
		Sorted.SetNum(FMath::Min(Sorted.Num(), Limit));
		double Total = 0.0;
		for (const FCambrianaInfluence& Influence : Sorted)
		{
			Total += Influence.Weight;
		}
		TMap<int32, double> Weights;
		for (const FCambrianaInfluence& Influence : Sorted)
		{
			Weights.Add(Influence.Bone, Influence.Weight / Total);
		}
		return Weights;
	}
}

using namespace CambrianaBlobBakeTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobBakeBindPoseTest,
	"Cambriana.Editor.BlobSkin.Bake.ABakedBlobSkinAtBindPoseMatchesTheLiveActorWithEitherPolygoniser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobBakeBindPoseTest::RunTest(const FString& Parameters)
{
	// ATS-28: the baked mesh placed at bind pose matches the live actor's within 0.001 cm.
	for (const ECambrianaPolygoniser Polygoniser : { ECambrianaPolygoniser::SurfaceNets, ECambrianaPolygoniser::MarchingCubes })
	{
		const FString Label = PolygoniserName(Polygoniser);
		FBakeFixture Fixture(Polygoniser == ECambrianaPolygoniser::MarchingCubes ? TEXT("BlobBindPoseMarchingCubes") : TEXT("BlobBindPoseSurfaceNets"));
		MakeBlobs(*Fixture.Grammar, Polygoniser, 96, 2.0);
		if (!TestTrue(Label + TEXT(": the blob skin bakes"), Fixture.BakeSkeletal().Status == ECambrianaBakeStatus::Baked))
		{
			continue;
		}
		ASkeletalMeshActor* Baked = PlaceAsset<ASkeletalMeshActor>(Fixture.FindSkeletalMesh());
		ACambrianaLiveActor* Live = PlaceInCurrentLevel(Fixture.Grammar);
		if (TestNotNull(Label + TEXT(": the baked skeletal mesh is placed"), Baked) && TestNotNull(Label + TEXT(": a live actor is placed"), Live))
		{
			TestTrue(Label + TEXT(": the live actor shows a blob skin"), Live->GetLastBuildReport().Surface == ECambrianaSurface::Blobs
				&& Live->GetLastBuildReport().Polygoniser == Polygoniser);
			UDynamicMeshComponent* LiveComponent = Live->GetDynamicMeshComponent();
			const TArray<FMeshTriangle> Skinned = SkinnedTrianglesOf(*Baked->GetSkeletalMeshComponent(), LiveComponent->GetComponentTransform());
			const FTriangleMatch Match = MatchTriangles(*LiveComponent->GetMesh(), Skinned);
			TestTrue(FString::Printf(TEXT("%s: the baked mesh at bind pose matches the live actor's triangles and vertices within 0.001 cm (%s)"),
				*Label, *Match.Describe()), Match.Matches());
		}
		if (Baked)
		{
			Baked->GetWorld()->EditorDestroyActor(Baked, false);
		}
		DestroyActor(Live);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCambrianaBlobBakeWeightsTest,
	"Cambriana.Editor.BlobSkin.Bake.ABakedBlobSkinsVerticesAreBoundToSeveralBonesTheirStrongestRenormalisedToTheEnginesLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCambrianaBlobBakeWeightsTest::RunTest(const FString& Parameters)
{
	// ATS-28: vertices are bound to several bones, the strongest kept and renormalised. A blend of 6 reaches far enough along sk's
	// chains for vertices near its root to have more influences than the skeletal mesh build keeps by default.
	constexpr double WeightTolerance = 0.002;
	for (const ECambrianaPolygoniser Polygoniser : { ECambrianaPolygoniser::SurfaceNets, ECambrianaPolygoniser::MarchingCubes })
	{
		const FString Label = PolygoniserName(Polygoniser);
		FBakeFixture Fixture(Polygoniser == ECambrianaPolygoniser::MarchingCubes ? TEXT("BlobWeightsMarchingCubes") : TEXT("BlobWeightsSurfaceNets"));
		MakeBlobs(*Fixture.Grammar, Polygoniser, 48, 6.0);
		const FCambrianaBuildResult Result = Cambriana::BuildMesh(ACambrianaLiveActor::MakeBuildInputFor(*Fixture.Grammar));
		TMap<FVector3f, int32> VertexAt;
		int32 MostInfluences = 0;
		for (const int32 Vid : Result.Mesh.VertexIndicesItr())
		{
			VertexAt.Add(FVector3f(Result.Mesh.GetVertex(Vid)), Vid);
			MostInfluences = FMath::Max(MostInfluences, Result.VertexInfluences.IsValidIndex(Vid) ? Result.VertexInfluences[Vid].Num() : 0);
		}
		if (!TestTrue(Label + TEXT(": the blob skin bakes"), Fixture.BakeSkeletal().Status == ECambrianaBakeStatus::Baked))
		{
			continue;
		}
		const USkeletalMesh* Mesh = Fixture.FindSkeletalMesh();
		const FSkeletalMeshModel* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
		if (!TestTrue(Label + TEXT(": the baked mesh has a LOD 0 model"), Model && Model->LODModels.Num() > 0))
		{
			continue;
		}
		const int32 Limit = BakedInfluenceLimit(*Mesh);
		TestTrue(FString::Printf(TEXT("%s: some vertex of the build has more influences (%d) than a baked vertex keeps (%d)"), *Label, MostInfluences, Limit),
			MostInfluences > Limit);
		int32 Vertices = 0;
		int32 Unmatched = 0;
		int32 SeveralBones = 0;
		int32 TooMany = 0;
		int32 NotSummingToOne = 0;
		int32 WrongWeights = 0;
		const double MaxRaw = UE::AnimationCore::FBoneWeight::GetMaxRawWeight();
		for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
		{
			for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
			{
				++Vertices;
				const int32* Vid = VertexAt.Find(Vertex.Position);
				if (!Vid)
				{
					++Unmatched;
					continue;
				}
				TMap<int32, double> Baked;
				double Sum = 0.0;
				for (int32 Slot = 0; Slot < MAX_TOTAL_INFLUENCES; ++Slot)
				{
					if (Vertex.InfluenceWeights[Slot] > 0 && Section.BoneMap.IsValidIndex(Vertex.InfluenceBones[Slot]))
					{
						const double Weight = Vertex.InfluenceWeights[Slot] / MaxRaw;
						Baked.FindOrAdd(Section.BoneMap[Vertex.InfluenceBones[Slot]] - 1) += Weight;
						Sum += Weight;
					}
				}
				SeveralBones += Baked.Num() > 1 ? 1 : 0;
				TooMany += Baked.Num() > Limit ? 1 : 0;
				NotSummingToOne += FMath::IsNearlyEqual(Sum, 1.0, WeightTolerance) ? 0 : 1;
				const TMap<int32, double> Expected = StrongestRenormalised(Result.VertexInfluences[*Vid], Limit);
				bool bWrong = false;
				for (const TPair<int32, double>& Pair : Expected)
				{
					bWrong |= !FMath::IsNearlyEqual(Baked.FindRef(Pair.Key), Pair.Value, WeightTolerance);
				}
				for (const TPair<int32, double>& Pair : Baked)
				{
					bWrong |= !Expected.Contains(Pair.Key) && Pair.Value > WeightTolerance;
				}
				WrongWeights += bWrong ? 1 : 0;
			}
		}
		TestTrue(Label + TEXT(": the baked mesh has vertices"), Vertices > 0);
		TestEqual(Label + TEXT(": baked vertices not at a vertex of the build"), Unmatched, 0);
		TestTrue(FString::Printf(TEXT("%s: baked vertices are bound to several bones (%d of %d)"), *Label, SeveralBones, Vertices), SeveralBones > 0);
		TestEqual(Label + TEXT(": baked vertices bound to more bones than the limit"), TooMany, 0);
		TestEqual(Label + TEXT(": baked vertices whose weights do not sum to 1"), NotSummingToOne, 0);
		TestEqual(Label + TEXT(": baked vertices whose weights are not their strongest influences renormalised"), WrongWeights, 0);
	}
	return true;
}

#endif
