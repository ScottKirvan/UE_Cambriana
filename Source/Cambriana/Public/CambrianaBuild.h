#pragma once

#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"

#include "CambrianaBuild.generated.h"

/** A string whose == and != respect case; FString's ignore it, but grammar text is case-sensitive. */
struct FCambrianaCaseSensitiveString : FString
{
	using FString::FString;
	FCambrianaCaseSensitiveString() = default;
	FCambrianaCaseSensitiveString(const FString& Text) : FString(Text) {}
	FCambrianaCaseSensitiveString(FString&& Text) : FString(MoveTemp(Text)) {}

	bool operator==(const FCambrianaCaseSensitiveString& Other) const
	{
		return Equals(Other, ESearchCase::CaseSensitive);
	}
};

template <>
struct TIsContiguousContainer<FCambrianaCaseSensitiveString>
{
	static constexpr bool Value = true;
};

UENUM()
enum class ECambrianaSizeMode : uint8
{
	Fit,
	Step,
};

/** How the build surfaces each bone. */
UENUM()
enum class ECambrianaSurface : uint8
{
	/** Wraps each bone in a tube. */
	Tubes,
	/** Gives each bone a box. */
	Blocks,
	/** Wraps the bones in one skin that melts together where they meet. */
	Blobs,
};

/** How a blob skin's field becomes triangles. */
UENUM()
enum class ECambrianaPolygoniser : uint8
{
	/** The core's surface nets: one vertex in each voxel the surface crosses. */
	SurfaceNets,
	/** Unreal's marching cubes: one vertex on each voxel edge the surface crosses. */
	MarchingCubes,
};

/** Settings for one build. Unset header settings fall back to the grammar's own values; unset budgets to the core's defaults. */
struct FCambrianaBuildSettings
{
	TOptional<double> Recursion;
	TOptional<double> BasicAngle;
	TOptional<double> Thickness;
	double MinThickness = 0.0;
	ECambrianaSurface Surface = ECambrianaSurface::Tubes;
	int32 Sides = 8;
	/** The voxels across the largest dimension of the bones' reach, 8 to 1024. */
	int32 BlobResolution = 96;
	/** How far each bone's field reaches, as a multiple of its radius; greater than 1, at most 16. */
	double BlobBlend = 2.0;
	/** Never stated by grammar text. */
	ECambrianaPolygoniser Polygoniser = ECambrianaPolygoniser::SurfaceNets;
	ECambrianaSizeMode SizeMode = ECambrianaSizeMode::Fit;
	double SizeValue = 200.0;
	/** Cambriana grammar text uses SizeMode and SizeValue only when set; otherwise its own size or step, else the core's default. */
	bool bOverrideGrammarSize = false;
	/** Cambriana grammar text stating neither size nor step uses SizeMode and SizeValue instead of the core's default. */
	bool bSizeForGrammarWithoutSize = false;
	/** Cambriana grammar text uses Sides, Surface and MinThickness over its own sides, surface and minthickness only when set. */
	bool bOverrideGrammarSides = false;
	bool bOverrideGrammarSurface = false;
	bool bOverrideGrammarMinThickness = false;
	/** Cambriana grammar text uses BlobResolution and BlobBlend over its own blobresolution and blobblend only when set. */
	bool bOverrideGrammarBlobResolution = false;
	bool bOverrideGrammarBlobBlend = false;
	TOptional<uint64> ProductionBudget;
	TOptional<uint64> BoneBudget;
	TOptional<uint64> WorkBudget;
	TOptional<uint64> VertexBudget;

	bool operator==(const FCambrianaBuildSettings&) const = default;
};

UENUM()
enum class ECambrianaParameterTier : uint8
{
	None,
	Pose,
	Shape,
	Structure,
};

/** A value stored for a grammar parameter, by its case-sensitive name. */
USTRUCT()
struct FCambrianaParameterValue
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	UPROPERTY()
	double Value = 0.0;

	bool operator==(const FCambrianaParameterValue& Other) const
	{
		return Name.Equals(Other.Name, ESearchCase::CaseSensitive) && Value == Other.Value;
	}
};

/** A parameter declared by Cambriana grammar text. */
struct FCambrianaParameter
{
	FString Name;
	ECambrianaParameterTier Tier = ECambrianaParameterTier::None;
	/** The value the text gives it. */
	double TextValue = 0.0;
	/** The value a build uses: the stored value, else the text's value computed with the stored values of earlier parameters. */
	double Value = 0.0;
	bool bStored = false;
};

struct FCambrianaBuildInput
{
	FCambrianaCaseSensitiveString GrammarText;
	FCambrianaBuildSettings Settings;
	uint32 Seed = 0;
	/** Applied to the parameters Cambriana grammar text declares; values for other names, and for legacy text, are ignored. */
	TArray<FCambrianaParameterValue> ParameterValues;

	bool operator==(const FCambrianaBuildInput&) const = default;
};

enum class ECambrianaDiagnosticSeverity : uint8
{
	Warning,
	Error,
};

enum class ECambrianaDiagnosticCode : uint8
{
	Unknown,
	MissingEndMarker,
	InvalidNumber,
	MissingSetting,
	MissingAxiom,
	MalformedRule,
	UnmatchedPop,
	UnmatchedPolygonEnd,
	UnclosedPolygon,
	Syntax,
	CommandUsedAsName,
	ReservedName,
	UnknownName,
	DuplicateName,
	ArgumentCount,
	PoseParameter,
	MacroCycle,
	ModuleInDrawRule,
	UnknownAxiom,
	SegmentReplacedBySeveral,
	UnreachableRule,
	NotConstant,
	SizeAndStep,
	NonFiniteValue,
	NotConvertible,
	ShapeParameter,
};

/** A grammar diagnostic. Parse diagnostics carry a 1-based line and column; turtle diagnostics a production position instead. */
struct FCambrianaDiagnostic
{
	ECambrianaDiagnosticSeverity Severity = ECambrianaDiagnosticSeverity::Warning;
	ECambrianaDiagnosticCode Code = ECambrianaDiagnosticCode::Unknown;
	uint64 Line = 0;
	uint64 Column = 0;
	TOptional<uint64> ProductionPosition;

	CAMBRIANA_API FString Describe() const;
	/** Describe() without the severity: "line 3, column 3: syntax error" or "production position 1: unmatched ']'". */
	CAMBRIANA_API FString DescribePositionAndProblem() const;
};

/** What a build reported besides its mesh. */
struct FCambrianaBuildReport
{
	TArray<FCambrianaDiagnostic> Diagnostics;
	bool bCoreUnavailable = false;
	bool bHasErrors = false;
	bool bProductionBudgetReached = false;
	bool bBoneBudgetReached = false;
	bool bWorkBudgetReached = false;
	bool bVertexBudgetReached = false;
	bool bCancelled = false;
	uint64 ProductionLength = 0;
	uint64 GenerationsRun = 0;
	double Recursion = 0.0;
	double BasicAngle = 0.0;
	double Thickness = 0.0;
	double StepLength = 0.0;
	/** The size mode and value the build used; in Step mode the value is StepLength. */
	ECambrianaSizeMode SizeMode = ECambrianaSizeMode::Fit;
	double SizeValue = 0.0;
	/** The surfacer settings the build used. */
	int32 Sides = 0;
	ECambrianaSurface Surface = ECambrianaSurface::Tubes;
	double MinThickness = 0.0;
	int32 BlobResolution = 0;
	double BlobBlend = 0.0;
	ECambrianaPolygoniser Polygoniser = ECambrianaPolygoniser::SurfaceNets;
};

/** The settings grammar text states; each is unset when the text does not state it. */
struct FCambrianaStatedSettings
{
	TOptional<double> Recursion;
	TOptional<double> BasicAngle;
	TOptional<double> Thickness;
	/** Fit with the size, or Step with the step length. */
	TOptional<ECambrianaSizeMode> SizeMode;
	TOptional<double> SizeValue;
	TOptional<int32> Sides;
	TOptional<ECambrianaSurface> Surface;
	TOptional<double> MinThickness;
	TOptional<int32> BlobResolution;
	TOptional<double> BlobBlend;

	bool operator==(const FCambrianaStatedSettings&) const = default;
};

enum class ECambrianaBoneKind : uint8
{
	DrawnSegment,
	PolygonAttachment,
	Socket,
	OtherUndrawn,
};

/** A bone of the core's bone tree (SDD-rigging.md, Bone tree), in Unreal space. */
struct FCambrianaBone
{
	FName Name;
	/** Index of the parent bone, or INDEX_NONE for a root of the tree. */
	int32 Parent = INDEX_NONE;
	FVector3d Start = FVector3d::ZeroVector;
	FVector3d End = FVector3d::ZeroVector;
	/** The turtle frame: orthonormal, Forward along the bone, Up = Side x Forward. */
	FVector3d Side = FVector3d::ZeroVector;
	FVector3d Forward = FVector3d::ZeroVector;
	FVector3d Up = FVector3d::ZeroVector;
	double Radius = 0.0;
	ECambrianaBoneKind Kind = ECambrianaBoneKind::DrawnSegment;
	/** The tube surfacer starts a new chain at this bone (SDD-surfacing.md, Tubes: chains break after ], f, z, g). */
	bool bChainBreakBefore = false;
};

/** A skin influence: a bone of the build's bone tree and its weight. */
struct FCambrianaInfluence
{
	int32 Bone = INDEX_NONE;
	double Weight = 0.0;
};

using FCambrianaVertexInfluences = TArray<FCambrianaInfluence, TInlineAllocator<1>>;

struct FCambrianaBuildResult
{
	/** Each triangle's material ID is a slot index. */
	UE::Geometry::FDynamicMesh3 Mesh;
	/** The core material ID of each slot, ascending. */
	TArray<int64> SlotMaterialIds;
	/** The core's bone tree, in core order. */
	TArray<FCambrianaBone> Bones;
	/** Each mesh vertex's skin influences, by vertex ID, as the core gives them. */
	TArray<FCambrianaVertexInfluences> VertexInfluences;
	FCambrianaBuildReport Report;
};

namespace Cambriana
{
	/** Generates a mesh in Unreal space (left-handed, +Z up, cm) from grammar text, settings and seed. */
	CAMBRIANA_API FCambrianaBuildResult BuildMesh(const FCambrianaBuildInput& Input);

	/** The parameters Cambriana grammar text declares, in file order, with StoredValues applied; none for legacy text. */
	CAMBRIANA_API TArray<FCambrianaParameter> ReadParameters(const FString& GrammarText, TConstArrayView<FCambrianaParameterValue> StoredValues = {});

	/** The settings the grammar text states: .lsys settings statements, or the .ls header of text without errors. */
	CAMBRIANA_API FCambrianaStatedSettings ReadStatedSettings(const FString& GrammarText);

	constexpr int32 PreviewPaletteSize = 10;

	/** Index of a core material ID in the preview palette: IDs 0 to 9, repeating. */
	CAMBRIANA_API int32 PreviewPaletteIndex(int64 MaterialId);

	/** Preview colour of a core material ID: black, brown, red, orange, yellow, green, blue, violet, grey, white. */
	CAMBRIANA_API FLinearColor PreviewPaletteColor(int64 MaterialId);
}
