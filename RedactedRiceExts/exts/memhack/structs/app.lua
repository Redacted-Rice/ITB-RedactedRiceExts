local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "App", memhack.DEBUG.ENABLED)

-- App object retrieved via the dynamic DLL
local MemhackApp = memhack.structManager:define("App", {
	game = { offset = 0x18, type = "pointer", subType = "GameMap", noSetter = true },
})

-- Wrapper for the active App from the dynamic DLL
function MemhackApp.tryGet()
	if not memhack.dll.dynamic.isGetAppBound() then
		logger.logError(SUBMODULE, "tryGet: get_app not bound")
		memhack.dll.dynamic.logGetAppBindings()
		return nil
	end
	local addr = memhack.dll.dynamic.getApp()
	if not addr or addr == 0 then
		logger.logError(SUBMODULE, "tryGet: getApp returned nil (App* null or unreadable)")
		return nil
	end
	return MemhackApp.new(addr, false)
end

return MemhackApp