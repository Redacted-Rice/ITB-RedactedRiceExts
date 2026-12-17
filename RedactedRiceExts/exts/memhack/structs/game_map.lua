local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "GameMap", memhack.DEBUG.ENABLED)

-- FWIW I found two ways so far to get GameMap other than Game in lua

local MemhackGameMap = memhack.structManager:define("GameMap", {
	-- Console commands / map dispatcher layout
	strategyMap = { offset = 0x4, type = "struct", subType = "GameStrategyMap" },
	mainMenu = { offset = 0x2C, type = "struct", subType = "MainMenu", noSetter = true },
	gameplayConsole = { offset = 0x5624, type = "struct", subType = "GameplayConsole" },
	researchControl = { offset = 0x5674, type = "struct", subType = "ResearchControl", --[[structs don't define setters]] },
	-- This could be a memedit scan but instead did here as its more annoying
	-- to calibrate than most scans
	upgradeSelectedPawn = { offset = 0x56C0, type = "int", noSetter = true},
	reputation = { offset = 0x848C, type = "int" },
	cores = { offset = 0x8490, type = "int" },
	unknownObj1 = { offset = 0x90C8, type = "pointer", subType = "UnknownObj1", noSetter = true },
	gridPower = { offset = 0xC040, type = "int" },
	-- Gets the BoardPlayer object. Note this is different from the Board object in Lua
	boardPlayer = { offset = 0xC204, type = "pointer", subType = "BoardPlayer", noSetter = true },
	victoryScreen = { offset = 0xD650, type = "pointer", subType = "VictoryScreen", noSetter = true },
})

-- Converts the memhack object back to the vanilla game object safely
function MemhackGameMap:toVanilla()
	if not Game then
		return nil
	end

	local addr = self:getAddress()
	if not addr or addr == 0 then
		return nil
	end

	if memhack.dll.memory.getUserdataAddr(Game) == addr then
		return Game
	end

	return nil
end

-- Tries to get the game from the dll for when the Game userdata
-- is not reliably available (e.g. in main menu)
function MemhackGameMap.tryGet()
	local app = memhack.structs.App.tryGet()
	if not app then
		return nil
	end
	local game = app:getGame()
	if not game then
		logger.logError(SUBMODULE, "tryGet: GameMap unavailable (app:getGame() nil)")
		return nil
	end
	return game
end

return MemhackGameMap