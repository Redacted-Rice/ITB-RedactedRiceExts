-- A std C++ vector but with a particularity so I made it its own class
-- For some reason it always has at least 3 entries
local MemhackStorage = memhack.structManager:define("Storage", {
	-- hide getter because we are just custom wrapping the vector to account for the
	-- extra objects
	vector = { offset = 0x0, type = "struct", subType = "IntVector", hideGetter = true, --[[structs don't define setters]] },
})

MemhackStorage.UNUSABLE_ENTRIES = 3

function MemhackStorage:getSize()
	return self:_getVector():getSize() - self.UNUSABLE_ENTRIES
end

-- 1 indexed
function MemhackStorage:getAt(idx)
	local idxAddress = self:_getVector():getAt(idx + self.UNUSABLE_ENTRIES)
	local result = memhack.structs.StorageObject.new(idxAddress)
	return result
end

-- 1 indexed
function MemhackStorage:getRange(startIdx, endIdx)
	local offset = self.UNUSABLE_ENTRIES
	local addresses = self:_getVector():getRange(
			startIdx + offset, endIdx + offset)
	local objects = {}
	for _, address in ipairs(addresses) do
		table.insert(objects, memhack.structs.StorageObject.new(address))
	end
	return objects
end

function MemhackStorage:getAll()
	local result = self:getRange(1, self:getSize())
	return result
end

function MemhackStorage:getAllOfType(objType)
	local ofType = {}
	for _, storageObj in ipairs(self:getAll()) do
		if storageObj:isType(objType) then
			table.insert(ofType, storageObj:getPilot())
		end
	end
	return ofType
end

-- 1 indexed, user visible slots only (does not touch UNUSABLE_ENTRIES).
function MemhackStorage:removeAt(idx)
	return self:_getVector():removeAt(idx + self.UNUSABLE_ENTRIES)
end

-- 1 indexed, user visible slots only (does not touch UNUSABLE_ENTRIES).
-- Takes an array or multiple arguments.
function MemhackStorage:removeAtIndices(...)
	local vec = self:_getVector()
	local indices = memhack.helpers.normalizeIndexList(...)
	if not indices then
		return false
	end
	local offset = self.UNUSABLE_ENTRIES
	local vectorIndices = {}
	for _, idx in ipairs(indices) do
		table.insert(vectorIndices, idx + offset)
	end
	return vec:removeAtIndices(vectorIndices)
end
