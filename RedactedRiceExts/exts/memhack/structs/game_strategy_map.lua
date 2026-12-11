-- Embedded strategy / map dispatcher object
local MemhackGameStrategyMap = memhack.structManager:define("GameStrategyMap", {
	islands = { offset = 0x1F4, type = "struct", subType = "IntVector", noSetter = true },
})
