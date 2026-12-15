-- Hangar squad UI (BoardPawn* vector before in-mission Lua Game/Board exist).
local MemhackHangarUi = memhack.structManager:define("HangarUi", {
	-- BoardPawn* std::vector (head @ +0, next @ +4; capacity @ +0x58 in object layout).
	pawnVector = { offset = 0x50, type = "struct", subType = "IntVector", noSetter = true },
	startingPilotPawnId = { offset = 0x1A34, type = "int", noSetter = true },
})

-- Tries to get the hangar ui from the dll
function MemhackHangarUi.tryGet()
	local mainMenu, err = memhack.structs.MainMenu.tryGet()
	if not mainMenu then
		return nil, err or "MainMenu unavailable"
	end
	local hangarUi = mainMenu:getHangarUi()
	if not hangarUi then
		return nil, "HangarUi unavailable (HangarUi is nil)"
	end
	return hangarUi
end

-- 0 based index/id into hangar pawn vector (to match how vanilla handles pawn ids)
function MemhackHangarUi:getPawn(index)
	if type(index) ~= "number" then
		return nil
	end
	-- Adjust to 1 indexed
	local addr = self:getPawnVector():getAt(index + 1)
	if not addr or addr == 0 then
		return nil
	end
	return memhack.structs.BoardPawn.new(addr, false)
end

return MemhackHangarUi