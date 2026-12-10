# Holdify

A Geode mod for Geometry Dash 2.2091.

**Current version: 1.0.0**  
First functional release.

Holdify adds a reversible editor action that converts a supported level into a hold-auto level. It calculates an input plan, verifies it in a temporary PlayLayer, and adds Options Triggers to the editor without invoking the level completion routine.

## Supported platforms

- Windows
- iOS
- Android 64-bit

## Build

GitHub Actions builds each platform separately and combines the resulting platform packages into one universal `.geode` file.

A GitHub Release is published when a version tag matching `mod.json` is pushed.

## Current limitations

- The solver exporter refuses triggers, grouped or moving objects, slopes, and non-standard object classes rather than silently ignoring unsupported gameplay behavior.
- Dual-player conversion is disabled.
- The connected conversion flow still needs in-game validation on supported devices.
