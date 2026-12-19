-- std C++ vector layout (head / next / capacity) plus element-stride helpers.
-- Subtypes (e.g. IntVector) set ELEMENT_SIZE and implement _readElement / _writeElement.
local MemhackVector = memhack.structManager:define("Vector", {
	-- These point to pointer of a type. They are type "pointer" themselves
	-- which is currently not allowed
	head = { offset = 0x0, type = "pointer", hideSetter = true },
	next = { offset = 0x4, type = "pointer", hideSetter = true },
	-- No type on capacity
	capacity = { offset = 0x8, type = "pointer", hideSetter = true },
})

MemhackVector._allocByteArray = {}

function MemhackVector:_elementStride()
	local stride = self.ELEMENT_SIZE
	if type(stride) ~= "number" or stride < 1 then
		error("Vector ELEMENT_SIZE not set; use a derived type (e.g. IntVector)")
	end
	return stride
end

function MemhackVector:getSize()
	local head = self:getHeadPtr()
	if head == 0 then
		return 0
	end
	local nextPtr = self:getNextPtr()
	if nextPtr < head then
		return 0
	end
	local stride = self:_elementStride()
	return (nextPtr - head) / stride
end

function MemhackVector:getCapacity()
	local head = self:getHeadPtr()
	if head == 0 then
		return 0
	end
	local capPtr = self:getCapacityPtr()
	if capPtr < head then
		return 0
	end
	return (capPtr - head) / self:_elementStride()
end

-- 1 indexed
function MemhackVector:getAt(idx)
	local size = self:getSize()
	if type(idx) ~= "number" or idx < 1 or idx > size then
		return nil
	end
	local stride = self:_elementStride()
	return self:_readElement((idx - 1) * stride)
end

-- 1 indexed
function MemhackVector:getRange(startIdx, endIdx)
	local size = self:getSize()
	if size < 1 then
		return {}
	end
	if type(startIdx) ~= "number" or type(endIdx) ~= "number" then
		return {}
	end
	if startIdx < 1 or endIdx > size or startIdx > endIdx then
		return {}
	end
	local values = {}
	for idx = startIdx, endIdx do
		table.insert(values, self:getAt(idx))
	end
	return values
end

function MemhackVector:getAll()
	return self:getRange(1, self:getSize())
end

function MemhackVector:_uncheckedGetAt(idx)
	local stride = self:_elementStride()
	return self:_readElement((idx - 1) * stride)
end

-- 1 indexed. Does not grow the vector.
function MemhackVector:setAt(idx, value)
	local size = self:getSize()
	if type(idx) ~= "number" or idx < 1 or idx > size then
		return false
	end
	local stride = self:_elementStride()
	self:_writeElement((idx - 1) * stride, value)
	return true
end

-- 1 indexed. Shifts later elements down and shrinks logical size (not capacity)
function MemhackVector:removeAt(idx)
	local head = self:getHeadPtr()
	if head == 0 then
		return false
	end
	local size = self:getSize()
	if type(idx) ~= "number" or idx < 1 or idx > size then
		return false
	end
	local stride = self:_elementStride()
	for i = idx, size - 1 do
		local value = self:_readElement(i * stride)
		self:_writeElement((i - 1) * stride, value)
	end
	self:_setNextPtr(head + (size - 1) * stride)
	return true
end

-- 1 indexed. Array table and/or multiple index arguments. Duplicates ignored.
function MemhackVector:removeAtIndices(...)
	local indices = memhack.helpers.normalizeIndexList(...)
	if not indices then
		return false
	end
	if #indices < 1 then
		return true
	end
	if #indices == 1 then
		return self:removeAt(indices[1])
	end

	local head = self:getHeadPtr()
	if head == 0 then
		return false
	end
	local size = self:getSize()
	local stride = self:_elementStride()
	local toRemove = {}
	for _, idx in ipairs(indices) do
		if type(idx) ~= "number" or idx < 1 or idx > size then
			return false
		end
		toRemove[idx] = true
	end

	local keepCount = 0
	for i = 1, size do
		if not toRemove[i] then
			keepCount = keepCount + 1
			if keepCount ~= i then
				local value = self:_readElement((i - 1) * stride)
				self:_writeElement((keepCount - 1) * stride, value)
			end
		end
	end
	self:_setNextPtr(head + keepCount * stride)
	return true
end

-- Default value equality for equiality checks
function MemhackVector:_elementMatchesAt(idx, expected)
	return self:_uncheckedGetAt(idx) == expected
end

function MemhackVector:listMatches(values)
	if type(values) ~= "table" then
		return self:getSize() == 0
	end
	local size = self:getSize()
	if #values ~= size then
		return false
	end
	for i = 1, size do
		if not self:_elementMatchesAt(i, values[i]) then
			return false
		end
	end
	return true
end

function MemhackVector:getList()
	local values = {}
	for i = 1, self:getSize() do
		values[i] = self:_uncheckedGetAt(i)
	end
	return values
end

-- Requires #values to match current vector size. Does not grow or shrink.
function MemhackVector:setList(values)
	if type(values) ~= "table" then
		return false
	end
	local size = self:getSize()
	if #values ~= size then
		return false
	end
	if size < 1 then
		return true
	end
	for i, value in ipairs(values) do
		if not self:setAt(i, value) then
			return false
		end
	end
	return true
end

-- Determine capacity for the vector based on size to have some extra space
function MemhackVector:_capacityForSize(size)
	-- Use a simple power of 2 capacity. This is fairly common approach
	local cap = 1
	while cap < size do
		cap = cap * 2
	end
	return cap
end

-- Initializes vector data for the new allocated memory
function MemhackVector:_setNewAllocData(head, size, capacity)
	local stride = self:_elementStride()
	self:_setHeadPtr(head)
	self:_setNextPtr(head + size * stride)
	self:_setCapacityPtr(head + capacity * stride)
end

function MemhackVector:_writeListAndSetNextPtr(values)
	local head = self:getHeadPtr()
	local stride = self:_elementStride()
	local size = #values
	for i = 1, size do
		self:_writeElement((i - 1) * stride, values[i])
	end
	self:_setNextPtr(head + size * stride)
	return true
end

function MemhackVector:_freeMemhackHead(head)
	if head == 0 or not MemhackVector._allocByteArray[head] then
		return
	end
	memhack.dll.memory.freeByteArray(head)
	MemhackVector._allocByteArray[head] = nil
end

-- Grow or shrink logical size. #values is the new logical size.
function MemhackVector:setListResizingIfNeeded(values)
	if type(values) ~= "table" then
		return false
	end
	local newSize = #values
	local head = self:getHeadPtr()
	local capacity = self:getCapacity()
	local stride = self:_elementStride()

	-- Allow a non-allocated vector if newSize is 0
	-- Otherwise it will fall through and get set to 0 below
	if newSize == 0 and not head then
		return true
	end

	-- As long as the size fits capacity, just write the values and update the next ptr
	if head and newSize <= capacity then
		return self:_writeListAndSetNextPtr(values)
	end

	-- Need a new allocation
	local oldHead = self:getHeadPtr()
	local newCapacity = self:_capacityForSize(newSize)
	local newHead = memhack.dll.memory.allocByteArray(newCapacity * stride)
	if not newHead or newHead == 0 then
		return false
	end
	self:_setNewAllocData(newHead, newSize, newCapacity)
	MemhackVector._allocByteArray[newHead] = true
	if not self:_writeListAndSetNextPtr(values) then
		return false
	end
	self:_freeMemhackHead(oldHead)
	return true
end
