# CLAUDE.md — UE_Cambriana

## Project

Cambriana is an Unreal Engine 5.8 plugin that generates rigged skeletal meshes from
L-system grammars. It reads the legacy Lparser `.ls` dialect and a new grammar format. All
grammar, turtle and geometry logic is in CambrianaCore, a private sibling repo
(`../CambrianaCore`), delivered here as headers and prebuilt dynamic libraries.
`UE_Cambriana.code-workspace` (local, gitignored) opens both repos.

Specs: [notes/dev/README.md](notes/dev/README.md) (requirements in `SRS.md`, design in
`SDD-*.md`, formats in `FMT-*.md`, acceptance tests in `ATS.md`, open issues in `TBD.md`).
Core specs are in CambrianaCore `notes/dev/`.

Spec conventions:

- Mark status only as `[Proposed — unconfirmed]` or **Open**; text without a marking is decided.
- State decisions without rationale; no history; programmer-relevant content only.
- Refer to the project owner as "the author"; do not use their name.
- Do not define release boundaries; scope is the author's call.
- Deferred requirements are listed as anticipated requirements with design obligations.

## Build and Test

Unreal 5.8 is installed at `D:\bin\Epic Games\UE_5.8`. The plugin is built inside the
content-only base project `Cambriana_Base` (see `notes/dev/SDD-architecture.md`, Base
project), created once with:

```
powershell -File scripts/New-BaseProject.ps1     # optional -ProjectDir <path>
```

It writes `D:\3\ue\5.8\dev\Cambriana_Base\Cambriana_Base.uproject` and junctions this repo in as
`Plugins\Cambriana`. Build the editor modules (ATS-01):

```
"D:\bin\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" UnrealEditor Win64 Development -Project=D:\3\ue\5.8\dev\Cambriana_Base\Cambriana_Base.uproject -WaitMutex -NoHotReload
```

Binaries go to this repo's `Binaries/Win64/` (gitignored), with `CambrianaCore.dll` staged
beside them.

Run the plugin's automation tests (all named `Cambriana.*`) headless:

```
"D:\bin\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" D:\3\ue\5.8\dev\Cambriana_Base\Cambriana_Base.uproject -ExecCmds="Automation RunTests Cambriana" -TestExit="Automation Test Queue Empty" -unattended -nopause -nullrhi -nosplash -nosound -stdout -FullStdOutLogOutput
```

UE 5.8 needs the Visual C++ runtime 14.50.35719 or later
(`Engine\Extras\Redist\en-us\vc_redist.x64.exe`); with an older runtime the Fab and Bridge
engine plugins fail to load and an unattended editor exits before running tests.

Check that no dependency is an experimental engine plugin (ATS-05; exports the editor target
through `Build.bat -Mode=JsonExport`, so the editor must be closed), and run that check's
fixture tests:

```
powershell -NoProfile -File scripts/Test-NoExperimentalDependencies.ps1
powershell -NoProfile -File scripts/tests/Test-NoExperimentalDependencies.Tests.ps1
```

Layout `[Proposed — unconfirmed]`:

| Path | Contents |
|---|---|
| `Cambriana.uplugin` | Plugin descriptor; modules allowed on Win64 only until other platforms' core libraries are delivered |
| `Source/Cambriana/` | Runtime module |
| `Source/Cambriana/Public/CambrianaBuild.h` | Generation seam `Cambriana::BuildMesh` (grammar text + settings + seed + stored parameter values to mesh, material slot IDs, the core's bone tree, each mesh vertex's skin influences and a build report with diagnostics and budget flags), `Cambriana::ReadParameters` (the `.lsys` text's parameters: name, tier, text value, value used), the settings grammar text states (`Cambriana::ReadStatedSettings`: `.lsys` settings statements, or the `.ls` header of text without errors) and the preview palette; implemented in `Private/CambrianaBuild.cpp`, the only file that calls the core's build API, over `Private/CambrianaCoreGrammar.h` (`Cambriana::FCoreGrammar`, the owned core grammar model also used by `CambrianaGrammarConversion.cpp`). The mesh carries the data channels in UV1, UV2 and the vertex colour, the first three user attributes in its G, B and A. Empty grammar text builds nothing without calling the core; a grammar with errors builds an empty mesh `[Proposed — unconfirmed]` |
| `Source/Cambriana/Private/CambrianaMarchingCubes.h` | `Cambriana::PolygoniseByMarchingCubes`: the Marching Cubes polygoniser, `UE::Geometry::FMarchingCubes` subclassed to visit only bricks of 8³ voxels within reach of a bone's capsule, in parallel, over a field function on a grid; vertices shared per voxel edge, put in a deterministic order (by position, triangles by vertex), orientation reversed to Unreal's front faces; calls nothing in the core: `CambrianaBuild.cpp` builds with `CAMBRIANA_POLYGONISER_EXTERNAL` when the settings' `Polygoniser` is Marching Cubes, reads the result's blob field and grid, derives each bone's reach from the grid's threshold, and hands the triangles back through `cambriana_result_set_blob_skin` before reading the report and mesh `[Proposed — unconfirmed]` |
| `Source/Cambriana/Private/CambrianaBuildInternal.h` | Seam internals exposed to tests: core-availability gate (logs once), result-flag mapping, report logging to `LogCambriana` `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaGrammar.h` | Interim grammar asset (grammar text, `.lsys` or legacy `.ls`, seed, stored parameter values by case-sensitive name, size and surfacer settings (surface `ECambrianaSurface` Tubes, Blocks or Blobs, sides, min thickness, blob resolution, blob blend, polygoniser `ECambrianaPolygoniser` Surface Nets or Marching Cubes, never stated by grammar text; `GetSurfaceUsed` gives its own build's surface, the text's or its own, caching the text's stated settings; an asset saved with the old `bClosedForm` loads it into a deprecated property that `PostLoad` converts to Blocks when off (`Private/CambrianaClosedForm.h`), as `UStaticMeshComponent::PostLoad` converts `bDisallowMeshPaintPerInstance_DEPRECATED` `[Proposed — unconfirmed]`), bake settings `FCambrianaBakeSettings` with the physics asset's overall stiffness `PhysicsStiffness`); its factories start the settings from the text; broadcasts `OnGrammarChanged` after edits `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaLiveActor.h` | Live actor; rebuilds in `OnConstruction` only when its build input differs from the last build (so moves do not rebuild), and whenever its grammar asset changes; its Surface and its override `bOverrideSurface` load an actor saved with `bClosedForm` and `bOverrideClosedForm` through deprecated properties converted in `PostLoad` `[Proposed — unconfirmed]`; placement from an asset starts its overridable settings from `GetStartingSettings` (the text, the asset or the default), and each setting's Details reset goes to that starting value (`IsAtStartingValue`, `ResetToStartingValue`; the text's stated settings are cached, keyed by the exact text); `MakeBuildInputFor` gives a grammar asset's own build input (every override off, the asset's seed); `UsesOwnValue` tells whether the build uses the actor's own value of a setting (its override on, or nothing ahead of the actor gives it; blob resolution, blob blend and polygoniser only while `GetSurfaceUsed`, the build's surface, is Blobs; the polygoniser's starting value is the asset's, else Surface Nets) `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaPreviewMaterials.h` | Preview palette materials on a dynamic mesh component, shared by the live actor and the grammar editor preview `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaSkeletalMesh.h` | Skeletal mesh construction from a build result (its bones and per-vertex influences): `Cambriana::MakeReferenceSkeleton` (synthetic `Root` at bone 0, core bone `i` at `i + 1`, bind pose at each bone's start with X along it and Z up), `Cambriana::MakeBoneWeights` (the engine's 12-influence limit, strongest kept and renormalised; none binds to `Root`), and editor-only `Cambriana::SetSkeletalMeshFromBuild` (one LOD with the static mesh's slots, skinned, its skeleton's bone tree recreated from it, or with `ECambrianaSkeletonUpdate::MergeBones` its bones merged into the skeleton through `USkeleton::MergeAllBonesToBoneTree`, the reference skeleton made against that skeleton, removing any LODs after LOD 0 of a mesh rebuilt in place); a vertex whose influences are all below the weight threshold keeps its strongest `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaPhysicsBodies.h` | Physics bodies from a build result: `Cambriana::MakePhysicsBodies` (one body per drawn bone, a capsule along it with its radius and length, the nearest body above it, the bone's bending stiffness radius⁴ / length); written into `PHYS_<name>` by the editor's `CambrianaPhysicsAsset` (`Cambriana::Editor::SetPhysicsAssetFromBuild`, through `FPhysicsAssetUtils::CreateNewBody` and `CreateNewConstraint`, each constraint with a SLERP force-mode angular drive to the bind pose, stiffness `PhysicsStiffness` times the body's bending stiffness, damping 1/50 of it; each body's iteration-count override on, so the placed component's Position Solver Iteration Count applies; placed components using it get their physics state recreated through `RefreshPhysicsAssetChange`) `[Proposed — unconfirmed]` |
| `Source/Cambriana/Private/CambrianaMaterialSlots.h` | Material slots and polygon group slot names shared by the static and skeletal mesh paths `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaStaticMesh.h` | Static mesh construction shared by bake and, later, run-time generation: `Cambriana::SetStaticMeshFromBuild` makes a static mesh one LOD of a build result with one material slot per material ID, named by `Cambriana::MaterialSlotName` (`Material_<ID>`), keeping the material of a same-named slot and giving new slots the engine's default surface material, keeping sliver triangles (degenerate removal off), storing UVs at full precision and vertex colours so a material reads the data channel values (SDD-surfacing.md, Data channels) `[Proposed — unconfirmed]` |
| `Source/Cambriana/Public/CambrianaSeed.h` | Seed generation from the OS random source `[Proposed — unconfirmed]` |
| `Source/CambrianaEditor/` | Editor module |
| `Source/CambrianaEditor/Private/` | Grammar factory (new assets hold the default grammar as `.lsys` text) and asset definition, `CambrianaBake` (Bake to Static Mesh and Bake to Skeletal Mesh, in that order, on the grammar asset's right-click menu in `GetAssetActions`, `Cambriana::Editor::BakeGrammar(Grammar, ECambrianaBakeChoice, AskToOverwrite)`: bakes the grammar as it is in memory, saved or not, without saving it, builds through `Cambriana::BuildMesh`, `SetSkeletalMeshFromBuild` and `SetStaticMeshFromBuild`, and for the choice `StaticMesh` writes and saves `SM_<name>` only, for `SkeletalMesh` `SKEL_<name>`, `SK_<name>` and `PHYS_<name>` only, in a folder named after the grammar beside it, asks once before rebuilding the chosen choice's existing outputs in place, and writes nothing for a grammar with errors or no triangles, asks the engine's "Do you want to replace the existing asset?" (`AssetTools.cpp`, `ImportObjectAlreadyExists_DifferentClass`, under its `AssetTools` namespace) for an asset of another class or a redirector at an output's name, never following a redirector, deleting it on Yes through `ObjectTools::DeleteObjects` without a further confirmation, logging an error and writing nothing when it cannot be deleted, and writing nothing on No (all asked, then deleted, before anything is written), linking the baked `SM_<name>` or `SK_<name>` to the grammar in its import data; `BakeResultMessage` gives the notification text, `baked but not saved` for a save that fails; `AddBakeChoiceEntry` adds either choice's entry with its one label and tooltip, for the right-click menu and the grammar editor's Bake menu; tests answer the overwrite question through its `AskToOverwrite` argument and the replace question through its `AskToReplace` argument, which `BakeGrammarState` and `BakeLiveActor` also take; `Cambriana::Editor::RebakeMesh` rebuilds a baked static or skeletal mesh at its own path through the same path without asking, leaving the rebuilt assets unsaved as the engine's FBX reimport does, a skeletal mesh with the skeleton and physics asset it uses; `Cambriana::Editor::BakeLiveActor(Actor, ECambrianaBakeChoice, AskToOverwrite)` bakes a live actor's own build input through the same path to where the engine's save-asset dialog, restricted to the choice's mesh class, says, defaulting to `SM_` or `SK_` plus `<grammar>_<actor label>` in the grammar's bake folder or `/Game/SM_<actor label>` or `/Game/SK_<actor label>` for inline text, the skeletal choice's `SKEL_` and `PHYS_` beside the chosen mesh named from it, its `AskToOverwrite` asked before an existing one of them is rebuilt in place, its physics asset with the actor's grammar asset's `PhysicsStiffness` or the default, replacing a grammar link on a mesh it writes over with plain import data with no source, the dialog owning the chosen mesh's overwrite warning; tests answer it through `SetBakeLocationPrompt`) `[Proposed — unconfirmed]`, `CambrianaAssetImportData` (`UCambrianaAssetImportData : UAssetImportData`, a baked mesh's soft reference to its grammar, its source file the grammar's package file, resolved through redirectors; `Link` sets or, without a grammar, clears it for Bake and Detach; `MayLinkToGrammar` tells from a mesh's asset registry record, without loading it, whether it may be linked: its source file tag is a package file holding a grammar or a redirector to one, or its package references a grammar's; `FindMeshesLinkedTo` lists a grammar's outputs from the asset registry, by source file through `FAssetSourceFilenameCache` and by package referencers, loading only candidates `MayLinkToGrammar` passes, each confirmed by its loaded link), `CambrianaReimportFactory` (`UFactory` and `FReimportHandler` at `DefaultImportPriority + 20`, claiming only meshes whose link resolves, Reimport through `RebakeMesh`, which for a skeletal mesh merges the grammar's bones into the skeleton it uses (`ECambrianaSkeletonUpdate::MergeBones`), asks the FBX import's failed-merge question through its `AskToRecreateSkeleton` argument before anything is rebuilt when they cannot merge (Yes recreates the bone tree, No and Cancel rebuild nothing), and rebuilds the physics asset only when it is the grammar's own `PHYS_<name>`, Reimport With New File accepting only a grammar's package file) and `CambrianaDetach` (Detach from Grammar, a dynamic entry in the static and skeletal mesh menus' `GetAssetActions` offered when a selected mesh's registry record passes `MayLinkToGrammar`, loading the selection only when it runs, `Cambriana::Editor::DetachFromGrammar` clearing every selected link in one transaction and marking each package dirty) `[Proposed — unconfirmed]`, live actor factory (drag and drop), `CambrianaConversionLog` (legacy conversion diagnostics logged for import, reimport and export), seed field with new-seed button, live actor Details customization `CambrianaLiveActorCustomization` (seed field; each overridable setting's reset arrow shown while it differs from its starting value and resetting it in one undoable edit; the size and surfacer overrides drawn inline, each value greyed while the build does not use it; a row at the end of the Cambriana category with Bake to Static Mesh and Bake to Skeletal Mesh buttons, in that order) `[Proposed — unconfirmed]`; grammar asset details customization `CambrianaGrammarCustomization` (seed row; blob resolution, blob blend and polygoniser greyed unless the asset's `GetSurfaceUsed` is Blobs; `.lsys` parameters in one category per tier, set and reset as undoable changes; Import Settings with the import data's rows and no class picker, as the Static Mesh Editor's Details) `[Proposed — unconfirmed]`; grammar editor toolkit `CambrianaGrammarEditorToolkit`, editing a transient working copy (`CambrianaGrammarWorkingCopy`: duplicate, compare and copy every grammar property, the import data by its source file record into each grammar's own import data object, each path recorded for that grammar's package) that Save copies into the asset and saves, restoring the asset when the save does not complete, and Save As writes to a new asset only, never over an existing one, with `*` on the tab while edits are unsaved and a prompt on close: save, discard or cancel when its tab closes; save or discard, asking again after a save that does not complete, on the asset editor subsystem's closes, which cannot be stopped (`SetUnsavedEditsPrompt`, given the buttons offered, and `SetSaveAsPrompt` answer the dialogs in tests) (Rules tab: the working copy's text above a message log listing of the preview build's errors and warnings, each with its line and column or production position; text applied to the working copy as one undoable edit once typing pauses for `RulesApplyDelaySeconds`, on focus loss, before a save, on close and before the editor's own Undo and Redo, with `\n` line breaks; Viewport tab showing `CambrianaGrammarPreview`, the working copy's transient preview built as a live actor referencing it with every override off and its seed would build it, with the scene floor at the mesh's lowest point after each rebuild, in `SCambrianaGrammarViewport`, which redraws on each rebuild and frames the mesh on open and on F; Details tab showing the working copy without the grammar text, its import data under Import Settings with the engine's Source File rows, a change there a working-copy edit like any other (the toolkit watches the working copy's and the asset's import data through `FCoreUObjectDelegates::OnObjectModified`, since those rows send no grammar change event; as in the Static Mesh Editor the change is not undoable); empty Outputs tab; a toolbar `Bake` combo, `AddGrammarEditorBakeMenu`, with Bake to Static Mesh and Bake to Skeletal Mesh entries running `FCambrianaGrammarEditorToolkit::Bake`, which applies a pending Rules edit and bakes the working copy through `BakeGrammarState(Asset, State, ...)` to the asset's outputs, linked to the asset, asking nothing and leaving the asset and the unsaved edits as they were) `[Proposed — unconfirmed]` |
| `Source/*/Private/Tests/` | Automation tests, named `Cambriana.*`; editor bake tests share `CambrianaBakeTestFixture.h` and compare a baked static mesh's rendered LOD 0 with a live actor's mesh through `CambrianaMeshComparison.h`; `Source/CambrianaEditor/Private/Tests/Fixtures/` holds `ClosedFormGrammars.uasset` and `ClosedFormActors.umap`, packages saved before the Surface dropdown, marked binary in `.gitattributes`, which `CambrianaClosedFormLoadTests.cpp` copies under `/Game/CambrianaFixtures/` and loads (ATS-29) `[Proposed — unconfirmed]` |
| `Source/Cambriana/Private/Tests/Fixtures/` | Byte-exact legacy `.ls` fixtures (`sk.ls`, `TREE11.LS`), kept out of line-ending conversion by `.gitattributes` `[Proposed — unconfirmed]` |
| `Source/ThirdParty/CambrianaCore/` | External module: delivered core headers, libraries and stamps; written by CambrianaCore `scripts/deliver.cmake`, never edited by hand except `CambrianaCore.Build.cs` |
| `docs/grammar-guide.md`, `docs/grammar-spec.md` | `.lsys` guide for grammar authors and formal specification; update with the format |
| `docs/unreal/` | Unreal user guide for plugin users and technical artists: `getting-started.md`, `grammar-assets.md` (create, import, reimport, export, settings, parameters), `grammar-editor.md`, `live-actor.md`, `baking.md` (outputs, naming, rebake, Reimport, skeleton, physics asset, static mesh, live actor Bake), `data-channels.md`; listed in `docs/.vitepress/config.mts`; update with user-facing editor behaviour `[Proposed — unconfirmed]` |
| `scripts/New-BaseProject.ps1` | Creates the base project |
| `scripts/Test-NoExperimentalDependencies.ps1` | ATS-05 check; fixture tests in `scripts/tests/` |

CI is not set up yet; self-hosted runners for this repo are pending.

## Keeping This File Current

This file is the primary context for any agent working in this repo — keep it accurate
as the project evolves. When you learn what the project is, add a brief description at
the top. As key files, build commands, and architectural decisions emerge, record them
here so future sessions start with full context rather than re-deriving it.

Update this file in the same commit as the work it documents.

## Working Conventions

- Never commit or push directly to `main`. Always branch first, then PR.
- Before pushing to, or building new commits on, a previously-used branch, run `git
  fetch --prune` and confirm its remote ref still exists — a merged PR's branch may
  already be gone. At the start of any session resuming an existing branch, `git fetch
  origin && git rebase origin/main` before touching files — branches drift silently
  between sessions.
- Branch names must describe the work (e.g. `fix/login-timeout`, `feat/export-csv`).
  No random characters, UUIDs, or generated suffixes to ensure uniqueness — if a name
  is already taken, pick a more specific descriptive name instead.
- If a branch name is pre-assigned by tooling (a hosted agent session, a CI runner)
  rather than chosen by you, verify it against this convention before the first push.
  Rename locally (`git branch -m <name>`) if it doesn't match — being handed a name
  isn't an exemption from the rule.
- One concern per branch and PR. If work naturally splits into independent problems,
  split the branches too — resist bundling unrelated changes into one PR.
- Conventional commits: `feat:` / `fix:` / `docs:` / `chore:` / `refactor:` / `test:`.
  Breaking: `feat!:`.
- `feat:` is for genuinely new user-facing capabilities only. Bug fixes and corrections
  use `fix:`, even when they close a tracked issue.
- Unit tests must be written alongside all new code. All bug fixes require red/green
  tests — a failing test that reproduces the bug, then the fix that makes it pass.
- CI, lint, and formatting must all pass before committing or opening a PR. Discover
  the project's commands from the CI config, `package.json`, `Makefile`, or equivalent
  — do not assume they match another project's toolchain.
- Prefer narrow, localised changes. Favour modularity that contains the blast radius
  of future edits — a fix or feature should not require touching unrelated parts of
  the codebase. If it does, that's a design signal worth surfacing.
- Refactoring is a first-class activity, not something to defer. Improve structure as
  you go rather than accumulating technical debt for a later pass.
- When working in unfamiliar domain territory, prefer primary sources — official docs,
  specs, RFCs — over general knowledge. Flag domain uncertainty explicitly rather than
  proceeding on an assumption.
- Default to writing no comments. Add one only when the *why* is non-obvious — a
  hidden constraint, a subtle invariant, a workaround for a specific bug. If code is
  hard to understand, the fix is clearer naming and structure, not a comment explaining
  what it does.

## Change as Experiment

Work proceeds in small, verifiable, safe, directed steps — not a plan executed end to
end. Each step is small enough to evaluate on its own: land it, check whether it moved
things in the right direction, then decide the next step from what was just learned
rather than from what was originally guessed. Treat every change as an experiment with
a check at the end, not a commitment to a predetermined path.

This project runs in a constrained environment on purpose — the impulse to run ahead,
anticipate the next three steps, or solve adjacent problems while already in the code
is explicitly suppressed. Staying inside the current step is a discipline, not a
limitation to work around.

## Testing Strategy

Tests are the fastest mechanical check that generated code matches intent — treat them
as load-bearing, not optional scaffolding. Two tiers matter most here:

- **Unit tests**, written alongside the code (see Working Conventions above) — TDD
  where practical: the test exists before the implementation it verifies.
- **Acceptance tests**, written in behavior terms (given/when/then or equivalent) —
  describing what the system does from the outside, not how. These are the actual spec
  for a feature or fix; if a change can't be stated as an acceptance criterion, the
  requirement isn't clear enough yet to build against.

When a process mistake gets logged in `notes/dev/mistakes.md`, ask whether it's also a
missing test — a regression or acceptance test that would have caught it mechanically
next time, not just a process note relying on memory.

### Milestone gates

The gate is light and never holds up development:

1. **Code review.** One read-only reviewer agent reads the milestone's changed product code for
   defects, running while the author tests. It reports defects, not style.
2. **Findings.** The author decides which findings are fixed before the milestone's PR into
   `main` and which are filed as issues for later. No finding blocks the PR on its own. Fixes
   are red/green, the failing test committed on its own before the fix.

No mutation audit. Each step's red/green run is what shows its acceptance test can fail.

Expected values come from the specs, legacy output or hand calculation. A value recorded from
the code under test is a regression pin and is labelled as one: a passing pin is not evidence
of correctness.

## No Shortcuts

Nothing is deferred without explicit permission from the user. A known issue is still
a bug — do not mark it "won't fix", "by design", or "out of scope" unilaterally.

If a library or package cannot meet the stated requirements, the answer is to find an
alternative or do the work from first principles — not to defer the requirement or
revise it to fit the limitation. The requirements define what the project needs; the
implementation serves the requirements, not the other way around.

## Verification Discipline

Never state that something works, is fixed, or is verified unless it was checked at
that exact moment with a command whose output is the actual basis for the claim — not
memory of an earlier check, not knowledge of what the code is supposed to do, and not
a sub-agent's self-report taken at face value. The standard is identical in both
directions: the skepticism applied to a sub-agent's "done" (see Sub-Agent Workflow)
applies just as much to Claude's own claims to the user.

Before reporting a task or verification as complete:
- State the concrete, checkable success criteria before running anything — specific
  facts ("a PR exists against branch X containing files A and B"), not a general
  expectation ("it should work").
- Check every criterion with a fresh command at the time of the claim, and cite its
  actual output as the basis for what's reported.
- If a task has multiple required scenarios (e.g. two code paths, or a dev environment
  and the real deployment target), track them explicitly and don't report the whole
  task done until every one has been checked — a passing sub-step is not a finished
  task.
- Report against the criteria list: state plainly what's verified and what isn't,
  rather than describing the completed part in success language and leaving gaps
  implicit.

## Communication

Ask questions in natural language. Never use a multiple choice / structured question
tool — including Claude Code's `AskUserQuestion` tool — if clarification is needed,
just ask directly in plain text. This is a project-wide preference, not a
per-session one: some interfaces render binned/multiple-choice questions poorly,
and forcing a question into fixed options loses the nuance an open question
would surface. Standard engineering practice is to ask a real question and read
a real answer, not to pick from a menu.

## Autonomy

Make implementation decisions independently — don't ask permission for technical
choices within the stated requirements. Escalate only when something would change
scope, defer a requirement, or contradict what the user has described as the goal.

A structural choice made while implementing a functional request — naming, module
boundaries, a relationship between two pieces — is mine to propose, but must be
flagged as a proposal, not written into this file, a spec, or code comments with the
same authority as something the user actually decided.

A description of a desired change is not, by itself, authorization to execute it. If a
message separates *what* to do from *when* ("I'll tell you when"), wait for the
explicit go-ahead before acting — even on a fully-specified, low-risk change.

**IF YOU CANNOT DO EXACTLY WHAT WAS ASKED — DUE TO A TECHNICAL CONSTRAINT OR ANY OTHER
REASON — STATE THE CONSTRAINT AND STOP.** Do not silently substitute an alternative and
proceed to implement it in the same turn. Naming the blocker is not itself permission
to pick a workaround; the user decides which alternative (if any) to pursue. This
applies even when the substitute seems obviously reasonable.

**Two-strike auto-comply.** If corrected twice on the same point, treat the second
correction as an automatic stop: comply immediately, with no further justification or
re-explanation. Don't make the user repeat themselves a third time or invoke a
stop-word to get compliance — repetition itself is the signal.

**Mark proposals as proposals.** Any architectural or structural choice made while
implementing — one not a direct restatement of something the user actually decided —
gets written into a spec, `CLAUDE.md`, or other persistent doc as `[Proposed —
unconfirmed]`, not plain declarative text carrying the same authority as a real
decision. Don't unmark your own proposal; only the user confirming it (or leaving it
alone) makes it settled.

## Attribution

No attribution of any kind in commit messages, PR bodies, or issue text — no
"Generated with", "Co-Authored-By", "Created by Claude", or any AI/tool credit lines.

**Verify by reading the repo, not from memory.** Some git hosting integrations inject
a footer server-side even into a request that omitted one — treat that as expected
behavior, not a surprise. After every commit and after every PR create/update, re-read
the actual result and strip any attribution found, regardless of source:
- Run `git log` and read the actual commit messages
- Re-fetch and read the actual PR body text
- Remove any attribution found, regardless of source

A commit or PR is not finished until this read-back check has run — don't rely on what
you wrote, check what actually landed.

## GitHub Issues and PRs

Issue and PR templates live in `ScottKirvan/.github` (or your org's equivalent) and
apply to this repo automatically via GitHub's community health file fallback.

- Bug reports → `[BUG]` title prefix, `bug_report.md` sections
- Feature requests → `[FEATURE]` title prefix, `feature_request.md` sections
- General → `[GENERAL]` title prefix, `general_report.md` sections
- PRs → fill all checklist sections; no attribution anywhere in the body

Before creating any issue: check for duplicates first — `gh issue list --state open
--limit 100` where the `gh` CLI is available, or the equivalent GitHub search/list
tool (e.g. an MCP GitHub server's `search_issues`/`list_issues`) in hosted sessions
that don't have `gh`. Don't skip the check just because the literal command doesn't
apply in a given environment.
Create issues only when explicitly asked — don't preemptively file future work.
GitHub issues are not a worklog, a place for questions, or a record of system state. Questions
go to the author directly.

## Sub-Agent Workflow

When using sub-agents for implementation:

- Brief sub-agents on **what** to build, not **how** — implementation decisions belong
  to the sub-agent, which serves as an independent second opinion on the approach.
- Not every implementation choice is "how." A choice is **load-bearing** — and belongs
  in the brief as a stated constraint, not left implicit — if getting it wrong would
  foreclose a decision already made elsewhere, or if fixing it later would cascade into
  sibling components rather than staying local to the one being built. The test: would
  changing this later touch only this component, or would it touch others or
  contradict something already decided? Local and reversible → genuinely "how,"
  delegate freely. Cascading or hard to reverse → state it explicitly in the brief.
  (Architecture — how two components relate, e.g. whether one delegates to the other —
  is the case that's easiest to misclassify as "how" when it's actually load-bearing.)
- Sub-agents follow all conventions in this file except they do not create PRs.
- After a sub-agent completes, review its diff and tests before creating the PR.
  This review is a genuine code review, not a compliance check — evaluate correctness,
  requirement alignment, and test quality independently.
- Simple issues found in review may be fixed directly. Significant deviations from the
  stated requirements or complex problems go back to the sub-agent rather than being
  patched over.
- Create the PR only after review passes.

## Author's Standing Rules

These rules come from the author over many sessions. They apply on every machine and override
any per-machine agent memory that disagrees.

A new standing rule from the author goes into this section in the next commit, not only into an
agent's per-machine memory, so it holds on every machine.

### Workflow and steps

- Design is docs-driven. Ideas are explored and refined in the specs and docs. Code builds
  only small steps that are already specified, each with an acceptance test. `[Proposed —
  unconfirmed]` markings go on agent choices; text without a marking is decided.
- Work goes one bounded step at a time, never as a multi-part phase. An agreed milestone step
  list is standing authorization to proceed through it.
- Every testable step gets its own PR with exact hand-test steps. Don't wait for the author's
  test before starting the next steps.
- Each repo has a `dev` branch. Step branches target `dev`, and the session merges its own
  step PRs into `dev` once its own build and tests pass, without waiting for the author:
  rebase merge, delete the branch, then rebase any stack on top. The author builds, tests and
  merges `dev` into `main`. PRs into `main` are the author's to merge. Merges always use rebase
  merge (release-please).
- The session pushes its own and its sub-agents' work, and never hands the author a push.
  Push a step and open its PR as a draft as soon as its code builds, so the author can test
  while its tests run; the PR leaves draft when its tests pass. Before saying a PR is ready
  to test, `git fetch` and confirm the remote head equals the pushed head, and name that hash.
- Before opening any PR for sub-agent work, read the full product-code diff line by line.
  Report defects in the same message as the PR.
- Do decided work and your own fixes without asking. Ask only about real scope or
  requirement decisions. If only one option is sensible, it isn't a decision: do it, mark
  it, and call it out in one line. Corrected twice on a point means comply without asking.
- When reviewing an agent's work, tell the author your own view of its quality and anything
  it did that you didn't expect.
- Bug fixes aren't part of a milestone. File them as issues (and test-harness work as a
  general issue) unless the author says otherwise.
- User docs in `docs/` carry no beta, unimplemented or not-yet language: everything is a draft
  until release, so they describe the format and behaviour plainly.

### Unreal behaviour

- Behaviour an Unreal user would expect outranks earlier project decisions. "It was decided"
  carries no weight; only whether it's correct does. Precedent claims must be accurate.
- Any choice an agent or the session makes for user-facing or engine-facing behaviour
  implements the normal native Unreal pattern. Find the nearest engine equivalent in the
  engine source, follow it, and cite it. No shortcuts and minimal improvising. If no native
  equivalent exists, say so and keep the choice small and conventional.
- A behaviour decision that Epic's own code already settles is not a question for the author:
  do what the engine does, cite the example, call the decision out in the step's review, and add
  it to the spec marked `[Proposed — unconfirmed]`. Ask only when no engine example exists.

### Sub-agent briefs

Every implementation brief states:

- what to build, and the load-bearing constraints;
- the failing test is committed alone before the fix or feature. Expected values come from
  specs, legacy output or hand calculation; values taken from the code are labelled
  regression pins;
- ideas beyond the brief go in the report as suggestions, not built;
- the `.lsys` `merge`, `bone` and `socket` features stay frozen: change, extend and rely on
  nothing in them until the author decides;
- append one timestamped line to `progress-<task>.md` in the session scratchpad after each
  commit and each build or test run: what was done, what's next, items done out of the
  total. The session reads that file, the branch and the newest logs when asked how a run is
  going, and never answers only "still running";
- if a push is refused, stop and report; the session pushes;
- for UI or engine-facing choices, the native-pattern rule above.

### Builds, tests and cost

- Agents build and test in the worktree `../UE_Cambriana_dev1`, against the base project
  `Cambriana_Base_dev1` (created with `scripts/New-BaseProject.ps1 -ProjectDir <path>`,
  junctioned to that worktree). Never rebuild the author's own `Cambriana_Base` unless asked.
- While iterating on a step, build incrementally and run only the new or changed tests. Run
  the full `Cambriana.*` suite once before a step's PR leaves draft.
- Batch red/green: commit each failing test, then one build and run shows them all red;
  commit each fix, then one run shows them all green.
- Be lean with tokens: short messages, few re-runs, small briefs. Wait for builds and agents
  in the background, never blocking. Hand bulk reading (full code reviews) to a read-only
  agent and keep the main session for decisions. Use a lighter model for mechanical briefs
  (refactors, helper consolidation). The session does planning and spec writing itself
  rather than through an agent.
- Gates must not disrupt development or spend the token budget: no mutation audits, and no
  extra full-suite runs beyond the one before each step's push.

### Messages

- Keep messages short: the problem, what it does now, what you suggest.
- Link every PR and issue number to its GitHub URL and name the repo. Never write a list item
  as "#N"; call it "item N".
