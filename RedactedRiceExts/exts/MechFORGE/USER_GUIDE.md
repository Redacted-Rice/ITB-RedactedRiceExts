# MechFORGE User Guide

This guide covers what MechFORGE does in game and how mod authors hook into it.

## Outline

1. [What is MechFORGE?](#what-is-mechforge)
2. [For players](#for-players)
3. [For mod authors](#for-mod-authors)
   - [Dependencies](#dependencies)
   - [Registering a custom upgrade](#registering-a-custom-upgrade)
   - [Hooks](#hooks)
   - [Vanilla stat handling](#vanilla-stat-handling)
4. [Getting help](#getting-help)

## What is MechFORGE?

MechFORGE is an **extension**, not a gameplay mod by itself. It exposes APIs so squad mods can change how specific mechs use the two innate upgrade slots every mech has:

* **Health slot** (vanilla: +2 max HP when powered)
* **Move slot** (vanilla: +1 move when powered)

Mods can show different labels in the hangar and run custom logic when the player installs or removes cores in those slots. MechFORGE will automatically undo the typical bonuses when a custom one is set up.

You only see MechFORGE listed in the mod loader if it is installed. Gameplay changes come from **mods that depend on it**.

## For players

### Default behavior

With MechFORGE enabled but no mods using it, the game behaves as usual. The extension does not add menus or options on its own.

### With mods that use MechFORGE

Depending on the mod, you may see:

* Different names on a mech's Health or Move upgrade button in the hangar (for example a "Armored" upgrade instead of "+2 Health").
* Different stats or effects when you power those slots, as defined by that mod.

## For mod authors

This provides APIs to register custom effects when upgrades are added or removed. MechFORGE will automatically revert the vanilla upgrade behavior if a custom one is set so all you have to do is define how to enable/disable your custom effect.

An example custom upgrade can be found in the AT-AT mech in the Star Wars Empire squad. In it I replace the "+1 Move" upgrade with an "Armored" upgrade.

Custom upgrades are currently only defined based on PawnType. If there is a need for other options, refer to the [Getting Help](#getting-help) section to ask for what is needed.

### Dependencies

In your mod or extension `init.lua` include dependencies for `redactedrice_memhack` and `redactedrice_mech_forge`

### Registering a custom upgrade

Global API: `mech_forge`

Slots (use these constants, not raw strings):

* `mech_forge.VANILLA_UPGRADES.HEALTH`
* `mech_forge.VANILLA_UPGRADES.MOVE`
 
Registration: `registerMechUpgrade(slot, options)`.

* `slot` is `mech_forge.VANILLA_UPGRADES.HEALTH` or `.MOVE`.
* `options` is a table:

| Field | Description |
| --- | --- |
| `mechType` | Pawn type string from your mech definition (`pawn:GetType()`). This or `pilotId` is required. |
| `pilotId` | Pilot id string. Required unless `mechType` is set. This or `mechType` is required. |
| `name` | Required for custom upgrades (non-empty string, text id, or `function(pawn)`). Optional when `removeUpgrade` is true. |
| `priority` | Optional number. Used when multiple configs apply to a slot. Lower values win. Ties prefer pilot. Defaults to `mech_forge.DEFAULT_MECH_UPGRADE_PRIORITY` (100) for `mechType` and `mech_forge.DEFAULT_PILOT_UPGRADE_PRIORITY` (50) for `pilotId`. |
| `tooltip` | Optional. Same types as `name`. Hangar hover tooltip text when set. Otherwise no tooltip will be shown. |
| `numCores` | Optional. Integer greater than 1 for multi-reactor layouts. Single core upgrades can omit this field. |
| `removeUpgrade` | Optional. Defaults to `false`. When `true`, clears the innate reactor row (zero core sockets). Cannot be combined with `numCores` or `onPowered` / `onUnpowered` / `onCoreChanged` (warnings if callbacks are passed). Tooltip and `name` still apply. Vanilla stat compensation is not applied. |
| `onPowered` / `onUnpowered` | Optional pair. Both set or both omitted. |
| `onCoreChanged` | Optional. Any core list change on this slot. |

Minimal example:

```lua
mech_forge:registerMechUpgrade(mech_forge.VANILLA_UPGRADES.HEALTH, {
  mechType = "MyCustomMech",
  name = "Cool Effect",
})
```

Example with callbacks:

```lua
mech_forge:registerMechUpgrade(mech_forge.VANILLA_UPGRADES.HEALTH, {
  mechType = "MyCustomMech",
  name = "Cool Effect",
  onPowered = function(slot, pawn, pawnId, mechType, newList)
    -- slot just became fully powered (every entry in newList is a powered core type)
  end,
  onUnpowered = function(slot, pawn, pawnId, mechType, oldList)
    -- slot just became unpowered
  end,
  onCoreChanged = function(slot, pawn, pawnId, mechType, oldList, newList)
    -- any change on this slot, including first sync when entering a run
  end,
})
```

`oldList` and `newList` are Lua tables of `memhack.CORE_TYPE_*` values (one per reactor slot). With `numCores` greater than 1, every slot must be powered for `onPowered` to run. A partially filled layout is treated as unpowered until reconcile fills it or clears it.

Note: The callbacks are optional but its expected you will want to use one or the other to apply the effects of your custom upgrade. You could do this a different way though if it makes sense for your use case.

See `registry.lua` for validation errors logged via memhack.

### Events

MechFORGE creates and uses events/hooks to call the functions registered with a custom upgrade. These can be regestered with like most other extensions as either hooks or events.

MechFORGE events/hooks support priority. The code to revert vanilla upgrade effects and run the registered functions are called with INTERNAL_PRIORITY (0)

Examples:
```lua
mech_forge:addMechUpgradePoweredHook(function(slot, pawn, pawnId, mechType, newList)
  -- ...
end)

mech_forge.events.onMechUpgradeCoreChanged:subscribe(function(slot, pawn, pawnId, mechType, oldList, newList)
  -- ...
end)
```

Events:

* `onMechUpgradeCoreChanged` - any core value change on HP or Move slot
* `onMechUpgradePowered` - transition from unpowered to powered
* `onMechUpgradeUnpowered` - powered to unpowered

Powered state: each slot uses `memhack.CORE_TYPE_NONE` for empty. Every slot must be a non-`NONE` core type for the upgrade to count as powered (see `pawn:IsHpPowered()` / `IsMovePowered()`).

## Getting help

If you encounter issues or have questions:

* Visit the [Redacted Rice Discord](https://discord.gg/CNjTVrpN4v)
* Check the [GitHub Wiki](https://github.com/Redacted-Rice/ITB-RedactedRiceExts/wiki/%5BMechFORGE%5D-Home) for more detailed information
* Report bugs on the Discord or GitHub
