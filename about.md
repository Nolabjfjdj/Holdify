# Holdify

**Holdify** is a Geometry Dash mod for Geode that converts supported levels made in the editor into Hold Auto levels.

Instead of asking the player to complete the level, Holdify analyses a supported level, builds an input plan, checks that plan in a separate temporary gameplay scene, then creates the required Hold Auto Options Triggers in the editor.

## How it works

1. **Choose a level in the editor.** Open one of your own levels in Create.
2. **Start conversion.** Press the AUTO button added by Holdify and confirm the action in the popup.
3. **Analyse the level.** Holdify reads the supported level data and asks its solver to produce a candidate input sequence.
4. **Verify the sequence.** The candidate is replayed in a temporary PlayLayer. Holdify records the player's positions and input transitions and rejects a run that dies, changes scene unexpectedly, misses an input edge, or reaches the normal level-completion path.
5. **Apply the result.** Only after verification succeeds does Holdify return to the editor and add the generated Hold Auto Options Triggers.
6. **Undo the conversion.** Press the AUTO button again. Holdify removes the trigger objects it created, rather than clearing unrelated level objects.

## Important: this is not a level-completion bot

Holdify transforms level data into a Hold Auto setup. It must not beat the level, submit a completion, or award normal level progress as part of conversion. The temporary replay is a verification step only.

## Compatibility

- Geometry Dash 2.2091
- Windows 64-bit
- Android 64-bit
- iOS

The platform packages are built separately. The build workflow combines the platform outputs into one universal .geode package.

## Current limitations

Version 1.0.0 is the first functional release. Real in-game validation is still required on supported platforms, and not every level is currently supported.

The solver deliberately refuses unsupported level features instead of silently ignoring them. These include existing triggers, grouped or moving objects, slopes, and non-standard object classes. Dual-player conversion is disabled for now.

A successful CI build confirms compilation and automated tests, not that every level can be converted correctly in Geometry Dash. Always keep a backup of an important level before conversion.

## Project

- **Version:** 1.0.0
- **Mod ID:** `mrbanane415.holdify`
- **Creator:** MRBanane415
- **Game version:** Geometry Dash 2.2091
- **Geode SDK:** 6.1.0
- **Source code:** https://github.com/Nolabjfjdj/Holdify

## Credits

Created by **MRBanane415**.

Holdify is an independent community mod. It is not affiliated with or endorsed by RobTop Games or the Geode team.
