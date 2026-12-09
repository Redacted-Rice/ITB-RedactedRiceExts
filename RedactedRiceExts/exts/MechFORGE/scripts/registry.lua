-- Mech Upgrade Registration Module
-- For registering custom mech upgrades for specific mech types

local mf_registry = {}

local logger = memhack.logger
local SUBMODULE = logger.register("MechFORGE", "Registry", mech_forge.DEBUG.REGISTRY and mech_forge.DEBUG.ENABLED)
local utils = mech_forge._subobjects.utils

mf_registry._byMechType = {}

function mf_registry:_validateUpgradeCallbacks(mechType, slot, onPowered, onUnpowered, onCoreChanged)
	local hasPowered = onPowered ~= nil
	local hasUnpowered = onUnpowered ~= nil
	if hasPowered ~= hasUnpowered then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: onPowered and onUnpowered must both be set or both omitted for %s %s",
			mechType, slot)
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
				callback.name, mechType, slot)
			return false
		end
	end
	return true
end

function mf_registry:_validateName(name, allowedEmpty, mechType, slot)
	local nameType = type(name)
	if name == nil then
		if allowedEmpty then
			return true
		end
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.name is required for %s %s",
			mechType, slot)
		return false
	end
	if nameType == "string" then
		if name == "" then
			logger.logError(SUBMODULE,
				"registerMechUpgrade: options.name must be non-empty for %s %s",
				mechType, slot)
			return false
		end
	elseif nameType ~= "function" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.name must be a non-empty string or function for %s %s",
			mechType, slot)
		return false
	end
	return true
end

function mf_registry:_warnRemoveUpgradeIgnoredOptions(mechType, slot, options)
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
			table.concat(ignored, ", "), mechType, slot)
	end
end

-- Adds a custom upgrade to the mech in place of the given slot.
-- registerMechUpgrade(slot, options)
-- See wiki or user guide for options supported/required
function mf_registry:registerMechUpgrade(slot, options)
	if not utils.isValidUpgradeSlot(slot) then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: slot must be mech_forge.VANILLA_UPGRADES.HEALTH or .MOVE, got %s",
			tostring(slot))
		return false
	end

	if type(options) ~= "table" then
		logger.logError(SUBMODULE, "registerMechUpgrade: options must be a table for slot %s", slot)
		return false
	end

	local mechType = options.mechType
	if type(mechType) ~= "string" or mechType == "" then
		logger.logError(SUBMODULE,
			"registerMechUpgrade: options.mechType must be a non-empty string for slot %s",
			slot)
		return false
	end

	local name = options.name
	local tooltip = options.tooltip
	local onPowered = options.onPowered
	local onUnpowered = options.onUnpowered
	local onCoreChanged = options.onCoreChanged
	local removeUpgrade = options.removeUpgrade == true
	local numCores = options.numCores

	if removeUpgrade then
		if not self:_validateName(name, true, mechType, slot) then
			return false
		end
		self:_warnRemoveUpgradeIgnoredOptions(mechType, slot, options)
		onPowered = nil
		onUnpowered = nil
		onCoreChanged = nil
		numCores = 0
	else
		if not self:_validateName(name, false, mechType, slot) then
			return false
		end
		if not self:_validateUpgradeCallbacks(mechType, slot, onPowered, onUnpowered, onCoreChanged) then
			return false
		end

		if numCores ~= nil then
			if type(numCores) ~= "number" or numCores ~= math.floor(numCores) or numCores <= 1 then
				logger.logError(SUBMODULE,
					"registerMechUpgrade: numCores must be an integer greater than 1 when set for %s %s",
					mechType, slot)
				return false
			end
		else
			numCores = 1
		end
	end

	local entry = self._byMechType[mechType]
	if not entry then
		entry = {}
		self._byMechType[mechType] = entry
	end
	if entry[slot] ~= nil then
		logger.logWarn(SUBMODULE, "registerMechUpgrade: overwriting existing %s upgrade for %s", slot, mechType)
	end
	if tooltip ~= nil then
		local tooltipType = type(tooltip)
		if tooltipType ~= "string" and tooltipType ~= "function" then
			logger.logError(SUBMODULE,
				"registerMechUpgrade: tooltip must be a string, text id, or function for %s %s",
				mechType, slot)
			return false
		end
		if tooltipType == "string" and tooltip == "" then
			logger.logError(SUBMODULE,
				"registerMechUpgrade: tooltip must be non-empty when set for %s %s",
				mechType, slot)
			return false
		end
	end

	entry[slot] = {
		name = name,
		tooltip = tooltip,
		coreSlots = numCores,
		removeUpgrade = removeUpgrade,
		onPowered = onPowered,
		onUnpowered = onUnpowered,
		onCoreChanged = onCoreChanged,
	}
	logger.logInfo(SUBMODULE, "Registered MechFORGE %s upgrade for %s", slot, mechType)
	return true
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

function mf_registry:hasCustomMechUpgrades(mechType)
	return self:getCustomMechUpgradeConfigs(mechType) ~= nil
end

function mf_registry:hasCustomMechUpgrade(mechType, slot)
	return self:getCustomMechUpgradeConfig(mechType, slot) ~= nil
end

function mf_registry:listMechsWithCustomUpgrades()
	local result = {}
	for mechType, _ in pairs(self._byMechType) do
		table.insert(result, mechType)
	end
	return result
end

return mf_registry