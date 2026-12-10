# Solver checkpoint repair and PlayLayer verification

## Current Holdify boundary

Holdify pins gdsolver at `cbf5010b5a039d5335823153168fa9ae39f4f982`. At that revision, the public `dpcore.hpp` checkpoint contract exposes only:

- the solve-call identifier and checkpoint index;
- the anchor tick and final input tick;
- the input edges for the checkpoint segment;
- `nextCheckpoint`, `passCheckpoint`, and the global cancellation switch.

It does not expose a serialized Geometry Dash checkpoint, a restore operation, or an API for submitting a complete game-side anchor back into the DP search.

A checkpoint therefore cannot be restored by setting player coordinates or velocity. Those values do not include the full game state. Holdify must replay the verified prefix from the beginning of the temporary PlayLayer and then replay the checkpoint segment. If that physical flight diverges, Holdify must not acknowledge the checkpoint.

## Segment composition

`buildCheckpointReplayPlan` is a pure helper for constructing the only safe candidate flight available through the pinned interface:

1. Keep previously verified input edges strictly before the new checkpoint's anchor tick.
2. Append the new checkpoint's input edges.
3. Sort by physics tick. This is required: gdsolver applies input latency before publishing checkpoint edges, so the first edge may legitimately occur just before the anchor tick.
4. Reject unsupported button masks, negative/out-of-range ticks, duplicate ticks, and non-alternating press/release edges.

This helper does not restore physics and does not acknowledge a checkpoint. Its seam ordering follows the pinned gdsolver `ckConsider` implementation, which truncates the base plan before `t0`, appends the latency-adjusted checkpoint edges, and sorts the combined flight. It is intentionally separate from PlayLayer orchestration.

## Repair limitation

The upstream gdsolver in-game repair loop does more than pass or reject a checkpoint. On a refuted flight it records the actual player anchor rows, cancels the active search, and starts a tail search from the game's real state. The pinned public API consumed by Holdify does not provide the corresponding game-state submission/re-anchor operation. Its `runVerified` calls report a flown input trace and its death/clear result for the solver's run telemetry; they do not import an anchor or restart a tail search from one.

The upstream in-game integration does not restore a checkpoint by assigning player coordinates either. It resets the level, replays the spliced plan from tick zero, pauses when the checkpoint's final input tick has been reached, and acknowledges only that flown checkpoint. If the player dies before that endpoint, it captures a broad `AnchorRow` from the live game, cancels the search, records fixups from the actual failed flight, and retries the solve. That game-side learning loop is not part of the public `dpcore.hpp` contract.

Consequently, a complete automatic re-anchor repair cannot honestly be implemented by calling `passCheckpoint`, changing player coordinates, or restarting the same unchanged model search. The safe behavior on a failed physical flight is to leave that checkpoint unacknowledged and cancel/reject the candidate. A future full repair integration needs either a supported gdsolver API for submitting the captured game-side flight/fixups, or a maintained Holdify-side port of the required learning loop, plus a PlayLayer flight state machine that can pause between checkpoint flights without terminating the conversion replay.

## Protected code

The checkpoint work must not modify:

- `src/editor/level_application.cpp`
- `src/editor/level_apply.cpp`
- `src/verification/replay_driver.cpp`

The final conversion path must continue to suppress the game's completion routine. A candidate is never considered verified merely because the DP returned a plan.
