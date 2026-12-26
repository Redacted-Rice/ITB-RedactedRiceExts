local logger = memhack.logger
local DEBUGGING = memhack.DEBUG.STRUCTS and memhack.DEBUG.ENABLED	
local SUBMODULE = logger.register("Memhack", "PilotLvlUpSkill", DEBUGGING)

local PilotLvlUpSkill = memhack.structManager:define("PilotLvlUpSkill", {
	-- This is the main value used to determine skill effect in game. Note that the + move, hp, & cores
	-- skills use the bonus values below instead
	id = { offset = 0x0, type = "struct", subType = "ItBString" },
	-- Displayed in the small box in UI
	shortName = { offset = 0x18, type = "struct", subType = "ItBString" },
	-- Displayed when hovering over skill
	fullName = { offset = 0x30, type = "struct", subType = "ItBString" },
	-- Displayed when hovering over skill
	description = { offset = 0x48, type = "struct", subType = "ItBString" },
	-- Hide getters/setters so we can define public ones that track what was set
	-- vs what we need to put in memory for these to combine correctly
	-- For cores and grid bonus. Multiple health and move are handled by game already
	-- but treat it the same for consistency and so other things can override if
	-- desired (e.g. virtual skills in cplus_plus_ex)
	healthBonus = { offset = 0x60, type = "int", hideGetter = true, hideSetter = true},
	coresBonus = { offset = 0x64, type = "int", hideGetter = true, hideSetter = true},
	gridBonus = { offset = 0x68, type = "int", hideGetter = true, hideSetter = true},
	moveBonus = { offset = 0x6C, type = "int", hideGetter = true, hideSetter = true},
	-- Value used in save file. Does not directly change effect. ID does this
	-- Valid values are between 0-13. Other values will be saved but are clamped
	-- to this range before the onGameEntered event is fired
	saveVal = { offset = 0x70, type = "int"},
})

local itbStrGetterName = memhack.structs.ItBString.makeItBStringGetterName

-- State definition used for tracking changes to skills via hooks
PilotLvlUpSkill.stateDefinition = {
	id = itbStrGetterName("id"),
	shortName = itbStrGetterName("shortName"),
	fullName = itbStrGetterName("fullName"),
	description = itbStrGetterName("description"),
	-- Note we use the default public getter for grid & cores because we implement those to
	-- behave as someone would expect them to without having to deal with the combining
	"healthBonus", "coresBonus", "gridBonus", "moveBonus", "saveVal"
}

local selfSetter = memhack.structManager:makeStdSelfSetterName()
local methodGen = memhack.structManager._methodGeneration
local genItBStrGetSetWrappers = memhack.structs.ItBString.makeItBStringGetSetWrappers

-- Convinience wrappers for lvl up skills ItBStrings
-- id are meant to stay as the text keys in memory
genItBStrGetSetWrappers(PilotLvlUpSkill, "id", true)
genItBStrGetSetWrappers(PilotLvlUpSkill, "shortName")
genItBStrGetSetWrappers(PilotLvlUpSkill, "fullName")
genItBStrGetSetWrappers(PilotLvlUpSkill, "description")

-- Add convenience parent getter methods
methodGen.makeParentGetterWrapper(PilotLvlUpSkill, "Pilot")
methodGen.makeParentGetterWrapper(PilotLvlUpSkill, "PilotLvlUpSkillsArray")

-- Create public getters/setters for cores/grid that handle set value tracking
-- The raw memory getters/setters are hidden (prefixed with _) by the struct definition
-- and will be set by combineBonuses

-- Public getters return set values from state tracker
function PilotLvlUpSkill:getHealthBonus()
	local result = memhack.stateTracker:getSkillSetValue(self, "healthBonus")
	return result
end

function PilotLvlUpSkill:getCoresBonus()
	local result = memhack.stateTracker:getSkillSetValue(self, "coresBonus")
	return result
end

function PilotLvlUpSkill:getGridBonus()
	local result = memhack.stateTracker:getSkillSetValue(self, "gridBonus")
	return result
end

function PilotLvlUpSkill:getMoveBonus()
	local result = memhack.stateTracker:getSkillSetValue(self, "moveBonus")
	return result
end

-- Public setters track set values and trigger combining
function PilotLvlUpSkill:setHealthBonus(value)
	-- Store new set value
	memhack.stateTracker:setSkillSetValue(self, "healthBonus", value)

	-- Trigger combining logic on parent pilot
	local pilot = self:getParentPilot()
	if pilot then
		-- combine will set memory values
		pilot:_combineBonuses()
	else
		self:_setHealthBonus(value)
	end
end

function PilotLvlUpSkill:setCoresBonus(value)
	-- Store new set value
	memhack.stateTracker:setSkillSetValue(self, "coresBonus", value)

	-- Trigger combining logic on parent pilot
	local pilot = self:getParentPilot()
	if pilot then
		-- Trigger combining logic on parent pilot which will set the memory
		-- values appropriately
		pilot:_combineBonuses()
	else
		self:_setCoresBonus(value)
	end
end

function PilotLvlUpSkill:setGridBonus(value)
	-- Store new set value
	memhack.stateTracker:setSkillSetValue(self, "gridBonus", value)

	-- Trigger combining logic on parent pilot which will set the memory
	-- values appropriately
	local pilot = self:getParentPilot()
	if pilot then
		-- combine will set memory values
		pilot:_combineBonuses()
	else
		self:_setGridBonus(value)
	end
end

function PilotLvlUpSkill:setMoveBonus(value)
	-- Store new set value
	memhack.stateTracker:setSkillSetValue(self, "moveBonus", value)

	-- Trigger combining logic on parent pilot which will set the memory
	-- values appropriately
	local pilot = self:getParentPilot()
	if pilot then
		-- Trigger combining logic on parent pilot which will set the memory
		-- values appropriately
		pilot:_combineBonuses()
	else
		self:_setMoveBonus(value)
	end
end
-- Wrap setters to trigger skill changed hooks on change
-- For ItBString fields, pass nil for setterName and custom getter name as 6th arg
local defaultSetter = nil -- Means use default name convention for setter
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "id", memhack.hooks, "firePilotLvlUpSkillChangedHooks", defaultSetter, itbStrGetterName("id"))
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "shortName", memhack.hooks, "firePilotLvlUpSkillChangedHooks", defaultSetter, itbStrGetterName("shortName"))
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "fullName", memhack.hooks, "firePilotLvlUpSkillChangedHooks", defaultSetter, itbStrGetterName("fullName"))
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "description", memhack.hooks, "firePilotLvlUpSkillChangedHooks", defaultSetter, itbStrGetterName("description"))
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "healthBonus", memhack.hooks, "firePilotLvlUpSkillChangedHooks")
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "coresBonus", memhack.hooks, "firePilotLvlUpSkillChangedHooks")
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "gridBonus", memhack.hooks, "firePilotLvlUpSkillChangedHooks")
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "moveBonus", memhack.hooks, "firePilotLvlUpSkillChangedHooks")
methodGen.wrapSetterToFireOnValueChange(PilotLvlUpSkill, "saveVal", memhack.hooks, "firePilotLvlUpSkillChangedHooks")

if DEBUGGING then
	local function describeSaveValWriteContext(skill)
		local pilot = skill:getParentPilot()
		local pilotId = pilot and pilot:getIdStr() or "<no pilot>"
		local addr = pilot and pilot._address or nil
		local slot = "?"
		if pilot then
			local lvlUpSkills = pilot:getLvlUpSkills()
			if lvlUpSkills:getSkill1() == skill then
				slot = "1"
			elseif lvlUpSkills:getSkill2() == skill then
				slot = "2"
			end
		end
		local skillId = skill:getIdStr() or "<nil>"
		return pilotId, slot, skillId, addr
	end

	local function wrapSaveValSetterForLogging(setterName, noFire)
		local inner = PilotLvlUpSkill[setterName]
		if not inner then
			logger.logError(SUBMODULE, "wrapSaveValSetterForLogging: %s not found", setterName)
			return
		end

		PilotLvlUpSkill[setterName] = function(self, newVal)
			local oldVal = self:getSaveVal()
			inner(self, newVal)
			if newVal ~= oldVal then
				local pilotId, slot, skillId, addr = describeSaveValWriteContext(self)
				logger.logInfo(SUBMODULE,
						"saveVal write%s: %s @%s slot %s %s %d -> %d",
						noFire and " (noFire)" or "", pilotId, tostring(addr), slot, skillId, oldVal, newVal)
			end
		end
	end

	-- Log all saveVal writes, including UID minting via _setSaveVal_noFire.
	wrapSaveValSetterForLogging("_setSaveVal_noFire", true)
	wrapSaveValSetterForLogging("setSaveVal", false)
end

-- generate full setter that triggers on change of any value
PilotLvlUpSkill[selfSetter] = methodGen.generateStructSetterToFireOnAnyValueChange(
		memhack.hooks, "firePilotLvlUpSkillChangedHooks", PilotLvlUpSkill.stateDefinition)
