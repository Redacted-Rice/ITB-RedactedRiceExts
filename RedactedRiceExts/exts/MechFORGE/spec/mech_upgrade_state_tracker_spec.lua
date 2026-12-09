local helper = require("helpers/forge_helper")
local forge = helper.forge
local stateTracker = forge._subobjects.state_tracker
local utils = forge._subobjects.utils
local V = forge.VANILLA_UPGRADES

describe("MechFORGE state tracker", function()
	before_each(function()
		helper.resetState()
	end)

	it("initializes tracked squad slots at module load", function()
		assert.is_not_nil(stateTracker._tracked)
		assert.is_not_nil(stateTracker._tracked[0])
		assert.is_not_nil(stateTracker._tracked[1])
		assert.is_not_nil(stateTracker._tracked[2])
	end)

	it("snapshots cores on first observation and runs initial sync hooks", function()
		local coreChanges = 0
		local poweredChanges = 0

		forge:addMechUpgradeCoreChangedHook(function()
			coreChanges = coreChanges + 1
		end)
		forge:addMechUpgradePoweredHook(function()
			poweredChanges = poweredChanges + 1
		end)

		local pawn = helper.createMockPawn({
			mechType = "TrackMech",
			hpCores = { memhack.CORE_TYPE_NORMAL },
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()

		assert.are.equal(2, coreChanges)
		assert.are.equal(1, poweredChanges)
		assert.are.same({ memhack.CORE_TYPE_NORMAL }, stateTracker:_getTrackedCores(0, V.HEALTH))
	end)

	it("fires core and powered hooks when cores change after baseline snapshot", function()
		local coreChanges = 0
		local poweredChanges = 0

		forge:addMechUpgradeCoreChangedHook(function()
			coreChanges = coreChanges + 1
		end)
		forge:addMechUpgradePoweredHook(function()
			poweredChanges = poweredChanges + 1
		end)

		local pawn = helper.createMockPawn({
			mechType = "TrackMech",
			hpCores = { memhack.CORE_TYPE_NONE },
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		coreChanges = 0
		poweredChanges = 0
		pawn:SetHpCores({ memhack.CORE_TYPE_NORMAL })
		stateTracker:_updateAllStates()

		assert.are.equal(1, coreChanges)
		assert.are.equal(1, poweredChanges)
	end)

	it("does not refire hooks when cores are unchanged", function()
		local coreChanges = 0
		forge:addMechUpgradeCoreChangedHook(function()
			coreChanges = coreChanges + 1
		end)

		local pawn = helper.createMockPawn({
			hpCores = { memhack.CORE_TYPE_NORMAL },
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		coreChanges = 0
		stateTracker:_updateAllStates()

		assert.are.equal(0, coreChanges)
	end)

	it("does not treat a still-powered core swap as unpowered", function()
		local poweredCount = 0
		local unpoweredCount = 0
		forge:addMechUpgradePoweredHook(function()
			poweredCount = poweredCount + 1
		end)
		forge:addMechUpgradeUnpoweredHook(function()
			unpoweredCount = unpoweredCount + 1
		end)

		local pawn = helper.createMockPawn({
			hpCores = { memhack.CORE_TYPE_NORMAL },
		})
		helper.setupSquadPawns({ [0] = pawn })

		-- Baseline tracked state without counting initial load as a transition.
		stateTracker:_updateAllStates()
		poweredCount = 0
		unpoweredCount = 0

		pawn:SetHpCores({ memhack.CORE_TYPE_SKILL_BONUS })
		stateTracker:_updateAllStates()

		assert.are.equal(0, unpoweredCount)
		assert.are.equal(0, poweredCount)
	end)

	it("fires core changed when slot count grows", function()
		local coreChanges = 0
		forge:addMechUpgradeCoreChangedHook(function()
			coreChanges = coreChanges + 1
		end)

		local pawn = helper.createMockPawn({
			hpCores = { memhack.CORE_TYPE_NORMAL },
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		coreChanges = 0
		pawn:SetHpCores({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NONE,
		})
		stateTracker:_updateAllStates()

		assert.are.equal(1, coreChanges)
		assert.are.same({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NONE,
		}, stateTracker:_getTrackedCores(0, V.HEALTH))
	end)

	it("fires powered when all slots in a multi-core list become powered", function()
		local poweredCount = 0
		forge:addMechUpgradePoweredHook(function(slot, _, _, _, newList)
			if slot == V.HEALTH then
				poweredCount = poweredCount + 1
				assert.are.same({
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_NORMAL,
				}, newList)
			end
		end)

		local pawn = helper.createMockPawn({
			hpCores = { memhack.CORE_TYPE_NORMAL, memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		poweredCount = 0

		pawn:SetHpCores({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NORMAL,
		})
		stateTracker:_updateAllStates()

		assert.are.equal(1, poweredCount)
	end)

	it("fires unpowered when a multi-core list loses a powered slot", function()
		local unpoweredCount = 0
		forge:addMechUpgradeUnpoweredHook(function(slot, _, _, _, oldList)
			if slot == V.HEALTH then
				unpoweredCount = unpoweredCount + 1
				assert.are.same({
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_NORMAL,
				}, oldList)
			end
		end)

		local pawn = helper.createMockPawn({
			hpCores = {
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NORMAL,
			},
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		unpoweredCount = 0

		pawn:SetHpCores({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NONE,
		})
		stateTracker:_updateAllStates()

		assert.are.equal(1, unpoweredCount)
	end)

	it("detects powered to unpowered transitions", function()
		local unpoweredCount = 0
		forge:addMechUpgradeUnpoweredHook(function()
			unpoweredCount = unpoweredCount + 1
		end)

		local pawn = helper.createMockPawn({
			hpCores = { memhack.CORE_TYPE_NORMAL },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		pawn:SetHpCores({ memhack.CORE_TYPE_NONE })
		stateTracker:_updateAllStates()

		assert.are.equal(1, unpoweredCount)
	end)

	it("reconciles partial multi-core layout on first snapshot", function()
		forge:registerMechUpgrade(V.HEALTH, {
			mechType = "TrackMulti",
			name = "Heavy Plating",
			numCores = 2,
		})
		local pawn = helper.createMockPawn({
			mechType = "TrackMulti",
			hpCores = {
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NONE,
			},
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()

		assert.are.same({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NORMAL,
		}, stateTracker:_getTrackedCores(0, V.HEALTH))
	end)

	it("reconciles partial multi-core after baseline when cores change", function()
		forge:registerMechUpgrade(V.HEALTH, {
			mechType = "TrackMultiChange",
			name = "Heavy Plating",
			numCores = 2,
		})
		local pawn = helper.createMockPawn({
			mechType = "TrackMultiChange",
			hpCores = {
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NORMAL,
			},
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		pawn:SetHpCores({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NONE,
		})
		stateTracker:_updateAllStates()

		assert.are.same({
			memhack.CORE_TYPE_NORMAL,
			memhack.CORE_TYPE_NORMAL,
		}, stateTracker:_getTrackedCores(0, V.HEALTH))
	end)

	it("runs old unpowered and new powered callbacks when pilot changes with cores still powered", function()
		local unpoweredBy = {}
		local poweredBy = {}

		forge:registerMechUpgrade(V.HEALTH, {
			mechType = "HandoffMech",
			name = "Mech HP",
			onPowered = function()
				poweredBy.mech = true
			end,
			onUnpowered = function()
				unpoweredBy.mech = true
			end,
		})
		forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_Handoff",
			name = "Pilot HP",
			compensateVanillaBonus = false,
			onPowered = function()
				poweredBy.pilot = true
			end,
			onUnpowered = function()
				unpoweredBy.pilot = true
			end,
		})

		local pawn = helper.createMockPawn({
			mechType = "HandoffMech",
			pilotId = "Pilot_Other",
			hpCores = { memhack.CORE_TYPE_NORMAL },
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })
		helper.setUpgradeMenuOpen(true)

		stateTracker:_updateAllStates()
		assert.is_true(poweredBy.mech)
		assert.is_nil(poweredBy.pilot)
		poweredBy.mech = nil

		pawn.GetPilot = function()
			return { getIdStr = function() return "Pilot_Handoff" end }
		end
		stateTracker:_updateAllStates()

		assert.is_true(unpoweredBy.mech)
		assert.is_true(poweredBy.pilot)
	end)

	it("keeps innate slots unpowered when growing layout on pilot swap", function()
		forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_Zero",
			removeUpgrade = true,
		})
		forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_One",
			name = "Single reactor",
		})

		local assigned = 0
		local pawn = helper.createMockPawn({
			mechType = "GrowMech",
			pilotId = "Pilot_Zero",
			hpCores = {},
			moveCores = { memhack.CORE_TYPE_NONE },
			assignMechCore = function()
				assigned = assigned + 1
				return memhack.CORE_TYPE_NORMAL
			end,
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		assert.are.same({}, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())

		pawn.GetPilot = function()
			return { getIdStr = function() return "Pilot_One" end }
		end
		stateTracker:_updateAllStates()

		assert.are.same({ memhack.CORE_TYPE_NONE },
				utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
		assert.are.equal(0, assigned)
		assert.is_false(utils.isMechUpgradePowered(pawn, V.HEALTH))
	end)

	it("reconciles when the equipped pilot changes", function()
		forge:registerMechUpgrade(V.HEALTH, {
			mechType = "PilotSwapMech",
			name = "Default",
		})
		forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_Forge",
			removeUpgrade = true,
		})

		local unassigned = {}
		local pawn = helper.createMockPawn({
			mechType = "PilotSwapMech",
			pilotId = "Pilot_Vanilla",
			hpCores = { memhack.CORE_TYPE_NORMAL },
			unassignMechCore = function(_, coreType)
				table.insert(unassigned, coreType)
				return coreType
			end,
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		assert.are.same({ memhack.CORE_TYPE_NORMAL }, stateTracker:_getTrackedCores(0, V.HEALTH))

		pawn.GetPilot = function()
			return { getIdStr = function() return "Pilot_Forge" end }
		end
		stateTracker:_updateAllStates()

		assert.are.same({}, stateTracker:_getTrackedCores(0, V.HEALTH))
		assert.are.same({ memhack.CORE_TYPE_NORMAL }, unassigned)
	end)

	it("does not refire powered hooks after tracker reset when cores are unchanged", function()
		local poweredCount = 0
		forge:addMechUpgradePoweredHook(function()
			poweredCount = poweredCount + 1
		end)

		local pawn = helper.createMockPawn({
			hpCores = { memhack.CORE_TYPE_NORMAL },
			moveCores = { memhack.CORE_TYPE_NONE },
		})
		helper.setupSquadPawns({ [0] = pawn })

		stateTracker:_updateAllStates()
		stateTracker:_resetAllTrackers()
		poweredCount = 0
		stateTracker:_updateAllStates()
		assert.are.equal(1, poweredCount)
		stateTracker:_updateAllStates()
		assert.are.equal(1, poweredCount)
	end)
end)