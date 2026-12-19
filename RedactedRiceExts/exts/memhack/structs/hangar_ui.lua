local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "HangarUi", memhack.DEBUG.ENABLED)

-- Hangar squad UI (BoardPawn* vector before in-mission Lua Game/Board exist).
local MemhackHangarUi = memhack.structManager:define("HangarUi", {
	-- BoardPawn* std::vector (head @ +0, next @ +4; capacity @ +0x58 in object layout).
	pawnVector = { offset = 0x50, type = "struct", subType = "IntVector", noSetter = true },
	selectedPawnId = { offset = 0x1A34, type = "int" },
})

-- Tries to get the hangar ui from the dll
function MemhackHangarUi.tryGet()
	local mainMenu = memhack.structs.MainMenu.tryGet()
	if not mainMenu then
		return nil
	end
	local hangarUi = mainMenu:getHangarUi()
	if not hangarUi then
		logger.logError(SUBMODULE, "tryGet: HangarUi unavailable (HangarUi is nil)")
		return nil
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

-- Mech type id strings for hangar slots 0..2
-- Returns a lua 1 based index array of mech types (1..3)
function MemhackHangarUi:getSelectedMechTypeIds()
	local vec = self:getPawnVector()
	local slotCount = math.min(vec:getSize(), 3)
	local mechs = {}
	for slot = 0, slotCount - 1 do
		local memPawn = self:getPawn(slot)
		if memPawn then
			local pawnType = memPawn:getPawnTypeStr()
			if pawnType and pawnType ~= "" then
				mechs[slot + 1] = pawnType
			end
		end
	end
	return mechs
end

MemhackHangarUi._retainedFactoryPawns = {}
MemhackHangarUi._donorPawn = nil
MemhackHangarUi._defaultDonorType = "PunchMech"

function MemhackHangarUi:_writePawnAt(index, boardPawnAddr)
	if type(boardPawnAddr) ~= "number" or boardPawnAddr == 0 then
		return false
	end
	return self:getPawnVector():setAt(index + 1, boardPawnAddr)
end

function MemhackHangarUi:_ensureDonor()
	if MemhackHangarUi._donorPawn then
		return MemhackHangarUi._donorPawn, nil
	end
	local ok, pawnOrErr = pcall(function()
		return PAWN_FACTORY:CreatePawn(MemhackHangarUi._defaultDonorType)
	end)
	if not ok then
		return nil, string.format("PAWN_FACTORY:CreatePawn(%q) failed: %s", MemhackHangarUi._defaultDonorType, tostring(pawnOrErr))
	end
	MemhackHangarUi._donorPawn = pawnOrErr
	return pawnOrErr, nil
end

function MemhackHangarUi:_pointDonorAt(boardPawnAddr)
	if type(boardPawnAddr) ~= "number" or boardPawnAddr == 0 then
		return nil, "boardPawnAddr must be a non-zero address"
	end
	local donor, err = self:_ensureDonor()
	if not donor then
		return nil, err
	end
	memhack.dll.memory.setUserdataAddr(donor, boardPawnAddr)
	return donor, nil
end

-- Gets a vanilla pawn userdata object backed by the pawn at the
-- given index/id. Reuses existing vanilla pawn userdata objects
-- or a global donor. Do not hold onto returned pawn long term
function MemhackHangarUi:getVanillaPawn(index)
	-- First see if we already have a vanilla pawn for this
	local retained = MemhackHangarUi._retainedFactoryPawns[index]
	if retained ~= nil then
		return retained, nil
	end

	-- If not use our donor
	local memPawn = self:getPawn(index)
	if not memPawn then
		return nil, string.format("hangar slot[%d] has no BoardPawn*", index)
	end
	return self:_pointDonorAt(memPawn:getAddress())
end

-- Replace hangar pawn index/id with the passed vanilla pawn object
-- Caller is responsible for vPawn lifecycle if needed. Hangar will
-- hold onto the vPawn reference no guarantees after
function MemhackHangarUi:replacePawnWithPawn(index, vPawn)
	if type(vPawn) ~= "userdata" then
		return nil, "vPawn must be userdata"
	end
	local addr = memhack.dll.memory.getUserdataAddr(vPawn)
	if not addr or addr == 0 then
		return nil, "vPawn has no BoardPawn* address"
	end
	if not self:_writePawnAt(index, addr) then
		return nil, string.format("failed to write hangar slot[%d]", index)
	end
	MemhackHangarUi._retainedFactoryPawns[index] = vPawn

	-- Refresh the selected mech types in the modloader apis
	HangarRefreshSelectedMechs()
	return vPawn, nil
end

-- Replace the hangar pawn index/id with a new pawn created by PAWN_FACTORY
-- with the given type. Returns the created vanilla pawn userdata. Caller
-- is responsible for vPawn lifecycle if needed. Hangar will hold onto the
-- vPawn reference no guarantees after
function MemhackHangarUi:replacePawnWithPawnType(index, pawnType)
	if type(pawnType) ~= "string" or pawnType == "" then
		return nil, "pawnType must be a non-empty string"
	end
	local ok, pawnOrErr = pcall(function()
		return PAWN_FACTORY:CreatePawn(pawnType)
	end)
	if not ok then
		return nil, string.format("PAWN_FACTORY:CreatePawn(%q) failed: %s", pawnType, tostring(pawnOrErr))
	end
	if type(pawnOrErr) ~= "userdata" then
		return nil, string.format("PAWN_FACTORY:CreatePawn(%q) returned %s", pawnType, type(pawnOrErr))
	end
	return self:replacePawnWithPawn(index, pawnOrErr)
end

return MemhackHangarUi