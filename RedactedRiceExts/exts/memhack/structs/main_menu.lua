-- Main menu shell embedded in native Game / GameMap.
local MemhackMainMenu = memhack.structManager:define("MainMenu", {
	hangarUi = { offset = 0x1778, type = "struct", subType = "HangarUi", noSetter = true },
})

-- Tries to get the main menu from the dll
function MemhackMainMenu.tryGet()
	local game, err = memhack.structs.GameMap.tryGet()
	if not game then
		return nil, err or "GameMap unavailable"
	end
	local mainMenu = game:getMainMenu()
	if not mainMenu then
		return nil, "MainMenu unavailable (MainMenu is nil)"
	end
	return mainMenu
end

return MemhackMainMenu