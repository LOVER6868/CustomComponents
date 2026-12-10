# Shared combat, former-lane, multiplier and Charge repair

Overlay on the installed Shared Stat, Continuous & Timeline Fix. No authored
card data changes. Baseline: 20261124-135115 plus the preceding continuous/bounce
capture and shared stat/timeline overlays.

- Custom multi-lane combat invokes the native opponent-aware primary damage
  builder for each planned lane, suppressing only expansion predicates. The
  previous private builder overload omitted opponent assignment. Preserve splash
  and native combat history. Test both factions, occupied/empty lanes, both custom
  abilities and combinations with ordinary attack patterns.
- The shared lane-removal adapter captures the actual lane ID before removal,
  scoped to model generation and entity ID. Former-lane queries and variables
  use the capture, with stock LastLane fallback. Source/target queries use event
  IDs rather than requiring the removed entity to remain resolvable. Test bounce,
  death, movement, repeated moves, and separate simulation models. This cache is
  not serialized or copied into AI models; those retain the stock fallback.
- VariableMultiplier and LevelSpentMultiplier explicitly invoke the native
  QueryMultiplier lifecycle. After native properties are populated, the shared
  serializer observer attempts to restore an absent inherited Query from its
  authored typed envelope. It never substitutes a broad query or changes the
  owner/aggregation policy. QUERY_RESTORE and EVALUATION status diagnose failure.
  The observed invalid-selection log alone cannot establish which field was lost.
- Charge retains its existing fixed raw-meter-value semantics, signed values (now native numeric modifiers; see [signed Charge](charge-signed-numeric.md)),
  native clamp, and highest eligible allied Team-Up amount. Look up allies in
  the attacker's actual lane, not the lane hit. Bind copies of shared BNM handles.
  Native meter and record diagnostics report requested amount and actual meter.
- The frontend BlockMeterCharge.ChargedTheMeter predicate normally returns
  amount > 0, discarding negative charge animation records. Accept negative
  records through the same native animation path; positive/zero remain stock.
  No change to native record contents or text animation implementation.

Drone Call: the log uses the older named-trigger sequence; both forms must
reference the actual Garlic Drone GUID (723 in the user's current design).
Former-lane recovery does not silently fix an incorrect authored GUID or guarantee
creation if placement/trigger filters reject it. Test the native bounce-trigger
form separately. Keep the original Deep Pea Beast definition.

Host syntax check and selected native-policy/source regression tests passed.
No Android build, module lint or device verification performed. Verify actual
meter animation for negative values and confirm that query restoration/copy and
former-lane recovery reach their intended paths with a new log.
