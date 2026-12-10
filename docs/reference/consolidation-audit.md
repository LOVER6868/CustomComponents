# Consolidation audit — 2026-11-25

Baseline: `CustomComponents(20261126-003619).zip` (user-supplied current module).

## Merged changes

- All 12 files from `CustomComponents_Charge_Signed_Numeric_Patch.zip` (documentation updated to the later raw-unit convention).
- Both source files from `CustomComponents_SunCost_Animation_Softlock_Patch.zip`.
- Restored the missing bounce-capture reference, updated historical references and example documentation, and corrected the single-digit Charge template (5 -> 50). The basic grant example now explicitly specifies Add. No user card database is changed.
- Updated the historical pool-lifetime source regression to check the existing newer rooted stateless FighterQuery and one-shot callback lifecycle; no changes to these newer runtime files.
- Added a source regression for the Sun Cost guard. No card-specific runtime helper was added.

The latest available patch version of each earlier module path was compared after normalizing archive-root prefixes. Recent continuous-refresh, query, combat, former-lane, and timeline changes are present. Older source differences in ExtraDrawPerTurn, RandomKeyword, TriggeredAbilityGrants/serialization, EffectDurations, TimedValues, TargetScopeSupport, ManagedPool, BoardPlacement, CardTypes, PlayServiceCompletion, PlayServices and DeferredLaneSelection were reviewed and retained as newer local edits rather than overwritten by old patches. The old Deep Pea cost-guard standalone note is superseded and was not restored. No BounceReplacement implementation or retired production paths are present.

Full archive: complete module content including config, docs, examples, tests, tools and dependency patches; excludes `.git`, `.vs`, `.local`, and generated caches/build outputs. Keep the original archive if you need its Git history, editor data or local notes. Updated-only archive: added and modified files relative to the supplied archive, with the same `CustomComponents/` root. No module-file deletions are required. Preserve your own newer edits if applying to another baseline.

## Validation performed

- Linux host Clang C++20 syntax-only: `main.cpp` and `tests/EngineServicesSyntax.cpp`, default, rollback, diagnostics and strict-query configurations. All four passed. This uses the supplied BNM/Dobby and Sprig headers and host compatibility header, not the Android NDK. Warnings were disabled for these syntax-only checks.
- Compiled and executed 13 host regressions with assertions enabled: ChargeNumericPolicy, ContinuousRefreshPolicy, MultiplierPolicy, SharedStatAndContinuous, LanesDeathPass, CombatFacingPolicy, GrantModes, DomainRecord, StatReconciliation, AnimationQueuePostUpdate, ReplayTimelineTracking, Variables, EnumRefactor. All passed.
- Source regressions: ChargeNumeric, SharedCombatQueryRecovery, SharedStatTimeline, BounceTriggerCapture, PoolLifetime (updated), SunCostAnimationGuard. All six passed. The original PoolLifetime test failed at its retired per-call FighterQuery-pool assertion; updated to match the newer source, not a runtime change.
- Python port of the production source-layout checks: 368 files, no errors; includes retired paths, local includes, hook ownership and SetPlayable ownership. The PowerShell script itself was not run.
- All 303 JSON examples parsed; all ten innate/granted Charge amounts are divisible by ten and grant examples specify Add or Set.
- Dump metadata confirms ModifySunCostAnimation.OnStarted 0x1F8E960, HandleComplete 0x1F8EA10 and nongeneric EntityViewMapper.GetViewObject(int) 0x1F1A2A8. These are build verification guards, not direct hook addresses.

## Sprig lint / Android limitation

Attempted the provided `sprig.ps1` with `lint --dir /tmp/modaudit/CustomComponents --no-compile` and `SPRIG_DUMP=/mnt/data/dump.cs`; shell exit 127: `pwsh: command not found`. No PowerShell, C# runtime or Android NDK is available here; the Microsoft package server hostname could not resolve. No actual Sprig text or generated compiler-tier lint result, Android build/link, or device result can be claimed. Host and source checks are not equivalent to Sprig lint. Other historical regression scripts were not exhaustively executed.

The supplied October 21 Sprig archive contains the older `work/scripts/sprig/CppLint.cs` (117293 bytes, SHA-256 `1d9c8a58c84806519e7e42e0c3d50d115901ab8910c6641feb4d0ac7dcf3d4ae`). The earlier `CustomComponents_Sprig_Lint_And_Pool_Fixes.zip` contains an updated C# linter (125365 bytes, SHA-256 `cec2f14adb1c60422d1120833b1b576b1d753e38240c0985503840dd73995845`). If your installed Sprig still has the older copy, extract ONLY `Sprig-main/work/scripts/sprig/CppLint.cs` from that previous patch. Do not install its older module headers over this consolidation. The current two ZIPs are module-only and do not modify Sprig's tooling.

From your actual Sprig folder in Windows PowerShell, with the matching dump at `work/dump/dump.cs`:

```powershell
.\sprig.ps1 lint CustomComponents --no-compile
.\sprig.ps1 lint CustomComponents --compile-all
```

The second command needs the Android NDK and configured dependencies; check output for skipped compiler checks. Run `tools/Test-Native.ps1`, `tools/Test-SourceLayout.ps1`, and the actual APK build there as well. In-game, specifically retest the previously locked continuous cost update with deck and visible hand copies, cost restoration on board changes, signed Charge stacking/expiry, Drone Call creation, and both factions' lane attacks. The guard is build-specific and requires the verified method addresses.
