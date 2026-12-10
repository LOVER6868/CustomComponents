# Bounce triggers and continuous refresh

Historical implementation notes: the BounceReplacement helper was removed. The
continuous refresh, dynamic grants and duplicate death guard remain. Later
[shared combat/query recovery](shared-combat-query-recovery.md) also preserves
former lanes at removal; the [shared stat/timeline repair](shared-stat-continuous-timeline-repair.md)
handles zero-Strength fighters. No separate helper component is needed.

`ReturnToHandFromPlaySystem` removes the card from its lane and calls the native
CardResetter before recording the bounce. The shared pre-trigger stat capture
records numeric stats at entry to the native ReturnToHandFromPlayEffect router
invocation. During its ReturnToHandTrigger's BeforeTriggers variable setters,
VariableMultiplier resolves stats of the event's bounced card from that frame.
The frame is scoped to the model, event serial, and target ID and erased at
router exit. No additional effect, custom trigger, creation action or animation
is scheduled by this capture. Ordinary continuous multipliers remain live;
queued non-continuous multipliers use the existing trigger variable snapshot.

Drone Call (752): native PlayTrigger bounce; two ReturnToHandTrigger
BeforeTriggers setters save Strength and remaining Health to the trick; native
ReturnToHandTrigger creates Garlic Drone (723) on LastLaneOfTargetQuery; two
ordinary herald buffs apply the captured stats relative to the stock 0/1 token.
The original example uses a Plant in hand and guards against missing/zero
Health; a zero-Strength fighter may omit its Attack component, so do not
require Attack just to read Strength. Keep the actual 723 token and 746
Deep Pea Beast unchanged, as in the user's 20261124-054420 card database.

Host syntax compilation and policy/source regressions do not prove native
trigger ordering, last-lane availability, herald resolution, or animation
completion. Test a plain Plant, a damaged/buffed Plant, a zero-Strength Plant,
a full hand, and a Team-Up lane. Capture Unity and Sprig logs if it still stalls.
