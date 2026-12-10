# Reference

The short guides in `docs/` explain how to use the module. These pages are for the specifics: descriptor fields, query behavior, engine boundaries and implementation details.

| Area | Read |
| --- | --- |
| Ability grants, removal and trigger events | [Abilities and triggers](abilities.md) |
| Signed Charge and raw meter units | [Charge](charge-signed-numeric.md) |
| Bounce-trigger stat capture | [Bounce trigger capture](bounce-trigger-capture.md) |
| Exact queries, comparisons and target selection | [Queries](queries.md) |
| Variable storage, expression and continuous-rule limits | [Variable details](variable-details.md) |
| Base/current stats and tags/subtypes | [Card stats and metadata](card-stats.md) |
| Healing by damage taken, overhealing and swapping | [Healing and swapping](healing-and-swap.md) |
| Lane targeting, damage abilities and cost durations | [Lane and damage](lane-and-damage.md) |
| Deck, discard, creation and return effects | [Zone effects](zone-effects.md) |
| Transform an in-play fighter using a second fighter | [Transform into an existing fighter](transform-existing.md) |
| Trick play restrictions | [Play requirements](play-requirements.md) |
| UI, heralds and card frames | [Presentation](presentation.md) |
| Runtime settings | [Configuration](configuration.md) |
| Source files and hook ownership | [Architecture](architecture.md) |
| Build constraints and test coverage | [Compatibility](compatibility.md) |
| Working on the module | [Contributing](contributing.md) |

The [new-component checklist](new-component-checklist.md) covers the source-side steps for adding a feature.

Actual, complete insertion shapes live under [examples](../../examples/README.md).

For stock redirectors used by custom cards and environments, see [Damage redirection](damage-redirection.md).

For creation Herald forward references, see [Herald association repair](herald-association-repair.md).
