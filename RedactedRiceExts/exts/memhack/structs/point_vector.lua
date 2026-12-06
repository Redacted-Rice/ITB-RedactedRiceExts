-- std::vector<Point> — two 4-byte ints per element (8-byte stride).
local MemhackPointVector = memhack.structManager:derive("PointVector", "Vector")

MemhackPointVector.ELEMENT_SIZE = 8

function MemhackPointVector:_readElement(byteOffset)
	return memhack.structs.Point.new(self:getHeadPtr() + byteOffset)
end

local pointSelfSetter = memhack.structManager:makeStdSelfSetterName()

function MemhackPointVector:_writeElement(byteOffset, value)
	local pointStruct = memhack.structs.Point.new(self:getHeadPtr() + byteOffset)
	pointStruct[pointSelfSetter](pointStruct, value)
	return true
end

-- Override equality check for Points
function MemhackPointVector:_elementMatchesAt(idx, expected)
	local addr = self:getHeadPtr() + (idx - 1) * self.ELEMENT_SIZE
	local memory = memhack.dll.memory
	return memory.readInt(addr) == expected.x and memory.readInt(addr + 4) == expected.y
end
