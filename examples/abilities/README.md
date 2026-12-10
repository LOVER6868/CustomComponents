# Ability examples

A card can have an innate component, or another effect can grant that ability for a duration. Those are different JSON shapes. The `removal/` folder covers removing specific grants. Use [ability rules](../../docs/reference/abilities.md) for the fields and IDs.

## Start with these

- [Armor grant](armor-add-end-of-turn.json)
- [Charge innate](charge-innate.json)
- [Thrash grant](grant-thrash.json)
- [Random keyword grant](grant-random-keyword.json)
- [Grant the Plant player one extra draw each turn](grant-extra-draw-per-turn.json)
- [Withering in hand](withering-hand-innate.json)
- [Spend-all Level](level-spend-all-x.json)

## Other variants

- [armor-add-nextfighter.json](armor-add-nextfighter.json)
- [armor-base.json](armor-base.json)
- [armor-set-permanent.json](armor-set-permanent.json)
- [board-ability-marker.json](board-ability-marker.json)
- [charge-add-endofturn.json](charge-add-endofturn.json)
- [charge-add-nextfighter.json](charge-add-nextfighter.json)
- [charge-set-permanent.json](charge-set-permanent.json)
- [destroy-board-ability-on-play.json](destroy-board-ability-on-play.json)
- [grant-adjacent-attacks.json](grant-adjacent-attacks.json)
- [grant-armor.json](grant-armor.json)
- [grant-charge.json](grant-charge.json)
- [grant-multishot.json](grant-multishot.json)
- [level-authored-order.json](level-authored-order.json)
- [level-fixed-cost-x.json](level-fixed-cost-x.json)
- [level-fixed-stat-tiers.json](level-fixed-stat-tiers.json)
- [level-spend-all-negative-buffs.json](level-spend-all-negative-buffs.json)
- [level-zero-extra-cost.json](level-zero-extra-cost.json)
- [random-keyword-selected-pool.json](random-keyword-selected-pool.json)
- [remove-ability-source-and-duration.json](remove-ability-source-and-duration.json)
- [thrash-add-endofturn.json](thrash-add-endofturn.json)
- [thrash-add-nextfighter.json](thrash-add-nextfighter.json)
- [thrash-innate.json](thrash-innate.json)
- [thrash-set-permanent.json](thrash-set-permanent.json)
- [withering-board-grant.json](withering-board-grant.json)
- [withering-board-innate.json](withering-board-innate.json)
- [withering-deck-grant.json](withering-deck-grant.json)
- [withering-deck-innate.json](withering-deck-innate.json)
- [withering-hand-grant.json](withering-hand-grant.json)
- [withering-hand-until-end-of-turn.json](withering-hand-until-end-of-turn.json)

Also see [removal variants](removal/README.md).

Charge values in these examples are raw meter units: Charge 1 = 10, Charge -1 = -10. Use explicit `ModifyOperation` for numeric grants.
