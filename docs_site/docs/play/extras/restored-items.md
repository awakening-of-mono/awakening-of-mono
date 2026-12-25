# Restored items

Two items the original game never gives: the **Mask of the Titans** and the **Eye of the Colossus**.

## Unlocking them

Finish a [Boss Rush](boss-rush.md), all sixteen colossi:

| Boss Rush mode | Unlocks |
|---|---|
| Normal | Mask of the Titans |
| Hard, Co-op or Co-op Hard | Eye of the Colossus |

Once unlocked, the item is owned in every game, new or loaded, though not during a Time Attack. The unlock is kept in
`aom_unlocks.ini`, not in a save (see [Saves and settings](../saves.md)).

## Using them

Both are worn from the pause menu's Item list, as the other items are.

- **Mask of the Titans**: you deal much more damage to colossi. With Restored Items on, each attack mask hits harder
  than the one before it: the Mask of Strength deals 1.2 times a strike's damage, the Mask of Power 1.3 times and the
  Mask of the Titans 1.5 times. In the original, the Mask of Power deals no more than the Mask of Strength.
- **Eye of the Colossus**: near a colossus, hold View Colossus and press Camera Reset to see through its eyes.

## Turning them off

**Restored Items**, on the [General](../options.md#general) tab of Options, starts on. Turned off, the two items
leave the Item list and the masks deal what they deal in the original. A Boss Rush finished meanwhile still counts:
the items come back when it is turned on again.

## For modders

A mod can give either item for a while with [player.give](../../reference/api/player.md#player-give): `titans_mask`
or `colossus_eye`. It holds until the mod is turned off, a New Game or a load; a save never holds it.
