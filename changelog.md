# Changelog

## v1.0.0

First functional release of Holdify.

### Editor
- Add the AUTO conversion button to the level editor.
- Add a confirmation popup before starting or reversing a conversion.
- Show a red X over the AUTO icon when Holdify's conversion is applied.
- Allow the user to reverse the conversion from the same button.

### Conversion pipeline
- Connect the solver output to a temporary PlayLayer replay.
- Record the player's positions and the planned input transitions during verification.
- Require the complete planned input sequence to be recorded before accepting a trace.
- Reject replay runs that die, change PlayLayer unexpectedly, miss an input edge, or reach the normal level-completion path.
- Build Hold Auto Options Triggers from the verified trace.
- Assign generated Options Triggers to the next free editor layer, matching the reference Hold Auto format.
- Apply generated triggers only after returning to the editor.
- Remove only Holdify-created trigger objects when reversing the conversion.
- Skip empty editor object slots during level export.
- Refuse dual-player conversion and unsupported level structures rather than silently producing an incomplete result.

### Quality and compatibility
- Target Geometry Dash 2.2091 with Geode SDK 6.1.0.
- Add automated regression tests for conversion data, input plans, replay state and editor level suffix handling.
- Build Windows, iOS and Android 64-bit packages separately and combine them into one universal .geode artifact.
- Expand the Geode About information and document current limitations.

## v0.1.1

- Add the initial editor conversion button and connect the solver, replay verification and trigger application flow.
- Add automated regression tests and multi-platform build packaging.

## v0.1.0

- Initialize the Holdify Geode project.
- Add the initial multi-platform build workflow and project documentation.
