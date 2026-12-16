-- App object retrieved via the dynamic DLL
local MemhackApp = memhack.structManager:define("App", {
	game = { offset = 0x18, type = "pointer", subType = "GameMap", noSetter = true },
})

-- Wrapper for the active App from the dynamic DLL
function MemhackApp.tryGet()
	if not memhack.dll.dynamic.isGetAppBound() then
		return nil, "get_app not bound"
	end
	local addr, dllErr = memhack.dll.dynamic.getApp()
	if not addr or addr == 0 then
		return nil, dllErr or "getApp returned nil (App* null or unreadable)"
	end
	return MemhackApp.new(addr, false)
end

return MemhackApp