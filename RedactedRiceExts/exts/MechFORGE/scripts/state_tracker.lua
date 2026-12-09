--[[
	Mech upgrade state tracking for MechFORGE

	Tracks hp/move core power lists per squad mech (pawn 0-2). Any list change (values
	or length) fires mechUpgradeCoreChanged.
]]

local mf_state_tracker = {}

-- Register with logging system
local logger = memhack.logger
local SUBMODULE = logger.register("MechFORGE", "StateTracker",
		mech_forge.DEBUG.STATE_TRACKER and mech_forge.DEBUG.ENABLED)

-- Local references to other submodules (set during init)
local hooks = nil
local utils = nil
local manager = nil
local registry = nil

-- Creates and empty pawn state with both upgrade slots empty for tracking
function mf_state_tracker:_emptyPawnState()
	return {
		[mech_forge.VANILLA_UPGRADES.HEALTH] = nil,
		[mech_forge.VANILLA_UPGRADES.MOVE] = nil,
	}
end

-- Resets all trackers to empty states
function mf_state_tracker:_resetAllTrackers()
	self._tracked = {
		[0] = self:_emptyPawnState(),
		[1] = self:_emptyPawnState(),
		[2] = self:_emptyPawnState(),
	}
	self._trackedPilotId = {
		[0] = nil,
		[1] = nil,
		[2] = nil,
	}
	self._trackedUpgradeConfig = {
		[0] = {},
		[1] = {},
		[2] = {},
	}
end

function mf_state_tracker:init()
	hooks = mech_forge._subobjects.hooks
	utils = mech_forge._subobjects.utils
	manager = mech_forge._subobjects.manager
	registry = mech_forge._subobjects.registry

	return self
end

-------------------- Hook dispatch --------------------

function mf_state_tracker:_fireSlotHooks(pawn, pawnId, slot, oldList, newList, oldConfig, newConfig)
	if not Game then
		logger.logWarn(SUBMODULE,
			"skipped mech upgrade hooks for pawn %d slot %s (Game unavailable)",
			pawnId, slot)
		return
	end

	local wasPowered = utils.isMechUpgradeCoresPowered(oldList)
	local isPowered = utils.isMechUpgradeCoresPowered(newList)
	local configChanged = oldConfig ~= newConfig

	-- Should only be called when its changed
	logger.logDebug(SUBMODULE,
			"core changed pawn %d slot %s powered %s->%s configChanged %s",
			pawnId, slot, tostring(wasPowered), tostring(isPowered), tostring(configChanged))

	hooks.fireMechUpgradeCoreChangedHooks(
			slot, pawn, pawnId, oldConfig, newConfig, oldList, newList)

	if configChanged then
		if wasPowered then
			hooks.fireMechUpgradeUnpoweredHooks(slot, pawn, pawnId, oldConfig, oldList)
		end
		if isPowered then
			hooks.fireMechUpgradePoweredHooks(slot, pawn, pawnId, newConfig, newList)
		end
	elseif not wasPowered and isPowered then
		hooks.fireMechUpgradePoweredHooks(slot, pawn, pawnId, newConfig, newList)
	elseif wasPowered and not isPowered then
		hooks.fireMechUpgradeUnpoweredHooks(slot, pawn, pawnId, oldConfig, oldList)
	end
end

-------------------- State update orchestration --------------------

function mf_state_tracker:_coresMatchTracked(pawn, slot, trackedList)
	if slot == mech_forge.VANILLA_UPGRADES.HEALTH then
		return pawn:GetMemhackObj():getHpCores():listMatches(trackedList)
	elseif slot == mech_forge.VANILLA_UPGRADES.MOVE then
		return pawn:GetMemhackObj():getMoveCores():listMatches(trackedList)
	end
	return false
end

function mf_state_tracker:_getVanillaCores(vPawn, slot)
	local mhCores = utils.getMechUpgradeMemhackCores(vPawn, slot)
	if not mhCores then
		return nil
	end
	return mhCores:getList()
end

function mf_state_tracker:_updatePawnUpgradeState(pawn, pawnId)
	if not pawn then
		return
	end

	local currentPilotId = utils.getPilotId(pawn)
	local tracked = self._tracked[pawnId]
	if not tracked then
		tracked = self:_emptyPawnState()
		self._tracked[pawnId] = tracked
	end

	local slotConfigs = self._trackedUpgradeConfig[pawnId]

	for _, slot in pairs(mech_forge.VANILLA_UPGRADES) do
		local trackedList = tracked[slot]
		local oldConfig = slotConfigs[slot]
		local newConfig = registry:getUpgradeConfigForPawn(pawn, slot)
		local pilotChanged = self._trackedPilotId[pawnId] ~= currentPilotId
		-- Fire on any change INCLUDING the first one so we trigger when we load
		-- into a game so we can adjust it there too
		if not self:_coresMatchTracked(pawn, slot, trackedList)
				or pilotChanged
				or oldConfig ~= newConfig then
			manager:reconcileCustomCoreUpgrade(pawn, slot)
			newConfig = registry:getUpgradeConfigForPawn(pawn, slot)
			local newList = self:_getVanillaCores(pawn, slot)
			self:_fireSlotHooks(pawn, pawnId, slot, trackedList, newList, oldConfig, newConfig)
			tracked[slot] = newList
			slotConfigs[slot] = newConfig
		end
	end
	self._trackedPilotId[pawnId] = currentPilotId
end

function mf_state_tracker:_updateSquadUpgradeStates()
	if not Game then
		return
	end

	for pawnId = 0, 2 do
		local pawn = Game:GetPawn(pawnId)
		self:_updatePawnUpgradeState(pawn, pawnId)
	end
end

function mf_state_tracker:_updateAllStates()
	self:_updateSquadUpgradeStates()
end

-------------------- State Queries --------------------

function mf_state_tracker:_getTrackedCores(pawnId, slot)
	local tracked = self._tracked[pawnId]
	if not tracked then
		return nil
	end
	return tracked[slot]
end

-- pawnId -> slot -> core power list (tracked, not live)
function mf_state_tracker:_getTrackedSquadState()
	local result = {}
	for pawnId = 0, 2 do
		local pawnState = self._tracked[pawnId]
		if pawnState then
			result[pawnId] = {}
			for _, slot in pairs(mech_forge.VANILLA_UPGRADES) do
				result[pawnId][slot] = pawnState[slot]
			end
		end
	end
	return result
end

mf_state_tracker:_resetAllTrackers()
return mf_state_tracker
