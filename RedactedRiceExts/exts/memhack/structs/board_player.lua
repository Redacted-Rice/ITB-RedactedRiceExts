local MemhackBoardPlayer = memhack.structManager:define("BoardPlayer", {
	selectedPawn = { offset = 0x148, type = "pointer", subType = "BoardPawn", hideGetter = true, hideSetter = true, },
	-- Pawn on space cursor currently hovers over (even if a different pawn is selected)
	hoveredPawn = { offset = 0x14C, type = "pointer", subType = "BoardPawn", hideGetter = true, hideSetter = true, },
	-- Cached displayed deployment zones. Resets on pawn select/deselect
	deployPoints = { offset = 0x18F4, type = "struct", subType = "PointVector", noSetter = true },
	turnResetsRemaining = { offset = 0x455C, type = "int" },
})