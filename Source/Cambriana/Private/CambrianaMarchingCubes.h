#pragma once

#include "CoreMinimal.h"
#include "IndexTypes.h"

namespace Cambriana
{
	/** The cubic voxels a blob skin is polygonised on: Counts[axis] voxels of edge VoxelSize from Origin. */
	struct FBlobGrid
	{
		FVector3d Origin = FVector3d::ZeroVector;
		double VoxelSize = 0.0;
		uint64 Counts[3] = { 0, 0, 0 };
		double Threshold = 0.0;
	};

	/** A segment and the distance from it within which the field may be above zero. */
	struct FBlobReach
	{
		FVector3d Start = FVector3d::ZeroVector;
		FVector3d End = FVector3d::ZeroVector;
		double Reach = 0.0;
	};

	struct FBlobSkinTriangles
	{
		TArray<FVector3d> Positions;
		/** Front faces follow Unreal: the outward normal of {a, b, c} is cross(c - a, b - a). */
		TArray<UE::Geometry::FIndex3i> Triangles;
	};

	/**
	 * Polygonises the surface where Field equals the grid's threshold, inside where it is above, with UE::Geometry::FMarchingCubes on the
	 * grid's corners, visiting only voxels that may lie within a reach. Vertices on a voxel edge are shared. The same input gives the same
	 * vertices and triangles in the same order. Field is called from several threads at once.
	 */
	FBlobSkinTriangles PolygoniseByMarchingCubes(TFunction<double(const FVector3d&)> Field, const FBlobGrid& Grid, TConstArrayView<FBlobReach> Reaches);
}
