-- App object retrieved via the dynamic DLL
local MemhackApp = memhack.structManager:define("App", {
	game = { offset = 0x18, type = "pointer", subType = "GameMap", noSetter = true },
})

-- Wrapper for the active App from the dynamic DLL
function MemhackApp.tryGet()
	local addr = memhack.dll.dynamic.getApp()
	if not addr or addr == 0 then
		return nil
	end
	return MemhackApp.new(addr, false)
end

return MemhackApp