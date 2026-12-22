-- Create global memhack object
memhack = memhack or {}

local path = GetParentPath(...)

-- Debug Configuration - Set to false in production
-- Controls logging for different components
memhack.DEBUG = {
	ENABLED = false,  -- Main switch for all debug logging
	HOOKS = false,    -- hooks module
	STRUCTS = false,  -- struct operations (saveVal writes)
	STATE_TRACKER = false, -- state_tracker module
	DEPLOY_ZONE_TRACKER = false, -- deploy_zone_tracker module
	SCANNER = false, -- scanner operations (very verbose)
	SKILL_CORE_SYNC = false, -- skill core bonus syncing
	CEO = false,
}

-- Shared ITB constants (mech, weapon, and pilot core slot values)
for name, value in pairs(require(path.."utils/constants")) do
	memhack[name] = value
end
-- Load logging utilities first and expose at memhack level
memhack.logger = require(path.."utils/logger")
memhack.getTextWrappers = require(path.."utils/get_text_wrappers")

-- Local reference for use in this file
local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Core", memhack.DEBUG.ENABLED)

function memhack:init(mockDll)
	-- Allow injecting a mock DLL for testing
	if mockDll then
		self.dll = mockDll
		logger.logInfo(SUBMODULE, "Loaded mock memhack dll")
	else
		try(function()
			package.loadlib(path.."memhack.dll", "luaopen_memhack")(options)
			self.dll = memhackdll
			memhackdll = nil
			logger.logInfo(SUBMODULE, "Loaded memhack dll")
		end)
		:catch(function(err)
			logger.logError(SUBMODULE, "Failed to load memhack.dll: " .. tostring(err))
		end)
	end

	-- Initialize utility modules
	self.debug = require(path.."utils/debug").init(self.dll)

	-- Initialize hooks first and expose it
	self._subobjects = {}
	self._subobjects.hooks = require(path.."scripts/hooks")
	self._subobjects.hooks:init()
	self.hooks = self._subobjects.hooks

	-- Initialize structure system
	-- Note: ITB modloader doesn't support init.lua package loading pattern,
	-- but I want to structure it like that so I just explicitly load the
	-- init.lua file
	self.structManager = require(path.."utils/struct_manager/init")
	self.structs = self.structManager:init(self.dll)
	self.helpers = require(path.."utils/helpers")

	-- Load all the structs
	require(path.."structs/itb_string")
	require(path.."structs/vector")
	require(path.."structs/int_vector")
	require(path.."structs/core_list")
	require(path.."structs/point")
	require(path.."structs/point_vector")

	-- Pilot-related structs (order matters - dependencies must be loaded first)
	require(path.."structs/pilot_lvl_up_skill")
	require(path.."structs/pilot_lvl_up_skills_array")
	require(path.."structs/pilot")

	require(path.."structs/storage_object")
	require(path.."structs/storage")
	require(path.."structs/research_control")
	require(path.."structs/victory_screen")
	require(path.."structs/unknown_obj_1")
	require(path.."structs/board_player")
	require(path.."structs/board_pawn")
	require(path.."structs/game_strategy_map")
	require(path.."structs/gameplay_console")
	require(path.."structs/hangar_ui")
	require(path.."structs/main_menu")
	require(path.."structs/profile")
	require(path.."structs/board")
	require(path.."structs/game_map")
	require(path.."structs/app")

	-- Load added functions to existing game classes
	require(path.."appended_fns/board")
	require(path.."appended_fns/game")
	require(path.."appended_fns/pawn")
	require(path.."appended_fns/hangar")

	require(path.."scripts/trackers"):init(self._subobjects)

	self._subobjects.skillCoreSync = require(path.."scripts/skill_core_sync")
	self._subobjects.ceo = require(path.."scripts/ceo")

	self:exposeAPI()

	local ok, bindErr = self:bindDynamic()
	if ok then
		logger.logInfo(SUBMODULE, "Dynamic bind completed")
		local patchOk, patchErr = self.dll.dynamic.applyDefaultPatches()
		if not patchOk and patchErr then
			logger.logError(SUBMODULE, "applyDefaultPatches: %s", tostring(patchErr))
		end
	elseif bindErr then
		logger.logError(SUBMODULE, "Dynamic bind failed: \n%s", bindErr)
	else
		logger.logError(SUBMODULE, "Dynamic bind at init failed for unknown reasons")
	end

	-- Register events
	self:addEvents()
end

function memhack:bindDynamic()
	local ok, bindErr = self.dll.dynamic.bind()

	-- Clear null resource cache so it lazy inits against the newly bound DLL
	memhack.helpers.resetNullResourceCache()
	return ok, bindErr
end

-- TODO: Later expose apis instead of subobjects
function memhack:exposeAPI()
	self.hooks = self._subobjects.hooks
	self.stateTracker = self._subobjects.stateTracker
	self.skillCoreSync = self._subobjects.skillCoreSync
	self.deployZoneTracker = self._subobjects.deployZoneTracker
	self.ceo = self._subobjects.ceo
	self.corps = self.ceo.corps

	-- Getters for memhack only structs
	function self.tryGetApp(...) return self.structs.App.tryGet(...) end
	function self.tryGetGame(...) return self.structs.GameMap.tryGet(...) end
	function self.tryGetMainMenu(...) return self.structs.MainMenu.tryGet(...) end
	function self.tryGetHangarUi(...) return self.structs.HangarUi.tryGet(...) end
	function self.tryGetActiveProfile(...) return self.structs.Profile.tryGetActive(...) end
end

function memhack:load()
	self._subobjects.hooks:load()
end

function memhack:addEvents()
	local trackers = self._subobjects.trackers
	local stateTracker = trackers.stateTracker
	local upgradeMenuTracker = trackers.upgradeMenuTracker
	local deployZoneTracker = trackers.deployZoneTracker
	local skillCoreSync = self._subobjects.skillCoreSync
	local ceo = self._subobjects.ceo

	-- Re-entrant wrappers keep state_tracker snapshots in sync with hook callbacks
	memhack._subobjects.hooks.firePilotChangedHooks = stateTracker:buildReentrantHookWrapper(
		"PilotChanged",
		memhack.structs.Pilot.stateDefinition,
		stateTracker._pilotTrackers
	)
	memhack._subobjects.hooks.firePilotLvlUpSkillChangedHooks = stateTracker:buildReentrantHookWrapper(
		"PilotLvlUpSkillChanged",
		memhack.structs.PilotLvlUpSkill.stateDefinition,
		stateTracker._skillTrackers
	)

	-- Per-frame: upgrade menu pawn/pilot selection (see trackers/upgrade_menu_tracker.lua)
	modApi.events.onFrameDrawStart:subscribe(function()
		upgradeMenuTracker:_checkForChanges()
	end)

	-- Save game event for state change detection
	modApi.events.onSaveGame:subscribe(function()
		stateTracker:checkForStateChanges()
		upgradeMenuTracker:_checkForChanges()
	end)

	-- Console toggle event for state change detection
	modApi.events.onConsoleToggled:subscribe(function()
		stateTracker:checkForStateChanges()
		upgradeMenuTracker:_checkForChanges()
	end)

	-- Clean up stale trackers when a new game is started or ended
	modApi.events.onGameEntered:subscribe(function()
		stateTracker:cleanupStaleTrackers()
		upgradeMenuTracker:_reset()
	end)

	modApi.events.onGameExited:subscribe(function()
		stateTracker:cleanupStaleTrackers()
		upgradeMenuTracker:_reset()
	end)

	modApi.events.onGameVictory:subscribe(function()
		stateTracker:cleanupStaleTrackers()
		upgradeMenuTracker:_reset()
	end)

	-- Other miscellaneous events we need
	modApi.events.onPawnSelectedForDeployment:subscribe(function(pawnId)
		deployZoneTracker:_recalculate(pawnId)
	end)

	modApi.events.onPawnUnselectedForDeployment:subscribe(function()
		deployZoneTracker:_recalculate()
	end)

	modApi.events.onDeploymentPhaseStart:subscribe(function()
		deployZoneTracker:_reset()
	end)

	modApi.events.onDeploymentPhaseEnd:subscribe(function()
		deployZoneTracker:_reset()
	end)

	-- Skill bonus cores on load and mission boundaries (see scripts/skill_core_sync.lua)
	modApi.events.onPostLoadGame:subscribe(function()
		skillCoreSync.onPostLoadGame()
	end)

	modApi.events.onMissionStart:subscribe(function()
		skillCoreSync.onMissionStart()
	end)

	modApi.events.onMissionEnd:subscribe(function(mission)
		skillCoreSync.onMissionEnd(mission)
	end)

	-- CEO portrait bind after first loadModContent (see scripts/ceo.lua)
	modApi.events.onModsFirstLoaded:subscribe(function()
		ceo:bind()
	end)

end
