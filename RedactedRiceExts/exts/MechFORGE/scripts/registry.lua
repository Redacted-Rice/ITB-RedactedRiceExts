-- Mech Upgrade Registration Module
-- For registering custom mech upgrades for specific mech types or pilots

local mf_registry = {}

local logger = memhack.logger
local SUBMODULE = logger.register("MechFORGE", "Registry", mech_forge.DEBUG.REGISTRY and mech_forge.DEBUG.ENABLED)
local utils = mech_forge._subobjects.utils

mf_registry._byMechType = {}
mf_registry._byPilotId = {}

function mf_registry:_validateUpgradeCallbacks(ownerId, slot, onPowered, onUnpowered, onCoreChanged)
	local hasPowered = onPowered ~= nil
	local hasUnpowered = onUnpowered ~= nil
	if hasPowered ~= hasUnpowered then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: onPowered and onUnpowered must both be set or both omitted for %s %s",
			ownerId, slot)
		return false
	end

	local callbacks = {
		{ fn = onPowered, name = "onPowered" },
		{ fn = onUnpowered, name = "onUnpowered" },
		{ fn = onCoreChanged, name = "onCoreChanged" },
	}
	for _, callback in ipairs(callbacks) do
		if callback.fn ~= nil and type(callback.fn) ~= "function" then
			logger.logError(SUBMODULE,
				"registerMechUpgrade: %s must be a function for %s %s",
				callback.name, ownerId, slot)
			return false
		end
	end
	return true
end

function mf_registry:_validateName(name, allowedEmpty, ownerId, slot)
	local nameType = type(name)
	if name == nil then
		if allowedEmpty then
			return true
		end
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.name is required for %s %s",
			ownerId, slot)
		return false
	end
	if nameType == "string" then
		if name == "" then
			logger.logError(SUBMODULE,
				"registerMechUpgrade: options.name must be non-empty for %s %s",
				ownerId, slot)
			return false
		end
	elseif nameType ~= "function" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.name must be a non-empty string or function for %s %s",
			ownerId, slot)
		return false
	end
	return true
end

function mf_registry:_warnRemoveUpgradeIgnoredOptions(ownerId, slot, options)
	local ignored = {}
	if options.onPowered then
		table.insert(ignored, "onPowered")
	end
	if options.onUnpowered then
		table.insert(ignored, "onUnpowered")
	end
	if options.onCoreChanged then
		table.insert(ignored, "onCoreChanged")
	end
	if options.numCores ~= nil then
		table.insert(ignored, "numCores")
	end
	if #ignored > 0 then
		logger.logWarn(SUBMODULE,
			"registerMechUpgrade: %s ignored when removeUpgrade is true for %s %s",
			table.concat(ignored, ", "), ownerId, slot)
	end
end

function mf_registry:_validatePriority(priority, ownerId, slot)
	if priority == nil then
		return true
	end
	if type(priority) ~= "number" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.priority must be a number for %s %s",
			ownerId, slot)
		return false
	end
	return true
end

function mf_registry:_resolveUpgradeConfigForPawn(mechConfig, pilotConfig)
	if mechConfig and pilotConfig then
		local mechPriority = mechConfig.priority
		local pilotPriority = pilotConfig.priority
		-- Lower priority value wins
		if mechPriority < pilotPriority then
			return mechConfig
		end
		if pilotPriority < mechPriority then
			return pilotConfig
		end
		-- Equal priority - prefer pilot
		return pilotConfig
	end
	if mechConfig then
		return mechConfig
	end
	return pilotConfig
end

function mf_registry:_validateTooltip(tooltip, ownerId, slot)
	if tooltip == nil then
		return true
	end
	local tooltipType = type(tooltip)
	if tooltipType ~= "string" and tooltipType ~= "function" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: tooltip must be a string, text id, or function for %s %s",
			ownerId, slot)
		return false
	end
	if tooltipType == "string" and tooltip == "" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: tooltip must be non-empty when set for %s %s",
			ownerId, slot)
		return false
	end
	return true
end

function mf_registry:_registerUpgrade(slot, options, ownerField, storeByOwnerId, defaultPriority)
	if not utils.isValidUpgradeSlot(slot) then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: slot must be mech_forge.VANILLA_UPGRADES.HEALTH or .MOVE, got %s",
			tostring(slot))
		return false
	end

	local ownerId = options[ownerField]
	if type(ownerId) ~= "string" or ownerId == "" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.%s must be a non-empty string for slot %s",
			ownerField, slot)
		return false
	end

	local name = options.name
	local tooltip = options.tooltip
	local onPowered = options.onPowered
	local onUnpowered = options.onUnpowered
	local onCoreChanged = options.onCoreChanged
	local removeUpgrade = options.removeUpgrade == true
	local numCores = options.numCores
	local priority = options.priority

	if not self:_validatePriority(priority, ownerId, slot) then
		return false
	end
	if priority == nil then
		priority = defaultPriority
	end

	if removeUpgrade then
		if not self:_validateName(name, true, ownerId, slot) then
			return false
		end
		self:_warnRemoveUpgradeIgnoredOptions(ownerId, slot, options)
		onPowered = nil
		onUnpowered = nil
		onCoreChanged = nil
		numCores = 0
	else
		if not self:_validateName(name, false, ownerId, slot) then
			return false
		end
		if not self:_validateUpgradeCallbacks(ownerId, slot, onPowered, onUnpowered, onCoreChanged) then
			return false
		end

		if numCores ~= nil then
			if type(numCores) ~= "number" or numCores ~= math.floor(numCores) or numCores <= 1 then
				logger.logError(SUBMODULE,
					"registerMechUpgrade: numCores must be an integer greater than 1 when set for %s %s",
					ownerId, slot)
				return false
			end
		else
			numCores = 1
		end
	end

	if not self:_validateTooltip(tooltip, ownerId, slot) then
		return false
	end

	local entry = storeByOwnerId[ownerId]
	if not entry then
		entry = {}
		storeByOwnerId[ownerId] = entry
	end
	if entry[slot] ~= nil then
		logger.logWarn(SUBMODULE, "registerMechUpgrade: overwriting existing %s upgrade for %s", slot, ownerId)
	end

	entry[slot] = {
		name = name,
		tooltip = tooltip,
		coreSlots = numCores,
		priority = priority,
		removeUpgrade = removeUpgrade,
		compensateVanillaBonus = options.compensateVanillaBonus,
		onPowered = onPowered,
		onUnpowered = onUnpowered,
		onCoreChanged = onCoreChanged,
	}
	logger.logInfo(SUBMODULE, "Registered MechFORGE %s upgrade for %s", slot, ownerId)
	return true
end

-- registerMechUpgrade(slot, options)
-- options.mechType or options.pilotId — exactly one required
function mf_registry:registerMechUpgrade(slot, options)
	if type(options) ~= "table" then
		logger.logError(SUBMODULE, "registerMechUpgrade: options must be a table for slot %s", slot)
		return false
	end

	local mechType = options.mechType
	local pilotId = options.pilotId
	local hasMechType = type(mechType) == "string" and mechType ~= ""
	local hasPilotId = type(pilotId) == "string" and pilotId ~= ""

	if hasMechType and hasPilotId then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: set options.mechType or options.pilotId, not both, for slot %s",
			slot)
		return false
	end
	if not hasMechType and not hasPilotId then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.mechType or options.pilotId is required for slot %s",
			slot)
		return false
	end

	if hasPilotId then
		return self:_registerUpgrade(slot, options, "pilotId", self._byPilotId,
			mech_forge.DEFAULT_PILOT_UPGRADE_PRIORITY)
	end
	return self:_registerUpgrade(slot, options, "mechType", self._byMechType,
		mech_forge.DEFAULT_MECH_UPGRADE_PRIORITY)
end

function mf_registry:getUpgradeConfigForPawn(pawn, slot)
	if not utils.isValidUpgradeSlot(slot) then
		return nil
	end

	local mechType = utils.getMechType(pawn)
	local pilotId = utils.getPilotId(pawn)

	local mechConfig = nil
	if mechType and mechType ~= "" then
		mechConfig = self:getCustomMechUpgradeConfig(mechType, slot)
	end

	local pilotConfig = nil
	if pilotId and pilotId ~= "" then
		local pilotEntry = self._byPilotId[pilotId]
		if pilotEntry then
			pilotConfig = pilotEntry[slot]
		end
	end

	return self:_resolveUpgradeConfigForPawn(mechConfig, pilotConfig)
end

-- Returns only the custom upgrade configs or nil if no custom upgrades are registered
function mf_registry:getCustomMechUpgradeConfigs(mechType)
	if type(mechType) ~= "string" then
		return nil
	end
	return self._byMechType[mechType]
end

-- Returns nil if slot does not have a custom upgrade
function mf_registry:getCustomMechUpgradeConfig(mechType, slot)
	if not utils.isValidUpgradeSlot(slot) then
		return nil
	end
	local entry = self:getCustomMechUpgradeConfigs(mechType)
	if not entry then
		return nil
	end
	return entry[slot]
end

function mf_registry:getCustomPilotUpgradeConfigs(pilotId)
	if type(pilotId) ~= "string" then
		return nil
	end
	return self._byPilotId[pilotId]
end

function mf_registry:getCustomPilotUpgradeConfig(pilotId, slot)
	if not utils.isValidUpgradeSlot(slot) then
		return nil
	end
	local entry = self:getCustomPilotUpgradeConfigs(pilotId)
	if not entry then
		return nil
	end
	return entry[slot]
end

function mf_registry:hasCustomMechUpgrades(mechType)
	return self:getCustomMechUpgradeConfigs(mechType) ~= nil
end

function mf_registry:hasCustomMechUpgrade(mechType, slot)
	return self:getCustomMechUpgradeConfig(mechType, slot) ~= nil
end

function mf_registry:hasCustomPilotUpgrades(pilotId)
	return self:getCustomPilotUpgradeConfigs(pilotId) ~= nil
end

function mf_registry:hasCustomPilotUpgrade(pilotId, slot)
	return self:getCustomPilotUpgradeConfig(pilotId, slot) ~= nil
end

function mf_registry:listMechsWithCustomUpgrades()
	local result = {}
	for mechType, _ in pairs(self._byMechType) do
		table.insert(result, mechType)
	end
	return result
end

function mf_registry:listPilotsWithCustomUpgrades()
	local result = {}
	for pilotId, _ in pairs(self._byPilotId) do
		table.insert(result, pilotId)
	end
	return result
end

return mf_registry
