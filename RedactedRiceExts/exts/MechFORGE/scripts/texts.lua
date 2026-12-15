-- Hover tooltips for innate Health/Move reactor slots on the mech upgrade screen.

local mf_texts = {}

local registry = mech_forge._subobjects.registry
local utils = mech_forge._subobjects.utils

mf_texts._logger = memhack.logger
mf_texts._submodule = mf_texts._logger.register(
	"MechFORGE",
	"Texts",
	mech_forge.DEBUG.TEXTS and mech_forge.DEBUG.ENABLED
)
mf_texts._notEnoughPowerDefaultText = "Requires $1 power!"

mf_texts.STATS_BASE_TEXT = {
	Stats_Base_Health = mech_forge.VANILLA_UPGRADES.HEALTH,
	Stats_Base_Move = mech_forge.VANILLA_UPGRADES.MOVE,
}

mf_texts.STATS_UPGRADE_TEXT = {
	Stats_Health_Upgrade = mech_forge.VANILLA_UPGRADES.HEALTH,
	Stats_Move_Upgrade = mech_forge.VANILLA_UPGRADES.MOVE,
}

-- Tracks last hovered upgrade slot so we can tell which it was clicked on for the
-- not enough power text
mf_texts._trackedInnateSlot = {}

function mf_texts:_vanillaBonusForSlot(slot)
	if slot == mech_forge.VANILLA_UPGRADES.MOVE then
		return mech_forge.VANILLA_BONUSES.MOVE
	end
	return mech_forge.VANILLA_BONUSES.HEALTH
end

-- Shown when hovering over stat upgrade to hide the hacking we do under
-- the hood to remove the vanilla bonus
function mf_texts:_upgradeCombinedStatForSlot(pawn, slot)
	local value
	if slot == mech_forge.VANILLA_UPGRADES.MOVE then
		value = pawn:GetRawMoveSpeed()
	else
		value = pawn:GetMaxBaseHealth()
	end

	if utils.isMechUpgradePowered(pawn, slot) then
		value = value + self:_vanillaBonusForSlot(slot)
	end
	return value
end

function mf_texts:_getCustomUpgradeConfig(pawn, slot)
	if not pawn then
		return nil
	end
	return registry:getUpgradeConfigForPawn(pawn, slot)
end

function mf_texts:_getUpgradeMenuPawn()
	if not Game then
		return nil
	end
	return Game:GetUpgradeSelectedPawn()
end

function mf_texts:_appliesVanillaBonusOverride(pawn, slot)
	local config = self:_getCustomUpgradeConfig(pawn, slot)
	return config and config.coreSlots > 0 and config.compensateVanillaBonus ~= false
end

function mf_texts:_getVanillaInnateLabelTextId(slot)
	if slot == mech_forge.VANILLA_UPGRADES.MOVE then
		return "Upgrade_MoveLabel"
	end
	return "Upgrade_HealthLabel"
end

-- modApi label override. Nil keeps the vanilla hangar string
function mf_texts:_getUpgradeLabelOverrideForSlot(pawn, slot)
	local config = self:_getCustomUpgradeConfig(pawn, slot)
	if not config or not config.name then
		return nil
	end
	return utils.resolveText(config.name, pawn)
end

function mf_texts:_getInnateSlotTooltipTitle(pawn, slot)
	local config = self:_getCustomUpgradeConfig(pawn, slot)
	if not config then
		return nil
	end
	if config.name then
		return utils.resolveText(config.name, pawn)
	end
	return GetVanillaText(self:_getVanillaInnateLabelTextId(slot))
end

function mf_texts:_getCustomUpgradeTooltip(pawn, slot)
	local config = self:_getCustomUpgradeConfig(pawn, slot)
	if not config or not config.tooltip then
		return nil
	end
	return self._utils.resolveText(config.tooltip, pawn)
end

function mf_texts:_isInnateSlotTooltipActive(slot)
	if not self._isUpgradeMenuOpen() then
		return false
	end
	local config = self:_getCustomUpgradeConfig(self:_getUpgradeMenuPawn(), slot)
	return config ~= nil and config.tooltip ~= nil
end

function mf_texts:_trackInnateSlotFromTooltip(boxName, slot)
	local hitbox = InGameToolTip.getUiBox(boxName)
	if hitbox and hitbox.hovered then
		self._trackedInnateSlot[slot] = true
	else
		self._trackedInnateSlot[slot] = nil
	end
end

function mf_texts._isUpgradeMenuOpen()
	return Game and Game:IsUpgradeMenuOpen()
end

function mf_texts:_getNoPowerTextForTrackedInnateSlot(pawn, r1)
	if not pawn then
		return GetVanillaText(self._notEnoughPowerDefaultText, r1)
	end

	for slot, _ in pairs(self._trackedInnateSlot) do
		local config = registry:getUpgradeConfigForPawn(pawn, slot)
		if config and config.coreSlots > 0 then
			return GetVanillaText(self._notEnoughPowerDefaultText, tostring(config.coreSlots))
		end
	end
	return GetVanillaText(self._notEnoughPowerDefaultText, r1)
end

function mf_texts:_blankStatUpgradeText(pawn, slot, text, r1, r2, r3)
	-- If we aren't overrriding this slot, return original text
	if not pawn or not self:_appliesVanillaBonusOverride(pawn, slot) then
		return GetVanillaText(text, r1, r2, r3)
	end
	return ""
end

function mf_texts:_getCombinedStatText(pawn, slot, text, r1, r2, r3)
	if not self:_appliesVanillaBonusOverride(pawn, slot) then
		return GetVanillaText(text, r1, r2, r3)
	end
	local value = self:_upgradeCombinedStatForSlot(pawn, slot)
	-- Use vanilla version to avoid infinite recursion
	return GetVanillaText(text, value)
end

function mf_texts:_registerTexts()
	modApi:setText("Upgrade_HealthLabel", memhack.getTextWrappers.basedOnSelectedPawn(function(pawn)
		return self:_getUpgradeLabelOverrideForSlot(pawn, mech_forge.VANILLA_UPGRADES.HEALTH)
	end))

	modApi:setText("Upgrade_MoveLabel", memhack.getTextWrappers.basedOnSelectedPawn(function(pawn)
		return self:_getUpgradeLabelOverrideForSlot(pawn, mech_forge.VANILLA_UPGRADES.MOVE)
	end))

	-- There are two versions but this is the one called for the mech upgrades. I think
	-- the other one might not be used?
	modApi:setText("Upgrade_NoPower", memhack.getTextWrappers.basedOnSelectedPawn(function(pawn, id, r1)
		return self:_getNoPowerTextForTrackedInnateSlot(pawn, r1)
	end))

	for textId, slot in pairs(self.STATS_UPGRADE_TEXT) do
		modApi:setText(textId, memhack.getTextWrappers.basedOnSelectedPawn(function(pawn, id, r1, r2, r3)
			return self:_blankStatUpgradeText(pawn, slot, id, r1, r2, r3)
		end))
	end

	for textId, slot in pairs(self.STATS_BASE_TEXT) do
		modApi:setText(textId, memhack.getTextWrappers.basedOnSelectedPawn(function(pawn, id, r1, r2, r3)
			return self:_getCombinedStatText(pawn, slot, id, r1, r2, r3)
		end))
	end
end

function mf_texts:_registerReactorBoxDefs()
	-- vanilla images.lua has these boxes commented out for some reason
	-- Add them back in for the tooltips box api
	local slotSize = Point(122, 32)
	InGameToolTip.registerBox("upgrade_health_button", Point(0, 0), slotSize)
	InGameToolTip.registerBox("upgrade_movement_button", Point(0, 0), slotSize)
end

-- Vanilla innate rows are 122x32. Overlay inset +1 top/left; width 121 matches hover art.
local INNATE_SLOT_HITBOX_ADJUST = { top = 1, left = 1 }

function mf_texts:_registerReactorSlotTooltip(boxName, loc, slot)
	InGameToolTip.forBox(boxName, loc, {
		static = true,
		hitboxAdjust = INNATE_SLOT_HITBOX_ADJUST,
		isActive = function()
			return self:_isInnateSlotTooltipActive(slot)
		end,
		getContent = function()
			local pawn = self:_getUpgradeMenuPawn()
			self:_trackInnateSlotFromTooltip(boxName, slot)
			return self:_getInnateSlotTooltipTitle(pawn, slot),
					self:_getCustomUpgradeTooltip(pawn, slot)
		end,
	})
end

function mf_texts:_registerReactorSlotTooltips()
	self:_registerReactorSlotTooltip(
			"upgrade_health_button", "upgrade_health_loc", mech_forge.VANILLA_UPGRADES.HEALTH)
	self:_registerReactorSlotTooltip(
			"upgrade_movement_button", "upgrade_movement_loc", mech_forge.VANILLA_UPGRADES.MOVE)
end

function mf_texts:init()
	self._logger.logInfo(self._submodule, "init")
	self._registry = mech_forge._subobjects.registry
	self._utils = mech_forge._subobjects.utils

	self:_registerTexts()
	self:_registerReactorBoxDefs()
	self:_registerReactorSlotTooltips()
end

return mf_texts
