# Holdify implementation plan

## Goal

Holdify converts the level currently open in the Geometry Dash editor into a Hold Auto level. It must calculate its own input plan. The user must not provide a Mega Hack replay, a GDShare export, a .gdr.json file, or any other replay file.

## Solver pipeline

1. Read the editor level and build the solver's level model from the live level data.
2. Run a reachability search to propose press/release transitions.
3. Apply the candidate inputs in the actual game and record the player's state at each transition.
4. Replay the plan only in a temporary PlayLayer. Stop its physics immediately after the final planned input edge has been recorded. Never allow the game completion routine to run and never award a level completion.
5. Convert the verified transitions into Options Trigger objects in memory.
6. Apply the converted level to the editor only after the conversion succeeds.

A candidate that cannot be verified must not modify the editor level.

## Solver research

The gdsolver project is the current implementation reference:
- https://github.com/gdsolver/gdsolver
- Its DP core is under dp/ and exposes a plain C++ interface in dp/src/dpcore.hpp.
- The Geode integration is not just the DP library: src/ exports live level geometry, replays plans, records the actual player state, and repairs plans when the game disagrees with the model.
- The solver's own documentation states that Platformer levels are outside its current search formulation.
- Its MIT license must be retained with any copied or adapted source, with the original copyright and permission notice.

Do not copy only dp/ and claim the full solver is integrated. The live level exporter, replay driver, state recorder, and repair loop are required parts of the system.

## Hold Auto conversion research

The reference implementation is:
https://github.com/efayz-gh/GDHoldAutoGenerator

Its conversion logic creates Options Trigger objects (object ID 2899). It first places an Options Trigger near the start to disable player controls, then adds a trigger for each input transition to enable or disable controls. The relevant parameter IDs in that implementation are:
- 165: disable player 1 controls
- 199: disable player 2 controls

The reference implementation reads replay input coordinates from Mega Hack JSON. Holdify must not copy that file dependency. Instead, it must derive each transition's position from the verified in-game player trace and construct the Options Trigger objects directly in memory.

The reference project is MIT licensed. The Hold Auto builder follows its documented Options Trigger layout and coordinate offset; the reference license is preserved at third_party/GDHOLDAUTOGENERATOR-LICENSE.

## Restoration requirement

Before changing the editor level, retain the exact original level data string. Restoration must remove only the objects introduced by Holdify, leaving pre-existing objects and subsequent user edits intact. The added object references must remain associated with the editor instance that received them, and must be released when that editor scene exits.

## Current implementation status

- Geode project scaffold exists.
- The first CI failure was a metadata mismatch: mod.json used geode version v6.1.0 while the installed SDK reports 6.1.0. The metadata was corrected.
- The gdsolver DP core is now fetched at the pinned commit cbf5010b5a039d5335823153168fa9ae39f4f982 and linked into Holdify.
- The asynchronous solver service validates an objrects CSV, runs the DP search off the game thread, exposes progress, supports cancellation, and returns a candidate plan. The service exposes the checkpoint data and acknowledgement API, but deliberately does not subscribe to the blocking checkpoint channel until a main-thread game verifier exists. Enabling that channel without a consumer would leave the solver waiting indefinitely. A candidate remains unverified.
- The Hold Auto builder now creates Options Trigger objects from an in-memory transition trace, and a snapshot helper retains/restores the exact original level string. The builder refuses dual-mode conversion until the documented Options Trigger dual bug is resolved. A standalone C++ test job checks trigger serialization, invalid traces, and exact restoration.
- The iOS-compatible editor source module reads the live level through `LevelEditorLayer::getLevelString()` and walks the editor's actual object array to produce the solver's objrects CSV. It validates the CSV with the solver's own `statsFromCsv` parser. This first exporter deliberately refuses trigger objects, grouped/moving objects, and slopes rather than silently omitting their behavior; those object families need dedicated modeling before they can be supported. It skips null slots in the editor object vector and refuses non-standard editor object classes instead of silently omitting their behavior.
- A playable-level copy helper now clones the editor level's relevant metadata and compresses the captured live editor string with Geometry Dash's own `ZipUtils::compressString` API. This helper is used by the conversion controller to run the solver candidate in a separate PlayLayer without overwriting the editor's saved level data.
- A strict parser now reads the solver's `input=<tick>,<mask>` plan format into ordered press/release edges. It accepts only single-player masks, rejects multi-attempt plans, malformed entries, and out-of-order ticks. CI tests cover metadata headers, BOM/CRLF input, ordering, and unsupported dual-player plans. The solver service parses every complete candidate before accepting it and exposes the validated single-player edges in its snapshot.
- The replay driver now ignores `GJBaseGameLayer::processCommands` calls from the editor while a temporary `PlayLayer` has not yet been created. This supports the scene-push orchestration. The active PlayLayer is tracked directly from its `init` and `onExit` hooks rather than using `PlayLayer::get()`, whose 2.2091 binding reads a misplaced GameManager field. Editor simulation is ignored until the temporary PlayLayer is initialized, and an unexpected active-layer replacement invalidates the replay.
- An initial game-thread replay driver hooks `GJBaseGameLayer::processCommands`. It injects button-1 edges at their exact solver tick and records the live player coordinates immediately before each injected edge. A `PlayLayer::levelComplete` hook suppresses the game's completion routine during conversion. The driver records each planned input edge before the corresponding physics step. It does not mark the trace ready merely because the final input edge was sent. The temporary PlayLayer continues simulating until the game's level-completion hook is reached. At that point the driver accepts the trace only if every planned edge was replayed, marks it `TraceReady`, and suppresses the original completion method before it can award or save a level completion. If the game reaches its end before the trace is complete, the candidate is rejected. The temporary scene is then popped and the generated triggers are applied only after the editor resumes. The guard is disarmed when the temporary PlayLayer exits, including scene exits that do not pass through the quit button. The Hold Auto builder accepts only `TraceReady`, never a completed-level state. This prevents the conversion replay from invoking the level-completion routine. The driver is now connected to the conversion controller; it still requires in-game validation on the supported targets.
- A new editor application primitive extracts only the generated object suffix and passes it to `LevelEditorLayer::createObjectsFromString(...)`. It retains the exact returned object references and can remove those objects with `removeObject(..., true)`, without clearing or rebuilding the user's existing editor objects. Partial object creation is rolled back, and the retained references are released when the editor scene exits. The conversion controller invokes this primitive after a successful verified replay. The application path still requires in-game validation.
- Converted-level suffix extraction is now a separate dependency-free helper used by the editor application path. It validates the exact original prefix, handles both source strings with and without a trailing semicolon, and rejects missing separators or empty serialized object suffixes. Dedicated C++ regression tests cover these cases and run in the CI test job.
- The editor application helper now refuses to apply a result if the live editor string differs from the exact string used to generate it. This prevents a delayed solver result from overwriting edits made while a search was running. It also checks that every created object is an Options Trigger (object ID 2899), rolls back partial/invalid creation, refreshes trigger ordering after apply/removal, and exposes whether the current editor has an active Holdify conversion. The conversion controller now invokes this path after the temporary replay succeeds and the editor scene has resumed. Restoration remains limited to the exact objects Holdify created. During restoration it now checks that each retained pointer is still present in the editor's live object vector before calling `removeObject`, so an object manually deleted by the user is not removed a second time through a stale reference. The application path also handles both valid editor-string layouts: when the captured original data lacks a trailing semicolon, it recognizes and skips the one separator inserted by the builder before parsing the generated object suffix.

- The conversion controller now connects the editor button, solver service, temporary PlayLayer, replay driver, Hold Auto builder, and editor application path. It defers applying the generated objects until the editor scene is active again. The solver checkpoint channel and upstream repair loop remain deliberately disabled because Holdify does not yet implement the full state restoration and checkpoint judgement they require.
- The Options Trigger builder receives only a trace marked `TraceReady` by the temporary PlayLayer replay. Dual-player conversion remains refused.
- The editor now has an AUTO button with a confirmation popup. Its red X overlay indicates an applied conversion; pressing it again restores only Holdify-created trigger objects.
- Workflow `48376125364` completed the conversion tests and Win64, Android64, and iOS builds successfully. Its universal package job was still running when last checked. Compilation and packaging do not establish that the full Holdify feature is operational in Geometry Dash.

## Third-party code

The solver core is fetched from https://github.com/gdsolver/gdsolver at a fixed commit. Its MIT license is preserved at third_party/GDSOLVER-LICENSE. The upstream project is not copied into the Holdify repository; CMake fetches the pinned source during configuration.

## Platform status

The solver reference documents Windows support and an experimental Android64 build. It does not document an iOS build. Holdify's iOS target now compiles and packages in CI, but the live editor capture, solver input generation, and in-game verification still need to be completed and tested on-device.

Android32 is not established by the solver reference and the pinned DP core currently fails its own state-layout static assertions on that target, so Android32 was removed from the CI matrix rather than reported as supported. The current CI matrix targets Win64, iOS, and Android64. The Windows build previously exposed a ThinLTO/lld-link crash inside the solver archive. Holdify disables LTO for that solver target on Windows, and the mitigation is now confirmed by the successful Win64 build in workflow `48245777763`. Each platform target must still be validated independently in Geometry Dash.

## Latest verification and checkpoint integration notes

Workflow `48376125364` completed the conversion/parser tests and the Win64, iOS, and Android64 builds successfully. The universal package job was still in progress at the last check. This establishes build success for those targets only; it does not establish that the conversion flow works inside Geometry Dash.

The pinned solver checkpoint contract has been inspected directly in `dp/src/dpcore.hpp`. A checkpoint carries a solve-call identifier, an ordered index, an anchor tick, a final input tick, and the input edges for that segment. The core expects the game integration to fly and judge each checkpoint in order through `passCheckpoint(call, index)`. It does not expose a simple player-position-only restore operation. The upstream integration restores substantially more than player coordinates, including player state, held-input state, camera state, object activation and area state, and other per-attempt data. Therefore Holdify must not acknowledge checkpoints based only on approximate coordinates or enable the channel without a real state-verification/restore implementation.

The initial connected route runs the solver without checkpoint subscription, replays the complete candidate in a temporary PlayLayer, and rejects any mismatch or death. It then builds the Options Trigger suffix and applies it after returning to the editor. This avoids false checkpoint acknowledgements but does not provide the upstream repair loop. The connected flow still needs in-game validation.


## Builder input validation

The standalone Hold Auto builder rejects an empty verified transition trace. A conversion containing only the initial control-disabling trigger would not represent a solved hold sequence and must not be accepted as a successful conversion. Unit tests cover this rejection and the snapshot clear/reset lifecycle.


## Replay input edge validation

The solver input parser requires strictly increasing ticks and rejects same-tick records, repeated held-button states, and a release before the first press. The replay driver repeats these checks before arming, so malformed plans cannot inject no-op or contradictory button calls even if they bypass the text parser. CI includes regression cases for these invalid plans.


## Hold Auto builder trace validation

The Hold Auto builder now independently validates the verified trace before serializing Options Triggers. It also scans existing serialized object parameters for editor-layer assignments and puts every generated Options Trigger on the next free editor layer, following the reference generator's layout. The initial trigger retains editor-layer-2 value 0. This avoids placing the generated trigger set on top of a level's existing editor layer and is covered by tests for occupied layers, gaps, and malformed layer values. The trace must start with a player 1 press and then alternate press/release states. Player 2 edges are rejected by the current single-player builder, even if a caller bypasses the solver input parser and replay driver's validation. Regression tests cover release-first, repeated presses, and player 2 edges.

## Replay terminal-state safety

The temporary replay now freezes its own physics as soon as the driver reaches any terminal result: trace ready, death, failure, cancellation, or an unexpected PlayLayer change. This prevents a failed or cancelled candidate from continuing to simulate after the verifier has stopped injecting inputs. If the temporary PlayLayer exits while the driver is still running, the replay is marked as a level change instead of leaving a stale Running state that would block a later attempt. Completion suppression remains armed until the temporary PlayLayer exits, so the normal level-completion routine is still never invoked during the guarded replay.

## Recorded replay trace integrity

The replay-to-builder boundary now validates the complete recorded trace against the exact solver edge sequence. Every recorded transition must have the same physics tick and press/release state as its planned edge, and both recorded coordinates must be finite. A missing transition, reordered or mismatched tick, wrong button state, NaN, or infinite coordinate rejects conversion before any editor object is created. The pure validation helper is covered by the standalone CI test target.

This integrity check does not implement the upstream checkpoint restore/repair loop. That loop remains disabled until Holdify can restore and judge the full game state safely. The current temporary replay still reaches the game's level-completion hook to establish that the candidate survives the complete level; the hook suppresses the original completion routine, so it does not award or save a completion. In-game behavior still requires device validation.
