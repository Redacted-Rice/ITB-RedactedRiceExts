local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Pilot", memhack.DEBUG.ENABLED)

-- Validation function for ItBString structures
-- Note this has to be local as we don't have the ItBString table yet. We can access it later
-- via validate as well
local function validatePilot(pilot)
	-- Check the id is a valid string and is in _G like all pilots should be
	local id = pilot:getIdStr()
	if not id then
		return false, "Pilot ID is nil"
	end
	local pilotTable = _G[id]
	if not pilotTable then
		return false, string.format("Pilot table for ID %s not found", id)
	end

	-- Check that the value in _G is in fact a pilot table
	if type(pilotTable) ~= "table" then
		return false, string.format("Pilot table for ID %s is not a table (type: %s)", id, type(pilotTable))
	end
	if _G.Pilot and getmetatable(pilotTable) ~= _G.Pilot then
		return false, string.format("Pilot table for ID %s does not have _G.Pilot as metatable", id)
	end

	-- To guard against places where ID is used, also check some secondary fields
	local personalityStr = pilot:getPersonalityStr()
	-- Personality should never be nil but just in case
	if pilotTable.Personality == nil then
		if personalityStr ~= "" then
			return false, string.format("Pilot %s has Personality '%s' but pilot table has no Personality member", id, personalityStr)
		end
	elseif personalityStr ~= pilotTable.Personality then
		return false, string.format("Pilot %s Personality mismatch: struct has '%s' but pilot table has '%s'",
				id, personalityStr, pilotTable.Personality)
	end

	--[[Sex doesn't work either... Aparantly the coorp pilots sex changes each
	-- time you relaunch the game
	local sex = pilot:getSex()
	-- Check sex as well. Should also never be nil
	if pilotTable.Sex == nil then
		return false, string.format("Pilot %d has no Sex member", id, sex)
	elseif sex ~= pilotTable.Sex then
		return false, string.format("Pilot %s Sex mismatch: struct has '%d' but pilot table has '%d'",
				id, sex, pilotTable.Sex)
	end]]
	return true
end

-- TODO: consider adding a max length for name - 14 for this
local Pilot = memhack.structManager:define("Pilot", {
	-- Engine resource cache node pointers (not SDL surfaces)
	portraitBase = { offset = 0x4, type = "pointer" },
	portraitDamaged = { offset = 0x8, type = "pointer" },
	portraitBlink = { offset = 0xC, type = "pointer" },
	portraitGlare = { offset = 0x10, type = "pointer" },
	name = { offset = 0x14, type = "struct", subType = "ItBString" },
	xp = { offset = 0x30, type = "int", hideSetter = true},
	levelUpXp = { offset = 0x34, type = "int", hideSetter = true},
	level = { offset = 0x5C, type = "int", hideSetter = true},
	skill = { offset = 0x60, type = "struct", subType = "ItBString" },
	id = { offset = 0x78, type = "struct", subType = "ItBString" },
	personality = { offset = 0x94, type = "struct", subType = "ItBString", hideSetter = true},  -- used for validation
	sex = { offset = 0xC8, type = "int", hideSetter = true }, -- used for validation
	lvlUpSkills = { offset = 0xCC, type = "pointer", subType = "PilotLvlUpSkillsArray"},
	-- Innate pilot skill power core list (std::vector<int>), same role as weapon PowerList
	power = { offset = 0x24C, type = "struct", subType = "IntVector", noSetter = true },
	prevTimelines = { offset = 0x27C, type = "int" },
}, validatePilot)
-- Vtables don't match :(
-- For now, don't validate
-- GoG: 0x004320d4
-- Steam: 0x00435dcc

local itbStrGetterName = memhack.structs.ItBString.makeItBStringGetterName
local function ptrGetterName(fieldName)
	return memhack.structManager:makeStdPtrGetterName(fieldName)
end

local function ptrSetterFn(fieldName)
	local setterName = memhack.structManager:makeStdPtrSetterName(fieldName)
	return function(self, value)
		return self[setterName](self, value)
	end
end

-- State definition used for tracking changes to pilots via hooks
Pilot.stateDefinition = {
	portraitBase = ptrGetterName("portraitBase"),
	portraitDamaged = ptrGetterName("portraitDamaged"),
	portraitBlink = ptrGetterName("portraitBlink"),
	portraitGlare = ptrGetterName("portraitGlare"),
	name = itbStrGetterName("name"),
	"xp", "levelUpXp", "level",
	skill = itbStrGetterName("skill"),
	id = itbStrGetterName("id"),
	personality = itbStrGetterName("personality"),
	"sex",
	-- lvl up skills specifically excluded - separate trigger for that
	power = "getPowerList",
	"prevTimelines",
}

local selfSetter = memhack.structManager:makeStdSelfSetterName()
local methodGen = memhack.structManager._methodGeneration
local genItBStrGetSetWrappers = memhack.structs.ItBString.makeItBStringGetSetWrappers

-- Auto inject parent references into struct getter already defined
-- No setters defined for the skills array
-- Leave the ptr getters/setters alone
methodGen.wrapGetterToPreserveParent(Pilot, "getLvlUpSkills")

-- Convinience getter and setters for pilot ItBStrings
genItBStrGetSetWrappers(Pilot, "name")
-- Innate skill id strings (Extra_XP, etc.) are text keys but must stay as ids in memory
genItBStrGetSetWrappers(Pilot, "skill", true)
-- Pilot id must match _G pilot table keys
genItBStrGetSetWrappers(Pilot, "id", true)
genItBStrGetSetWrappers(Pilot, "personality")

-- Innate skill power cores (1-indexed lua list). Does not grow the vector.
-- List elements use memhack.CORE_TYPE_* values.
function Pilot:getPowerList()
	local vec = self:getPower()
	if not vec then
		return nil
	end
	return vec:getList()
end

function Pilot:setPowerListSlot(slotIndex, value)
	local vec = self:getPower()
	if not vec then
		return false
	end
	return vec:setAt(slotIndex, value)
end

-- values: memhack.CORE_TYPE_* list; size must match live vector.
function Pilot:setPowerList(values)
	local vec = self:getPower()
	if not vec then
		return false
	end
	return vec:setList(values)
end

Pilot._calculateLevelUpXp = function(level)
	local result = (level + 1) * 25
	return result
end

function Pilot:_applyLevelChange(newLevel, previousLevel, previousXp, previousLevelUpXp)
	local newLevelUpXp = self._calculateLevelUpXp(newLevel)

	self:_setXp(0)
	self:_setLevel(newLevel)
	self:_setLevelUpXp(newLevelUpXp)

	local changes = {
		level = {old = previousLevel, new = newLevel},
		xp = {old = previousXp, new = 0},
		levelUpXp = {old = previousLevelUpXp, new = newLevelUpXp}
	}

	self:_combineBonuses()
	memhack.hooks.firePilotChangedHooks(self, changes)
end


function Pilot:levelUp()
	local previousLevel = self:getLevel()
	local newLevel = previousLevel + 1

	if newLevel <= 2 then
		local previousXp = self:getXp()
		local previousLevelUpXp = self:getLevelUpXp()
		self:_applyLevelChange(newLevel, previousLevel, previousXp, previousLevelUpXp)
	end
end

function Pilot:levelDown()
	local previousLevel = self:getLevel()
	local newLevel = previousLevel - 1

	if newLevel >= 0 then
		local previousXp = self:getXp()
		local previousLevelUpXp = self:getLevelUpXp()
		self:_applyLevelChange(newLevel, previousLevel, previousXp, previousLevelUpXp)
	end
end

function Pilot:setLevel(newLevel)
	local currentLevel = self:getLevel()

	-- Call levelUp/levelDown as appropriate
	if newLevel > currentLevel then
		for i = 1, (newLevel - currentLevel) do
			self:levelUp()
		end
	elseif newLevel < currentLevel then
		for i = 1, (currentLevel - newLevel) do
			self:levelDown()
		end
	end
end

function Pilot:setXp(newXp)
	local currentXp = self:getXp()
	local levelUpXp = self:getLevelUpXp()

	-- Check if we should level up
	if newXp >= levelUpXp then
		self:levelUp()
		return
	end

	-- Check if we should level down
	if newXp < 0 then
		self:levelDown()
		return
	end

	-- Xp change without level change
	if newXp ~= currentXp then
		self:_setXp(newXp)
		local changes = {xp = {old = currentXp, new = newXp}}
		-- Hook fire function automatically updates state tracker
		memhack.hooks.firePilotChangedHooks(self, changes)
	end
end

function Pilot:addXp(xpToAdd)
	self:setXp(self:getXp() + xpToAdd)
end

-- Get the pawn ID (0-2) for this pilot if piloting a mech, nil otherwise
function Pilot:getPawnId()
	if not Game then return nil end

	local pilotAddr = self:getAddress()
	for pawnId = 0, 2 do
		local pawn = Game:GetPawn(pawnId)
		if pawn then
			local pawnPilot = pawn:GetPilot()
			if pawnPilot and pawnPilot:getAddress() == pilotAddr then
				return pawnId
			end
		end
	end
	return nil
end

-- Check if this pilot is currently piloting a mech
function Pilot:isPiloting()
	return self:getPawnId() ~= nil
end

function Pilot._findPortraitPaths(pilotId)
	local def = pilotId and _G[pilotId]
	local portraitField = def and def.Portrait
	local portraitPath
	if portraitField and portraitField ~= "" then
		portraitPath = "portraits/" .. portraitField
	elseif memhack.helpers.isAdvancedPilot(pilotId) then
		portraitPath = "advanced/portraits/pilots/" .. pilotId
	else
		portraitPath = "portraits/pilots/" .. pilotId
	end
	return {
		base = portraitPath .. ".png",
		damaged = portraitPath .. "_2.png",
		blink = portraitPath .. "_blink.png",
		glare = portraitPath .. "_glare.png",
	}
end

function Pilot._lookupPortraitPtrs(pilotId)
	local spec = Pilot._findPortraitPaths(pilotId)
	local base = memhack.helpers.lookupResourcePtr(spec.base)
	if not memhack.helpers.resourceFound(base) then
		logger.logWarn(SUBMODULE, "_lookupPortraitPtrs(%q) failed: base portrait not found", pilotId)
		return nil
	end

	return {
		base = base,
		damaged = memhack.helpers.lookupResourcePtr(spec.damaged),
		blink = memhack.helpers.lookupResourcePtr(spec.blink),
		glare = memhack.helpers.lookupResourcePtr(spec.glare),
	}
end

-- Set live portrait cache pointers from a pilot id (e.g. "Pilot_Rust").
function Pilot:setPortraits(pilotId)
	if not pilotId or pilotId == "" then
		return false
	end

	local pilotDef = _G[pilotId]
	if type(pilotDef) ~= "table" then
		logger.logWarn(SUBMODULE, "setPortraits(%q) failed: pilot not in _G", pilotId)
		return false
	end

	local pointers = Pilot._lookupPortraitPtrs(pilotId)
	if not pointers then
		return false
	end

	self:setPortraitBasePtr(pointers.base)
	self:setPortraitDamagedPtr(pointers.damaged)
	self:setPortraitBlinkPtr(pointers.blink)
	self:setPortraitGlarePtr(pointers.glare)
	return true
end

-- Convenience getter for level up skill by index
-- idx is either 1 or 2 for the respective skill
-- Parent wrapping is already handled:
--   1. getLvlUpSkills() is wrapped (line 74) to inject {Pilot = pilot} into the array
--   2. getSkill1/2() are wrapped (lines 200-201) to copy parents and add the array
--   Result: returned skill has _parent = {Pilot = pilot, PilotLvlUpSkillsArray = array}
function Pilot:getLvlUpSkill(index)
	if index == 1 then
		local result = self:getLvlUpSkills():getSkill1()
		return result
	elseif index == 2 then
		local result = self:getLvlUpSkills():getSkill2()
		return result
	else
		logger.logError(SUBMODULE, "Unexpected index %d. Should be 1 or 2", index)
		return nil
	end
end

-- Convenience setter for level up skills
-- idx is either 1 or 2 for the respective skill
-- PilotLvlUpSkill.set for other arg defs
function Pilot:setLvlUpSkill(index, structOrNewVals)
	if index == 1 then
		self:getLvlUpSkills():setSkill1(structOrNewVals)
	elseif index == 2 then
		self:getLvlUpSkills():setSkill2(structOrNewVals)
	else
		logger.logError(SUBMODULE, "Unexpected index %d. Should be 1 or 2", index)
		return
	end
end

-- Combine skill bonuses from both skills into skill1 when appropriate
-- This handles the cores and grid bonus combining based on pilot level
-- Called automatically when pilot level changes or skills are modified.
--
-- This should all be done transparently to external code. They should use
-- typical getters and setters and they should behave as you would expect if
-- they were as straight forward as health and move
--
-- Uses "Set" Values in state_tracker
-- - "Set values" are what external code sees when accessing cores/gridBonus
-- - "Memory values" are what's actually stored in game memory
-- - When pilot level >= 2 and both skills have non-zero bonuses, we combine them:
--   * Memory: skill1 gets sum, skill2 gets 0
--   * Set: both skills keep their original values
-- - This makes combining transparent to external code
-- - External code always sees and sets the "base" values
-- - Memhack handles combining automatically based on pilot level and setting
--   memory to ther correct values
function Pilot:_combineBonuses()
	local skill1 = self:getLvlUpSkill(1)
	local skill2 = self:getLvlUpSkill(2)

	if not skill1 or not skill2 then
		return
	end

	local pilotLevel = self:getLevel()

	-- Get set values for both skills. This will return default values
	-- if not yet set
	local skill1Set = memhack.stateTracker:getSkillSetValues(skill1)
	local skill2Set = memhack.stateTracker:getSkillSetValues(skill2)

	-- We use the private setters here to directly set the value in memory
	-- This prevents messing up the "set" values for the skills in state tracker

	-- multiple health and move are handled by game already so just set them
	skill1:_setHealthBonus(skill1Set.healthBonus)
	skill1:_setMoveBonus(skill1Set.moveBonus)
	skill2:_setHealthBonus(skill2Set.healthBonus)
	skill2:_setMoveBonus(skill2Set.moveBonus)

	-- If level <= 1, restore to base (set) values
	if pilotLevel <= 1 then
		-- Set memory to set values (no combining)
		skill1:_setCoresBonus(skill1Set.coresBonus)
		skill1:_setGridBonus(skill1Set.gridBonus)
		skill2:_setCoresBonus(skill2Set.coresBonus)
		skill2:_setGridBonus(skill2Set.gridBonus)
	else
		-- Level >= 2: combine bonuses when both have non-zero values

		-- Handle cores
		if skill1Set.coresBonus > 0 and skill2Set.coresBonus > 0 then
			-- Both have cores - combine into skill1, zero skill2
			skill1:_setCoresBonus(skill1Set.coresBonus + skill2Set.coresBonus)
			skill2:_setCoresBonus(0) -- not strictly needed but just in case
		else
			-- At least one is zero - use set values as-is
			skill1:_setCoresBonus(skill1Set.coresBonus)
			skill2:_setCoresBonus(skill2Set.coresBonus)
		end

		-- Handle grid (same logic as cores)
		if skill1Set.gridBonus > 0 and skill2Set.gridBonus > 0 then
			-- Both have grid - combine into skill1, zero skill2
			skill1:_setGridBonus(skill1Set.gridBonus + skill2Set.gridBonus)
			skill2:_setGridBonus(0) -- not strictly needed but just in case
		else
			-- At least one is zero - use set values as-is
			skill1:_setGridBonus(skill1Set.gridBonus)
			skill2:_setGridBonus(skill2Set.gridBonus)
		end
	end
end

-- Wrap non-custom setters to fire pilot changed hooks. Custom ones already explicitly call on change
-- For ItBString fields, pass nil for setterName and custom getter name as 6th arg
local defaultSetter = nil -- Means use default name convention for setter
methodGen.wrapSetterToFireOnValueChange(Pilot, "name", memhack.hooks, "firePilotChangedHooks", defaultSetter, itbStrGetterName("name"))
methodGen.wrapSetterToFireOnValueChange(Pilot, "skill", memhack.hooks, "firePilotChangedHooks", defaultSetter, itbStrGetterName("skill"))
methodGen.wrapSetterToFireOnValueChange(Pilot, "id", memhack.hooks, "firePilotChangedHooks", defaultSetter, itbStrGetterName("id"))
methodGen.wrapSetterToFireOnValueChange(Pilot, "prevTimelines", memhack.hooks, "firePilotChangedHooks")

-- generate full setter that triggers on change of any value
Pilot[selfSetter] = methodGen.generateStructSetterToFireOnAnyValueChange(
		memhack.hooks, "firePilotChangedHooks", Pilot.stateDefinition, {
			portraitBase = ptrSetterFn("portraitBase"),
			portraitDamaged = ptrSetterFn("portraitDamaged"),
			portraitBlink = ptrSetterFn("portraitBlink"),
			portraitGlare = ptrSetterFn("portraitGlare"),
			power = function(self, values)
				return self:setPowerList(values)
			end,
		})