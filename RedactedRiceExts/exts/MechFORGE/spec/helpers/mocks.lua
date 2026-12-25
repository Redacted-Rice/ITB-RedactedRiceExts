local M = {}

local function copyList(list)
	local out = {}
	for i, v in ipairs(list or {}) do
		out[i] = v
	end
	return out
end

local function listMatchesTracked(stored, tracked)
	if type(tracked) ~= "table" then
		return #stored == 0
	end
	if #tracked ~= #stored then
		return false
	end
	for i = 1, #stored do
		if tracked[i] ~= stored[i] then
			return false
		end
	end
	return true
end

local function isCorePowered(core)
	return core ~= nil and core ~= memhack.CORE_TYPE_NONE
end

local function makeCoreListMock(storageRef)
	local mock = {}
	function mock:getSize()
		return #storageRef
	end
	function mock:getList()
		return copyList(storageRef)
	end
	function mock:getAt(idx)
		return storageRef[idx]
	end
	function mock:listMatches(tracked)
		return listMatchesTracked(storageRef, tracked)
	end
	function mock:setList(values)
		if type(values) ~= "table" or #values ~= #storageRef then
			return false
		end
		for i, v in ipairs(values) do
			storageRef[i] = v
		end
		return true
	end
	function mock:setListResizingIfNeeded(values)
		if type(values) ~= "table" then
			return false
		end
		for i = #storageRef, 1, -1 do
			storageRef[i] = nil
		end
		for i, v in ipairs(values) do
			storageRef[i] = v
		end
		return true
	end
	function mock:isCorePoweredAt(idx)
		return isCorePowered(storageRef[idx])
	end
	function mock:isPartiallyPowered()
		if #storageRef == 0 then
			return false
		end
		local foundPowered = false
		local foundUnpowered = false
		for i = 1, #storageRef do
			if isCorePowered(storageRef[i]) then
				foundPowered = true
			else
				foundUnpowered = true
			end
		end
		return foundPowered and foundUnpowered
	end
	function mock:isAtLeastPartiallyPowered()
		for i = 1, #storageRef do
			if isCorePowered(storageRef[i]) then
				return true
			end
		end
		return false
	end
	function mock:isFullyPowered()
		if #storageRef < 1 then
			return true
		end
		for i = 1, #storageRef do
			if not isCorePowered(storageRef[i]) then
				return false
			end
		end
		return true
	end
	function mock:_uncheckedGetAt(idx)
		return storageRef[idx]
	end
	return mock
end

function M.createMockPawn(params)
	params = params or {}

	local pawn = {
		_type = params.mechType or "TestMech",
		_hpCores = copyList(params.hpCores or { memhack.CORE_TYPE_NONE }),
		_moveCores = copyList(params.moveCores or { memhack.CORE_TYPE_NONE }),
		_maxBaseHealth = params.maxBaseHealth or 3,
		_maxHealth = params.maxHealth or 3,
		_health = params.health or 3,
		_rawMoveSpeed = params.rawMoveSpeed or 3,
	}

	pawn.GetType = function(self)
		return self._type
	end

	pawn._hpCoreList = makeCoreListMock(pawn._hpCores)
	pawn._moveCoreList = makeCoreListMock(pawn._moveCores)

	pawn._memhackBoardPawn = {
		getHpCores = function()
			return pawn._hpCoreList
		end,
		getMoveCores = function()
			return pawn._moveCoreList
		end,
		assignMechCore = function()
			if params.assignMechCore then
				return params.assignMechCore(pawn)
			end
			return memhack.CORE_TYPE_NORMAL
		end,
		unassignMechCore = function(_, coreType)
			if params.unassignMechCore then
				return params.unassignMechCore(pawn, coreType)
			end
			return coreType or memhack.CORE_TYPE_NORMAL
		end,
	}

	pawn.GetMemhackObj = function(self)
		return self._memhackBoardPawn
	end

	pawn.GetHpCores = function(self)
		return self:GetMemhackObj():getHpCores():getList()
	end

	pawn.SetHpCores = function(self, values)
		return self:GetMemhackObj():getHpCores():setListResizingIfNeeded(values)
	end

	pawn.IsHpPowered = function(self)
		return self:GetMemhackObj():getHpCores():isFullyPowered()
	end

	pawn.GetMoveCores = function(self)
		return self:GetMemhackObj():getMoveCores():getList()
	end

	pawn.SetMoveCores = function(self, values)
		return self:GetMemhackObj():getMoveCores():setListResizingIfNeeded(values)
	end

	pawn.IsMovePowered = function(self)
		return self:GetMemhackObj():getMoveCores():isFullyPowered()
	end

	pawn.GetMaxBaseHealth = function(self)
		return self._maxBaseHealth
	end
	pawn.SetMaxBaseHealth = function(self, value)
		self._maxBaseHealth = value
	end
	pawn.GetMaxHealth = function(self)
		return self._maxHealth
	end
	pawn.SetMaxHealth = function(self, value)
		self._maxHealth = value
	end
	pawn.GetHealth = function(self)
		return self._health
	end
	pawn.SetHealth = function(self, value)
		self._health = value
	end
	pawn.GetRawMoveSpeed = function(self)
		return self._rawMoveSpeed
	end
	pawn.SetRawMoveSpeed = function(self, value)
		self._rawMoveSpeed = value
	end

	pawn.GetPilot = function()
		if params.pilot then
			return params.pilot
		end
		if params.pilotId then
			return {
				getIdStr = function()
					return params.pilotId
				end,
			}
		end
		return nil
	end

	return pawn
end

return M