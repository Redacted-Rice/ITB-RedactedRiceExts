-- Std vector of memhack.CORE_TYPE_* used by the game for pretty much anything that needs cores

local MemhackCoreList = memhack.structManager:derive("CoreList", "IntVector")

function MemhackCoreList.isCorePowered(core)
	return core ~= nil and core ~= memhack.CORE_TYPE_NONE
end

function MemhackCoreList:isCorePoweredAt(idx)
	return MemhackCoreList.isCorePowered(self:getAt(idx))
end

function MemhackCoreList:isPartiallyPowered()
	local size = self:getSize()
	-- If its no length, its not partially powered
	if size == 0 then
		return false
	end
	local foundPowered = false
	local foundUnpowered = false
	for i = 1, size do
		if MemhackCoreList.isCorePowered(self:_uncheckedGetAt(i)) then
			foundPowered = true
		else
			foundUnpowered = true
		end
	end
	-- If we found both powered and unpowered, its partially powered
	return foundPowered and foundUnpowered
end

function MemhackCoreList:isAtLeastPartiallyPowered()
	local size = self:getSize()
	for i = 1, size do
		if MemhackCoreList.isCorePowered(self:_uncheckedGetAt(i)) then
			return true
		end
	end
	return false
end

function MemhackCoreList:isFullyPowered()
	local size = self:getSize()
	for i = 1, size do
		if not MemhackCoreList.isCorePowered(self:_uncheckedGetAt(i)) then
			return false
		end
	end
	return true
end
