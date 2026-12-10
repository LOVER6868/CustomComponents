# Cost expiry repair and bounded diagnostics

Baseline: Generic Herald Fix Full; no card definition changes. Log from Nov 25 22:19–22:25 shows continuous discount factors 0–3 (78 cost requests), not the actual cost after application. No gameplay ViewMapException or NullReferenceException in this recording. Four continuous effects (106,109,112,115) update independently. The log alone cannot determine the exact reported cost symptom.

## Confirmed defect

The old duration=1 and next-fighter paths called ClearOnAllCards before the typed native remover. Direct ModifiableInt.RemoveModifier deletes and pools the row without recalculating surviving clipped modifiers or emitting a ModifySunCostRecord. The native ModifySunCostSystem.ModifySunCost (0x21F11B0) stores both original and floor-adjusted additive amounts. Native BuffRemover.RemoveBuffsAndRecordInHistory (0x21E20E4) finds expired rows; its helper at 0x21E221C removes rows, calls BuffRecalculator.RecalculateBuffs (0x22087F8), and records the difference. SunCostBuffRemover.RemoveBuffsAndRecordInHistory (0x21E25E8) selects the SunCost ModifiableInt. Example: base 3, temporary -3, permanent -2 (clipped to 0). Removing temporary -3 directly leaves cost 3 rather than the recalculated cost 1.

## Change

All timed cost expiry uses the native typed remover with the existing exact duration matcher. EndOfTurn processes only SunCost because Attack/Health already expire through stock. NextFighter retains the existing placement boundary and native removal for all three stats. StartOfTricks retains the existing boundary. Departure resets and the on-play reset policy are unchanged. No new card-specific behavior, cost stacking rule, payment override or display value override. No changes to continuous refresh scheduling, Heralds, Charge or level authoring.

## Audit

- Cost/APPLY and Cost/ZERO: raw model cost and modifier count before/after processing; effect ID and GUID.
- Cost/REMOVE: raw model cost and modifier count before/after native removal (when changed).
- Cost/PAY: actual change to the player's SunCounter.AmountUsed around native DeductSunCost (0x21FEDBC), with raw cost/free status before payment. Level may intentionally override the quoted payment.
- Cost/VIEW: hand price mismatch when the owning stock queue is caught up and idle; reconciliation remains the existing absolute-value update.

Native audit hooks are optional and read-only; initialization logs whether they installed. AI traces are skipped. Application, removal, payment and hand reconciliation logs capped separately per process (256/192/96/128). No game-side verification here; retest new match and inspect traces for the card(s) whose price is wrong. Host syntax and source checks only.
