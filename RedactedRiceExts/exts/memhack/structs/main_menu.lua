local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "MainMenu", memhack.DEBUG.ENABLED)

-- Main menu shell embedded in native Game / GameMap.
local MemhackMainMenu = memhack.structManager:define("MainMenu", {
	hangarUi = { offset = 0x1778, type = "struct", subType = "HangarUi", noSetter = true },
})

-- Tries to get the main menu from the dll
function MemhackMainMenu.tryGet()
	local game = memhack.structs.GameMap.tryGet()
	if not game then
		return nil
	end
	local mainMenu = game:getMainMenu()
	if not mainMenu then
		logger.logError(SUBMODULE, "tryGet: MainMenu unavailable (MainMenu is nil)")
		return nil
	end
	return mainMenu
end

return MemhackMainMenu