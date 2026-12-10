# Charge: signed numeric storage

**Supersedes the counter-storage sections of the earlier Charge reference and
shared-combat-query-recovery notes.** The managed component name, ability ID 20,
legacy authored `Counters` format, and native combat hooks remain unchanged.

## Runtime representation

Charge is registered as `AbilityStorage::Numeric`, using the existing native
`ModifiableInt` / `IntModifier` API shared with Armor. `ChargeAmount` is a
managed runtime field on the existing Charge component. It is not a required
new JSON field. Existing authored `Counters` entries migrate once on first
numeric access (including their original value, duration and source). The
inherited native counters remain as legacy authored/reset metadata only; no
new runtime grants write to them. The effective amount comes only from the
native numeric calculator after migration, not from two added totals.

All new grants use signed `AdditiveAmount`, grouped by ability ID and source
ID. Omitted `ModifyOperation` remains Add. Add uses the signed requested delta;
Set uses the difference between the requested total and current total. Zero
and negative totals are active if at least one modifier row exists. Removing
the final row makes Charge absent and restores native roll selection. Source
removal deletes only that source's rows for the specified duration; expiry
removes matching duration rows across sources. Native deep copy owns an
independent modifier list for prediction/replay models, and pool return clears
that list. The stock `GrantableAbilityResetter.Reset(Entity)` hook clears
numeric runtime modifiers before native resets the legacy authored counters;
those remaining rows migrate again when needed. This preserves the stock
persistent-counter reset convention (which retains the first authored row).

The grant history payload remains `native-grant-v1`: ordered signed modifier
rows plus total and optional `active` for Charge. Existing record kinds and
IDs are unchanged. The native AbilityGrantedRecord uses the requested signed
value. The new `Charge/GRANT` and `Charge/REMOVE` traces show requested/current
values and source/duration. The previous signed meter presentation hook and
source-lane Team-Up resolution are retained.

## Authoring

```json
{
  "$type": "PvZCards.Engine.Components.GrantAbilityEffectDescriptor, EngineLib, Version=1.0.0.0, Culture=neutral, PublicKeyToken=null",
  "$data": {
    "GrantableAbilityType": "Charge",
    "Duration": "Permanent",
    "AbilityValue": -10,
    "ModifyOperation": "Add"
  }
}
```

The older innate format still works (the legacy `Counters` wrapper with
`IsPersistent: true` and source -1, duration 0, value 40). `40 + (-10) = 30`
in raw meter units. Author all Charge amounts as ten times the displayed
Charge (including negative grants): Charge 1 = 10, Charge -1 = -10.
Zero stays zero. The runtime consumes raw values without multiplying again.
The combat semantics are fixed-value override, not a modifier to the random
native roll. The highest active allied Charge in the source's lane still wins
under the existing Team-Up rule, and native block meter clamping is unchanged.

## Native evidence and validation boundary

The supplied Android binary's `ModifiableCounterGroup.AddEntry` (0x229FC64)
stores the signed 32-bit value without a positivity check; that storage
method alone does not prove negative counters were the root cause.
`ModifiableIntCalculator.CalculateValue` (0x22843C4) adds BaseValue to active
signed `IntModifier.AdditiveAmount` values, and `ModifiableInt.DeepCopyFrom`
(0x229C60C) copies modifiers after returning the destination's old rows.
`GrantableAbilityResetter.Reset` (0x22127F8) calls native grantable Reset.
The migration is a storage/lifecycle normalization, not a claim that the
meter issue was reproduced or resolved on device.

Validated: full module host syntax, signed numeric policy and simulated row
lifecycle, source wiring, domain/history serialization, existing grant modes,
lane/death and continuous refresh host regressions, prior shared-combat source
checks. No Android NDK build, Sprig module lint, live match, managed copy/reset
execution or recorder-viewer integration test was performed in this environment.
