# Acceptance Test Specification: Plugin

Requirements: [SRS.md](SRS.md). Core tests: CambrianaCore repo, `notes/dev/ATS-core.md`.

## Build

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-01 | Given a clone of this repo without access to CambrianaCore, when the base project ([SDD-architecture.md](SDD-architecture.md)) is built with Unreal 5.8 and Visual Studio 2022, then it links the delivered core import library with no warnings and the core dynamic library is staged next to the plugin's editor binaries. | C-02, NFR-01 |
| ATS-02 | Given Unreal's plugin packaging tool, when run for 5.8, then the plugin packages without errors or warnings. | NFR-07 |
| ATS-03 | Given Fab's technical requirements, then the plugin meets each one. | NFR-07 |
| ATS-04 | Given each supported platform (Win64, Linux, Android), when the base project is packaged for it, then it builds and runs `sk.ls` posing. | NFR-02 |
| ATS-05 | Given the plugin descriptor and module build files, then no dependency is an experimental engine plugin. | C-07 |

## Grammar assets

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-10 | Given the Content Browser, when a Cambriana grammar is created, then it opens in the grammar editor with the default grammar and a generated seed. | FR-02, FR-08 |
| ATS-11 | Given two newly created grammar assets, then their seeds differ. | FR-08 |
| ATS-12 | Given a `.ls` file, when dropped into the Content Browser or imported, then a grammar asset in the Cambriana grammar format is created and builds the same bone tree as the legacy file. | FR-03 |
| ATS-13 | Given an imported grammar, when its source file changes on disk, then reimport updates the asset. | FR-04 |
| ATS-14 | Given a grammar asset, when exported, then the written text parses to an equal grammar. | FR-04 |
| ATS-15 | Given a grammar asset with edited text, parameters, seed, size, surfacer, UV and bake settings and baked outputs, when saved and the editor restarted, then every value is restored. | FR-01 |

## Grammar editor

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-20 | Given a grammar asset, when opened, then the editor shows rules, viewport, details and outputs. | FR-05, FR-06, FR-07 |
| ATS-21 | Given a rules edit, then the preview updates and errors and warnings appear at the reported lines. | FR-05, FR-06 |
| ATS-22 | Given a parameter change in Details, then the preview updates. | FR-07 |
| ATS-23 | Given the new-seed button or a typed seed, then the stored seed changes and the preview rebuilds. | FR-08 |
| ATS-24 | Given an imported grammar asset open in the grammar editor, then its Details shows Import Settings > Source File with the imported file's path; when Source File is cleared there, then the asset's own source file is unchanged until Save, and after Save it is cleared. | FR-04, FR-07 |
| ATS-25 | Given blob primitives placed in the viewport, then they combine with grown parts into one skinned preview mesh. | FR-21 |
| ATS-26 | Given a grammar asset of `sk.lsys` with Surface set to Blobs, when a live actor is placed from it with Polygoniser Surface Nets and then Marching Cubes, then each shows one closed blob skin (every edge in two triangles), every vertex within one voxel of the surface of the bones' summed field, and switching the polygoniser in the asset's or the actor's Details rebuilds the actor. `[Proposed — unconfirmed]` | FR-21, AR-04 |
| ATS-27 | Given a lone bone with the blob surfacer, when polygonised by Marching Cubes in the plugin, then every vertex lies within one voxel of the capsule of the bone's radius, and its skin weights sum to 1. `[Proposed — unconfirmed]` | FR-21 |
| ATS-28 | Given a blob skin grammar, when baked to a skeletal mesh, then vertices are bound to several bones (the strongest kept and renormalised: 12, then the skeletal mesh build's limit, 8 unless the project uses unlimited bone influences `[Proposed — unconfirmed]`), and the baked mesh placed at bind pose matches the live actor's within 0.001 cm. `[Proposed — unconfirmed]` | FR-20, FR-21 |
| ATS-29 | Given a grammar asset or live actor saved with closed form on or off, when loaded, then Surface is Tubes or Blocks and it builds the same mesh. `[Proposed — unconfirmed]` | FR-21 |

## Live actor

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-30 | Given a grammar asset dragged into a level, then a live actor referencing it is placed. | FR-10 |
| ATS-31 | Given a change to a grammar asset, then every live actor referencing it rebuilds. | FR-10 |
| ATS-32 | Given a live actor with inline `sk.ls` text, when Basic Angle changes, then the rebuild completes within one editor frame (1/60 s, 16.7 ms `[Proposed — unconfirmed]`). | FR-11, NFR-03 |
| ATS-33 | Given a live actor with `TREE11.LS` at recursion 12, when any property changes, then the rebuild completes in under 1 s. | NFR-03 |
| ATS-34 | Given a live actor, then its vertex positions and triangle winding equal the core's output. | C-04 |
| ATS-35 | Given two newly placed live actors without a grammar asset, then each has a generated seed and the seeds differ. | FR-08 |

## Bake

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-40 | Given `sk.ls`, when Bake to Skeletal Mesh runs, then a skeletal mesh with 80 bones plus any root, 4 material slots, a skeleton and a physics asset are created, and no static mesh. | FR-12, FR-20 |
| ATS-41 | Given a grammar asset, when Bake to Static Mesh runs on it, then a static mesh is created, and no skeletal mesh, skeleton or physics asset. | FR-12 |
| ATS-42 | Given the baked mesh at bind pose in a level, then its vertices match the live actor's within 0.001 cm. | FR-12 |
| ATS-43 | Given a mesh baked from a grammar and placed in a level, when a shape parameter's value is changed on the grammar and Reimport runs on the baked mesh, then the same asset is rebuilt from the grammar's current state, unsaved changes included, keeps its skeleton, and the placed instance shows the change. | FR-13 |
| ATS-44 | Given two meshes baked from one grammar, one of them detached, when the grammar is changed and saved and Reimport runs on the linked mesh, then the detached mesh is unchanged, its Reimport is disabled, and is not listed in the grammar's outputs. | FR-13 |
| ATS-45 | Given a baked mesh, then the data channels are present in the vertex slots specified in SDD-surfacing.md. | FR-19 |
| ATS-46 | Given a static mesh baked from a grammar, then its vertices match the live actor's built from that grammar within 0.001 cm. | FR-12 |
| ATS-47 | Given a live actor with overridden settings, when Bake to Static Mesh runs from its Details panel, then a static mesh is written whose vertices match that actor's within 0.001 cm; when Bake to Skeletal Mesh runs, then a skeletal mesh, skeleton and physics asset are written, the skeletal mesh's bind-pose vertices match that actor's within 0.001 cm, and the skeleton has one bone per bone of the actor's build plus `Root`. | FR-12 |
| ATS-48 | Given a grammar editor with unsaved edits, when either Bake choice runs from the editor, then nothing asks to save, the baked mesh matches the editor's edits, and the asset and the editor's unsaved edits are unchanged. | FR-12 |
| ATS-49 | Given a skeletal mesh baked from a grammar whose skeleton is shared with another skeletal mesh, when the grammar gains bones and Reimport runs on the baked mesh, then the shared skeleton keeps every bone it had and gains the new ones, the other mesh still renders on it, and no question is asked; when the grammar's bones no longer merge into the skeleton and the question is answered No, then the mesh, the skeleton and the physics asset are unchanged; and a physics asset not named `PHYS_<grammar name>` is never rebuilt. | FR-13 |

## Physics

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-80 | Given `sk.ls`, when baked, then the physics asset has 80 bodies, one capsule each, and 76 constraints, each joining a bone's body to its parent bone's body; the bodies on the 4 children of `Root` have none. | FR-20 |
| ATS-81 | Given a straight run of bones baked with Physics Stiffness 0, laid level with its first body kinematic, when simulated under gravity, then the run bends down at its joints: its last body drops more than one bone length and the run stays joined. | FR-20 |
| ATS-82 | Given the same run baked with a very high Physics Stiffness and placed with the component's position solver iterations at 32, when simulated the same way, then its last body stays within 1 cm of its bind pose. | FR-20 |

## Pose and growth

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-50 | Given baked `sk.ls`, when Basic Angle is set to any value in [5, 40] degrees, then every bone's world transform matches the core redrawn at that angle within 1e-4 cm. | FR-14 |
| ATS-51 | Given a pose parameter on a placed instance, then it is editable in Details, keyframeable in Sequencer and settable from Blueprint and C++. | FR-14 |
| ATS-52 | Given two placed instances of one baked mesh, when one instance's pose value changes, then the other is unaffected. | FR-15 |
| ATS-53 | Given `sk.ls` baked at 20 generations, when the growth parameter is animated from 0 to 20, then at each key the bones match the core drawn at that recursion. | FR-16 |
| ATS-54 | Given `BranchedAlga.ls`, when baked for growth, then the editor warns that full growth cannot be animated on one skeleton. | FR-16 |
| ATS-55 | Given a grammar using `~`, when growth is scrubbed, then no bone jumps between adjacent keys. | FR-16 |

## Rig controls

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-56 | Given a four-legged grammar with `ik(foot)` and `pole(knee)` in its leg rule, when baked and run with the shared Control Rig, then four foot goals and four knee poles exist, named by module path; moving one goal moves only its leg, and the foot bone reaches a goal within reach within 0.01 cm. | FR-28 |
| ATS-57 | Given the same definition generated at run time in a packaged game on each supported platform, then the same controls exist and behave as in ATS-56. | FR-28 |
| ATS-58 | Given a baked mesh with rig hints, when the standalone Control Rig action runs, then a Control Rig asset with the same controls is written; editing it leaves the shared rig unchanged. | FR-28 |
| ATS-59 | Given a mesh with rig hints and non-default pose values, then the controls act on the posed skeleton. | FR-28 |

## Run-time generation

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-70 | Given a packaged game on each supported platform, when a creature definition is generated at run time, then a rigged, skinned mesh appears, built off the game thread, and matches the editor bake of the same definition within 0.001 cm. | FR-18 |
| ATS-71 | Given a run-time generated creature, when its definition is serialised and regenerated on each supported platform, then every result is identical. | FR-25 |
| ATS-72 | Given a run-time generated mesh, then pose parameters, growth and Animation Blueprints behave as on a baked mesh. | FR-26 |
| ATS-73 | Given a generation in progress, when the requesting actor is destroyed, then generation is cancelled and its memory released. | NFR-05 |

## Integrations and scripting

| ID | Given / when / then | Verifies |
|---|---|---|
| ATS-60 | Given the PCG node with a baked grammar, then scattered instances use varied seeds and per-instance pose values. | FR-17 |
| ATS-61 | Given an Editor Utility Blueprint and a Python script, then each can create, import, bake and regenerate. | FR-22 |
| ATS-62 | Given the plugin's description and About text, then each contains the Lparser credit. | FR-23 |
