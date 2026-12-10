# Herald associations: forward and backward references

The authored `HeraldEntities.ids` array identifies positions in the card's
`EffectEntitiesDescriptor.entities` array. Do not treat these as live match IDs.
The referenced rows can appear before or after the producing row. A creation
herald still uses its native preselected target (the newly created card), the
producing card's original effect context, and normal `EffectCreator` processing.
No special per-card stat assignment or new JSON field is required.

## Native defect

In the supplied native dump, `CardCopier.CopyEffectEntities(EntityAssociation,
EntityAssociation, int, EntityModel, InstanceManager)` (RVA 0x21C65E8)
replaces one destination `EffectEntities.EntityIds` slot and immediately calls
`AssociateHeralds` (0x21C6760). The latter resolves the authored position against
that same destination list. A later row has not yet been copied, so its slot
still contains a source-model ID. This can refer to a missing or unrelated live
entity. Stock backward-only layouts happen to work.

`HeraldSystem.AddHeraldAbilities(int, EntityQueryContext, int)` (0x21E96EC)
looks up the referenced entity and adds `PrimaryTargets`, then appends the
produced card ID and passes the row to `AddEffects`. The log at 22:04:05.180
reports NullReferenceException in this method, after CREATE_QUEUE. The log does
not capture the actual failed ID or null pointer; the forward-copy bug is
confirmed independently by native disassembly and the authored layout.

## Repair

`HeraldAssociationRepair` owns the five-argument CardCopier hook. After stock
copy returns, it rereads the source model's untouched authored associations and
maps each index to the completed destination list. It verifies each referenced
row's ownership before changing any slots, uses the managed list setter and
leaves already-correct links alone. It does not mutate the source card template,
reorder rows, create a second card, or touch AI model deep-copy semantics.

The creation adapter preflights each referenced row against the current model
and the producing card's EffectEntities membership. Missing, duplicate,
foreign or already-selected rows are rejected before native dispatch; the latter
is a defensive restriction because native AddComponent<PrimaryTargets> cannot
add a second such component. Repeated creation using a still-selected herald
row requires separate lifecycle validation; this patch does not clear or
replace those selections. Native draw and bounce herald dispatch is otherwise
unchanged; all ordinary card copies receive the association repair. Native
CreateEffects and existing variable/snapshot hooks perform the actual buffs.

## Test

Rebuild and begin a new match (existing serialized match entities are not
rewritten). On startup expect `CustomComponents/HeraldAssociation: ready=1`.
Look for `HeraldAssociation/REMAP` for forward references, followed by
`CreationHerald/CREATE_QUEUE` and `CreationHerald/QUEUED`. If a row is not safe,
`CreationHerald/INVALID_ASSOCIATION` logs its ID and reason instead. Test both
forward and backward references, multi-herald order, and a newly created
fighter's normal buff animations. No Android execution is verified here.
