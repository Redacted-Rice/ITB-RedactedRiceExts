-- std::vector of 4-byte elements (ints, pointers on this build). Typed field wrapper for Vector.
local MemhackIntVector = memhack.structManager:derive("IntVector", "Vector")

MemhackIntVector.ELEMENT_SIZE = 4

function MemhackIntVector:_readElement(byteOffset)
	return memhack.dll.memory.readInt(self:getHeadPtr() + byteOffset)
end

function MemhackIntVector:_writeElement(byteOffset, value)
	memhack.dll.memory.writeInt(self:getHeadPtr() + byteOffset, value)
end
