-- C++ Profile object from memhack dynamic DLL
-- Lua exposed Profile but its a lua table not a userdata object

local MemhackProfile = memhack.structManager:define("Profile", {
	-- Console ach/sync uses this. Exposed for consistency but not expected to be used
	achievementState = { offset = 0x70, type = "bytearray", length = 0x40, noSetter = true },
	-- Score/people saved in the current game
	score = { offset = 0x128, type = "int" },
})

-- Wrapper for getting the active profile from the dynamic dll
-- since we can't get it from the Profile Lua table
function MemhackProfile.tryGetActive()
	local addr = memhack.dll.dynamic.getActiveProfile()
	if not addr then
		return nil
	end
	return MemhackProfile.new(addr, true)
end

return MemhackProfile