# Software Design Description: Surfacing and UVs

Requirements: [SRS.md](SRS.md) (FR-19, FR-21).

## Tubes

Legacy name: closed form. Default surfacer for drawn segments.

- One ring per segment end, in the segment's frame. Consecutive segments in a chain share
  rings.
- Sides: setting, default 8. First vertex at 45 degrees between side and up.
- Each new ring's vertex order is rotated for least twist against the previous ring.
- Chains break after `]`, `f`, `z`, `g`. A branch starts from its parent's last ring.
- Caps on open ends: setting.
- Radius: half of segment length x thickness, minimum the min-thickness setting.
- `sk.ls`, 8 sides: 672 vertices, 1,280 triangles.

### Junctions

- A transition ring perpendicular to each branch.
- The parent's continuing ring is welded across the fork.
- Legacy junctions available as an option.

## Blocks

One four-sided box with caps per segment; bound to its bone.

## Polygons

`{ }` polygons: triangle fan from the first vertex; bound to the attachment bone; two-sided.

## Blob skins

Blob skins and a general blob API are part of Cambriana. The blob API is in the
core and supports a variety of distance-field primitives.

- Primitives: sphere, ellipsoid, line segment (capsule), box, torus. Each has radius,
  strength and falloff.
- Combination: summed density (classic blobs), smooth union, subtraction (negative blobs),
  intersection.
- One line-segment primitive per bone; radius from the bone; strength and falloff per module.
- Hand-placed primitives join the same field. **Open**: how they are placed and stored.
- The core evaluates the field and the skin weights; the polygoniser is a replaceable stage
  between the field and the mesh, chosen per build (AR-04).
- Not based on the author's earlier blob modeller.

### Bone capsules `[Proposed — unconfirmed]`

The first blob skin uses only one line-segment primitive per drawn bone, summed density, and
no per-module strength or falloff.

- `surface blobs` selects the blob skin. Each drawn bone with radius `r > 0` contributes
  `(1 - d² / R²)³` for `d < R`, else 0, where `d` is the distance from the point to the bone's
  segment and `R = blend × r`. The field is the sum over bones. A bone of radius 0 contributes
  nothing.
- The surface is where the field equals `T = (1 - 1 / blend²)³`, so a lone bone's skin is
  the capsule of its own radius. Inside is field above `T`.
- `blend`: the blob blend setting, `blobblend`, greater than 1 and at most 16, default 2. Larger values melt
  neighbouring bones together further.
- Resolution: the blob resolution setting, `blobresolution`, a whole number 8 to 1024, default
  96: the number of voxels across the largest dimension of the bounding box of every bone's
  reach (each bone's segment grown by `R`). Voxels are cubes. The grid is that box, padded by
  one voxel on every side.
- Memory and time are proportional to the voxels within reach of a bone, not to the whole
  box, bounded by the vertex budget and cancellable.
- Fit measures the bones' capsules (each segment grown by `r`), not the polygonised skin.
- Skin weights: each vertex has one influence per bone contributing at its position, weighted
  by that bone's share of the field there; the core returns them all, summing to 1. A vertex
  where no bone contributes takes the nearest bone at weight 1.
- Anchor bone: the bone with the largest weight at a vertex, the lowest bone index on a tie.
  The vertex takes its data channels from the anchor bone at the point on its segment nearest
  the vertex (along-branch and root distance interpolated along it; generation, branch random,
  thickness and attributes from the bone), and each triangle its material ID from the anchor
  bone of its first vertex.
- `{ }` polygons are added as with tubes.
- No UVs.

### Polygonisers `[Proposed — unconfirmed]`

| Choice | Where | Method |
|---|---|---|
| Surface Nets (default) | Core | Surface nets written for Cambriana: one vertex per stretch of surface in each voxel the surface crosses (one, except where a voxel face's corners alternate inside and outside; neighbouring voxels resolve such a face the same way, core SDD-core), placed at the mean of its edge crossings, one quad per crossed voxel edge split into two triangles |
| Marching Cubes | Plugin runtime module | `UE::Geometry::FMarchingCubes` (GeometryCore) over the core's field, on the core's grid |

- Both polygonise the same field on the same grid, so switching changes only the triangulation.
- Edge crossings are found by linear interpolation of the field at the edge's two corners.
- Both give closed, manifold skins: every edge has two triangles. Vertices on a voxel edge are
  shared, not duplicated.
- For Marching Cubes the core builds everything but the skin, and the plugin hands the
  triangles back to the core, which gives their vertices weights, channels and material IDs by
  the same rules as Surface Nets.
- `[Proposed — unconfirmed]` The plugin's Marching Cubes visits, as Surface Nets does, only
  voxels within reach of a bone: bricks of 8³ voxels whose centre is within the bone's reach
  plus half the brick's diagonal and one voxel of its segment, each bone's reach `blend × r`
  with `blend` recovered from the grid's threshold. It subclasses `FMarchingCubes` to visit
  those bricks in parallel, since `Generate` visits every voxel of the box and
  `GenerateContinuation` only voxels joined to a seed by the surface. Its triangles are
  reversed (`bReverseOrientation`) to Unreal's front faces, and its vertices are ordered by
  position and its triangles by vertex, so the same input gives the same mesh.

## UVs

| Mode | U | V |
|---|---|---|
| Constant density | Around the ring, repeats setting | Accumulated chain length / tile length |
| Proportional | Around the ring | Accumulated length / circumference |
| Per segment | Around the ring | 0 to 1 per segment, or per N segments |

- One duplicated vertex column per ring for the seam, aligned to the turtle's up vector.
- At a fork, V restarts or continues from the parent: setting.
- Polygons: fitted to 0 to 1 in their own plane.
- Blob skins: no UVs.
- Growth by bone scale stretches UVs.

## Data channels

| Channel | Value |
|---|---|
| Along-branch | 0 at chain base, 1 at chain tip |
| Root distance | Path length from the root |
| Generation | Creating generation of the vertex's bone |
| Branch random | Per-chain random in [0, 1) from the seed |
| Thickness | Segment thickness |
| Attributes | User values from `attr(name, value)` |

Mapping:

| Slot | Contents |
|---|---|
| UV0 | Surface UVs |
| UV1 | U: along-branch; V: generation / maximum generation |
| UV2 | U: root distance (cm); V: branch random |
| Vertex colour R | Thickness / maximum thickness |
| Vertex colour G, B, A | First three user attributes |

- `[Proposed — unconfirmed]` Vertex colour G, B and A hold the values of the first three
  attribute names in first-use order, unscaled; a vertex without an attribute, and every
  vertex when the grammar sets fewer, has 0 there. Later attributes are in no slot.
- `[Proposed — unconfirmed]` A baked static mesh stores the vertex colour as 8 bits per
  channel (the engine's static mesh format): a material's Vertex Color reads each value
  clamped to [0, 1], to the nearest 1/255. The values are converted sRGB to linear before the
  static mesh build, which encodes them back, as mesh paint does
  (`FDynamicMeshToMeshDescription::ApplyVertexColorTransform`), so the material reads the
  values and not their sRGB encoding.
- `[Proposed — unconfirmed]` A baked static mesh stores its UVs at full precision
  (`bUseFullPrecisionUVs`), as Datasmith's static mesh import
  (`DatasmithStaticMeshImporter.cpp`) and the groom deformer builder
  (`GroomDeformerBuilder.cpp`) do; half precision holds a root distance of 200 cm only to
  0.125 cm.

## Materials

- Material ID per triangle from `c`; one material slot per ID on baked meshes.
- Preview palette, IDs 0 to 9 repeating: black, brown, red, orange, yellow, green, blue,
  violet, grey, white.
