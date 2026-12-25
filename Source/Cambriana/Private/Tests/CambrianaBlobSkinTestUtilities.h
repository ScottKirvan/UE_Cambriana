#pragma once

#include "CambrianaBuild.h"
#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"

/** The bone capsules' field computed from SDD-surfacing.md, Bone capsules, independently of the core. */
namespace Cambriana::Tests::Blobs
{
	struct FCapsule
	{
		FVector3d Start;
		FVector3d End;
		double Radius = 0.0;
		double Reach = 0.0;
	};

	/** Each drawn bone with radius r > 0 reaches R = blend × r. */
	inline TArray<FCapsule> CapsulesOf(TConstArrayView<FCambrianaBone> Bones, double Blend)
	{
		TArray<FCapsule> Capsules;
		for (const FCambrianaBone& Bone : Bones)
		{
			if (Bone.Kind == ECambrianaBoneKind::DrawnSegment && Bone.Radius > 0.0)
			{
				Capsules.Add({ Bone.Start, Bone.End, Bone.Radius, Blend * Bone.Radius });
			}
		}
		return Capsules;
	}

	inline double SegmentDistance(const FVector3d& Point, const FVector3d& Start, const FVector3d& End)
	{
		const FVector3d Axis = End - Start;
		const double LengthSquared = Axis.SquaredLength();
		const double T = LengthSquared > 0.0 ? FMath::Clamp((Point - Start).Dot(Axis) / LengthSquared, 0.0, 1.0) : 0.0;
		return FVector3d::Distance(Point, Start + T * Axis);
	}

	/** The sum over capsules of (1 - d² / R²)³ for d < R. */
	inline double FieldAt(TConstArrayView<FCapsule> Capsules, const FVector3d& Point)
	{
		double Sum = 0.0;
		for (const FCapsule& Capsule : Capsules)
		{
			const double D = SegmentDistance(Point, Capsule.Start, Capsule.End);
			if (D < Capsule.Reach)
			{
				const double Falloff = 1.0 - (D * D) / (Capsule.Reach * Capsule.Reach);
				Sum += Falloff * Falloff * Falloff;
			}
		}
		return Sum;
	}

	/** T = (1 - 1 / blend²)³. */
	inline double ThresholdOf(double Blend)
	{
		const double Base = 1.0 - 1.0 / (Blend * Blend);
		return Base * Base * Base;
	}

	/** The largest dimension of the box of every capsule's reach, divided by the resolution. */
	inline double VoxelSizeOf(TConstArrayView<FCapsule> Capsules, int32 Resolution)
	{
		FBox3d Box(ForceInit);
		for (const FCapsule& Capsule : Capsules)
		{
			Box += FBox3d(Capsule.Start.ComponentMin(Capsule.End) - FVector3d(Capsule.Reach), Capsule.Start.ComponentMax(Capsule.End) + FVector3d(Capsule.Reach));
		}
		return Box.GetSize().GetMax() / Resolution;
	}

	/** Edges with fewer than two triangles; a closed skin has none. FDynamicMesh3 holds at most two triangles on an edge. */
	inline int32 CountOpenEdges(const UE::Geometry::FDynamicMesh3& Mesh)
	{
		int32 Open = 0;
		for (const int32 Edge : Mesh.EdgeIndicesItr())
		{
			Open += Mesh.IsBoundaryEdge(Edge) ? 1 : 0;
		}
		return Open;
	}

	/** Whether the field crosses the threshold within one voxel of Point along some axis: its samples there straddle it. */
	inline bool IsWithinOneVoxelOfTheSurface(TConstArrayView<FCapsule> Capsules, double Threshold, double Voxel, const FVector3d& Point)
	{
		constexpr int32 Steps = 8;
		double Lowest = TNumericLimits<double>::Max();
		double Highest = TNumericLimits<double>::Lowest();
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			FVector3d Direction = FVector3d::ZeroVector;
			Direction[Axis] = 1.0;
			for (int32 Step = -Steps; Step <= Steps; ++Step)
			{
				const double Value = FieldAt(Capsules, Point + Direction * (Voxel * Step / Steps));
				Lowest = FMath::Min(Lowest, Value);
				Highest = FMath::Max(Highest, Value);
			}
		}
		return Lowest <= Threshold && Threshold <= Highest;
	}

	inline int32 CountVerticesOffTheSurface(const UE::Geometry::FDynamicMesh3& Mesh, TConstArrayView<FCapsule> Capsules, double Threshold, double Voxel)
	{
		int32 Off = 0;
		for (const int32 Vid : Mesh.VertexIndicesItr())
		{
			Off += IsWithinOneVoxelOfTheSurface(Capsules, Threshold, Voxel, Mesh.GetVertex(Vid)) ? 0 : 1;
		}
		return Off;
	}

	/** Vertices whose distance from the lone capsule's segment differs from its radius by more than one voxel. */
	inline int32 CountVerticesOffTheCapsule(const UE::Geometry::FDynamicMesh3& Mesh, const FCapsule& Capsule, double Voxel)
	{
		int32 Off = 0;
		for (const int32 Vid : Mesh.VertexIndicesItr())
		{
			const double D = SegmentDistance(Mesh.GetVertex(Vid), Capsule.Start, Capsule.End);
			Off += FMath::Abs(D - Capsule.Radius) <= Voxel ? 0 : 1;
		}
		return Off;
	}

	inline int32 CountVerticesWhoseWeightsDoNotSumToOne(const FCambrianaBuildResult& Result)
	{
		int32 Wrong = 0;
		for (const int32 Vid : Result.Mesh.VertexIndicesItr())
		{
			double Sum = 0.0;
			if (Result.VertexInfluences.IsValidIndex(Vid))
			{
				for (const FCambrianaInfluence& Influence : Result.VertexInfluences[Vid])
				{
					Sum += Influence.Weight;
				}
			}
			Wrong += FMath::IsNearlyEqual(Sum, 1.0, 1e-6) ? 0 : 1;
		}
		return Wrong;
	}

	inline TArray<FVector3d> PositionsOf(const UE::Geometry::FDynamicMesh3& Mesh)
	{
		TArray<FVector3d> Positions;
		for (const int32 Vid : Mesh.VertexIndicesItr())
		{
			Positions.Add(Mesh.GetVertex(Vid));
		}
		return Positions;
	}
}
