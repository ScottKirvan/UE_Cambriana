#include "CambrianaMarchingCubes.h"

#include "Async/ParallelFor.h"
#include "Generators/MarchingCubes.h"

using UE::Geometry::FIndex3i;
using UE::Geometry::FVector3i;

namespace
{
	// Voxels are visited in cubic bricks of this many voxels a side, only where a reach may meet them, as the core's surface nets visit them.
	constexpr int32 BrickSize = 8;

	/**
	 * FMarchingCubes visiting only the given bricks of cells, in parallel. Generate() visits every cell of the bounds and
	 * GenerateContinuation() only cells joined to a seed by the surface; neither visits exactly the cells within reach.
	 */
	class FBrickMarchingCubes final : public UE::Geometry::FMarchingCubes
	{
	public:
		/** The cells of the grid on each axis, as Generate() counts them from the bounds and cube size. */
		FVector3i CountCells()
		{
			SetDimensions();
			return CellDimensions;
		}

		void GenerateInBricks(TConstArrayView<FVector3i> Bricks)
		{
			SetDimensions();
			GridBounds = UE::Geometry::FAxisAlignedBox3i(FVector3i::Zero(), CellDimensions - FVector3i(1, 1, 1));
			BlockedCornerValuesGrid.Reset(CellDimensions.X + 1, CellDimensions.Y + 1, CellDimensions.Z + 1, FMathf::MaxReal);
			InitHashTables();
			ResetMesh();
			parallel_mesh_access = true;
			ParallelFor(Bricks.Num(), [this, Bricks](int32 Index)
			{
				FGridCell Cell;
				int Vertices[12];
				const FVector3i First = Bricks[Index] * BrickSize;
				const FVector3i Last(FMath::Min(First.X + BrickSize, CellDimensions.X), FMath::Min(First.Y + BrickSize, CellDimensions.Y),
					FMath::Min(First.Z + BrickSize, CellDimensions.Z));
				for (int32 Z = First.Z; Z < Last.Z; ++Z)
				{
					for (int32 Y = First.Y; Y < Last.Y; ++Y)
					{
						for (int32 X = First.X; X < Last.X; ++X)
						{
							initialize_cell(Cell, FVector3i(X, Y, Z));
							polygonize_cell(Cell, Vertices);
						}
					}
				}
			});
			parallel_mesh_access = false;
			BuildMesh();
		}
	};
}

namespace
{
	double SegmentDistance(const FVector3d& Point, const Cambriana::FBlobReach& Segment)
	{
		const FVector3d Axis = Segment.End - Segment.Start;
		const double LengthSquared = Axis.SquaredLength();
		const double T = LengthSquared > 0.0 ? FMath::Clamp((Point - Segment.Start).Dot(Axis) / LengthSquared, 0.0, 1.0) : 0.0;
		return FVector3d::Distance(Point, Segment.Start + T * Axis);
	}

	/** The bricks of cells that may meet a reach, in ascending order. */
	TArray<FVector3i> BricksInReach(const Cambriana::FBlobGrid& Grid, const FVector3i& Cells, TConstArrayView<Cambriana::FBlobReach> Reaches)
	{
		const FVector3i LastBrick((Cells.X - 1) / BrickSize, (Cells.Y - 1) / BrickSize, (Cells.Z - 1) / BrickSize);
		const double BrickEdge = BrickSize * Grid.VoxelSize;
		const double BrickHalfDiagonal = 0.5 * BrickEdge * UE_SQRT_3;
		TSet<FIntVector> Found;
		for (const Cambriana::FBlobReach& Reach : Reaches)
		{
			const FVector3d Low = Reach.Start.ComponentMin(Reach.End) - FVector3d(Reach.Reach) - Grid.Origin;
			const FVector3d High = Reach.Start.ComponentMax(Reach.End) + FVector3d(Reach.Reach) - Grid.Origin;
			FVector3i From;
			FVector3i To;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				From[Axis] = FMath::Clamp(FMath::FloorToInt32(Low[Axis] / BrickEdge), 0, LastBrick[Axis]);
				To[Axis] = FMath::Clamp(FMath::FloorToInt32(High[Axis] / BrickEdge), 0, LastBrick[Axis]);
			}
			for (int32 Z = From.Z; Z <= To.Z; ++Z)
			{
				for (int32 Y = From.Y; Y <= To.Y; ++Y)
				{
					for (int32 X = From.X; X <= To.X; ++X)
					{
						const FVector3d Centre = Grid.Origin + (FVector3d(X, Y, Z) + FVector3d(0.5)) * BrickEdge;
						if (SegmentDistance(Centre, Reach) <= Reach.Reach + BrickHalfDiagonal + Grid.VoxelSize)
						{
							Found.Add(FIntVector(X, Y, Z));
						}
					}
				}
			}
		}
		TArray<FVector3i> Bricks;
		Bricks.Reserve(Found.Num());
		for (const FIntVector& Brick : Found)
		{
			Bricks.Add(FVector3i(Brick.X, Brick.Y, Brick.Z));
		}
		Bricks.Sort([](const FVector3i& A, const FVector3i& B)
		{
			return A.Z != B.Z ? A.Z < B.Z : (A.Y != B.Y ? A.Y < B.Y : A.X < B.X);
		});
		return Bricks;
	}

	bool PositionLess(const FVector3d& A, const FVector3d& B)
	{
		return A.X != B.X ? A.X < B.X : (A.Y != B.Y ? A.Y < B.Y : A.Z < B.Z);
	}

	/** Orders vertices by position and triangles by their vertices, each triangle starting at its lowest vertex, keeping its winding. */
	Cambriana::FBlobSkinTriangles InCanonicalOrder(const TArray<FVector3d>& Positions, const TArray<FIndex3i>& Triangles)
	{
		TArray<int32> Order;
		Order.SetNumUninitialized(Positions.Num());
		for (int32 Index = 0; Index < Order.Num(); ++Index)
		{
			Order[Index] = Index;
		}
		Order.Sort([&Positions](int32 A, int32 B) { return PositionLess(Positions[A], Positions[B]); });
		TArray<int32> NewIndex;
		NewIndex.SetNumUninitialized(Positions.Num());
		Cambriana::FBlobSkinTriangles Out;
		Out.Positions.Reserve(Positions.Num());
		for (int32 Index = 0; Index < Order.Num(); ++Index)
		{
			NewIndex[Order[Index]] = Index;
			Out.Positions.Add(Positions[Order[Index]]);
		}
		Out.Triangles.Reserve(Triangles.Num());
		for (const FIndex3i& Triangle : Triangles)
		{
			FIndex3i Mapped(NewIndex[Triangle.A], NewIndex[Triangle.B], NewIndex[Triangle.C]);
			while (Mapped.A > Mapped.B || Mapped.A > Mapped.C)
			{
				Mapped = FIndex3i(Mapped.B, Mapped.C, Mapped.A);
			}
			Out.Triangles.Add(Mapped);
		}
		Out.Triangles.Sort([](const FIndex3i& A, const FIndex3i& B)
		{
			return A.A != B.A ? A.A < B.A : (A.B != B.B ? A.B < B.B : A.C < B.C);
		});
		return Out;
	}
}

namespace Cambriana
{
	FBlobSkinTriangles PolygoniseByMarchingCubes(TFunction<double(const FVector3d&)> Field, const FBlobGrid& Grid, TConstArrayView<FBlobReach> Reaches)
	{
		if (Grid.VoxelSize <= 0.0 || Grid.Counts[0] == 0 || Grid.Counts[1] == 0 || Grid.Counts[2] == 0 || Reaches.IsEmpty())
		{
			return {};
		}
		FBrickMarchingCubes MarchingCubes;
		// FMarchingCubes puts inside where the implicit value is below the iso value; the blob field is inside above its threshold.
		MarchingCubes.Implicit = [Field = MoveTemp(Field)](const FVector3d& Point) { return -Field(Point); };
		MarchingCubes.IsoValue = -Grid.Threshold;
		// FMarchingCubes winds its triangles the other way from Unreal's front faces, which the core's skin follows.
		MarchingCubes.bReverseOrientation = true;
		MarchingCubes.CubeSize = Grid.VoxelSize;
		MarchingCubes.Bounds = UE::Geometry::FAxisAlignedBox3d(Grid.Origin,
			Grid.Origin + Grid.VoxelSize * FVector3d(double(Grid.Counts[0]), double(Grid.Counts[1]), double(Grid.Counts[2])));
		const TArray<FVector3i> Bricks = BricksInReach(Grid, MarchingCubes.CountCells(), Reaches);
		MarchingCubes.GenerateInBricks(Bricks);
		return InCanonicalOrder(MarchingCubes.Vertices, MarchingCubes.Triangles);
	}
}
