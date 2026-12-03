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
