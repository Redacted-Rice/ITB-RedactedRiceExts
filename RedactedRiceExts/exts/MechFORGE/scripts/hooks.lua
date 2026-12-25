-- Hook system for MechFORGE state events
-- Uses shared utility functions from memhack hooks

-- Register with logging system
local logger = memhack.logger
local SUBMODULE = logger.register("MechFORGE", "Hooks", mech_forge.DEBUG.HOOKS and mech_forge.DEBUG.ENABLED)

-- Create hooks object
local hooks = {
	-- args:
	--  slot (string) - the slot that changed (mech_forge.VANILLA_UPGRADES.HEALTH or .MOVE)
	--  pawn (Pawn) - the pawn
	--  pawnId (number) - the pawn ID
	--  oldConfig (table|nil) - MechFORGE upgrade config before the change
	--  newConfig (table|nil) - MechFORGE upgrade config after the change
	--  oldList (table) - previous core power list (e.g. { memhack.CORE_TYPE_NONE })
	--  newList (table) - new core power list (e.g. { memhack.CORE_TYPE_NORMAL })
	"mechUpgradeCoreChanged",

	-- args:
	--  slot (string) - the slot that changed (mech_forge.VANILLA_UPGRADES.HEALTH or .MOVE)
	--  pawn (Pawn) - the pawn
	--  pawnId (number) - the pawn ID
	--  config (table|nil) - MechFORGE upgrade config for this powered transition
	--  newList (table) - core power list now powered (e.g. { memhack.CORE_TYPE_NORMAL })
	"mechUpgradePowered",

	-- args:
	--  slot (string) - the slot that changed (mech_forge.VANILLA_UPGRADES.HEALTH or .MOVE)
	--  pawn (Pawn) - the pawn
	--  pawnId (number) - the pawn ID
	--  config (table|nil) - MechFORGE upgrade config for this unpowered transition
	--  oldList (table) - core power list that was powered (e.g. { memhack.CORE_TYPE_NORMAL })
	"mechUpgradeUnpowered",
}

hooks.DEFAULT_PRIORITY = memhack.hooks.DEFAULT_PRIORITY
hooks.INTERNAL_PRIORITY = memhack.hooks.INTERNAL_PRIORITY
hooks.addTo = memhack.hooks.addTo
hooks.clearHooks = memhack.hooks.clearHooks
hooks.handleFailure = memhack.hooks.handleFailure
hooks.buildBroadcastFunc = memhack.hooks.buildBroadcastFunc
hooks.reload = memhack.hooks.reload

function hooks:init()
	self:addTo(mech_forge, SUBMODULE)
	self:initBroadcastHooks()
	return self
end

function hooks:load()
	self:reload(SUBMODULE)
	return self
end

function hooks:initBroadcastHooks()
	self["fireMechUpgradeCoreChangedHooks"] = self:buildBroadcastFunc("mechUpgradeCoreChangedHooks", nil, nil, SUBMODULE)
	self["fireMechUpgradePoweredHooks"] = self:buildBroadcastFunc("mechUpgradePoweredHooks", nil, nil, SUBMODULE)
	self["fireMechUpgradeUnpoweredHooks"] = self:buildBroadcastFunc("mechUpgradeUnpoweredHooks", nil, nil, SUBMODULE)
end

return hooks
