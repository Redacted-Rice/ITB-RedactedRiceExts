local helper = require("helpers/forge_helper")
local utils = helper.forge._subobjects.utils
local V = helper.forge.VANILLA_UPGRADES

describe("MechFORGE utils", function()
	before_each(function()
		helper.resetState()
	end)

	describe("isValidUpgradeSlot", function()
		it("accepts health and move slots", function()
			assert.is_true(utils.isValidUpgradeSlot(V.HEALTH))
			assert.is_true(utils.isValidUpgradeSlot(V.MOVE))
		end)

		it("rejects unknown slots", function()
			assert.is_false(utils.isValidUpgradeSlot("weapon"))
			assert.is_false(utils.isValidUpgradeSlot(nil))
		end)
	end)

	describe("isMechUpgradeCoresPowered", function()
		it("returns false for nil lists", function()
			assert.is_false(utils.isMechUpgradeCoresPowered(nil))
		end)

		it("returns false for non-table values", function()
			assert.is_false(utils.isMechUpgradeCoresPowered(1))
		end)

		it("treats an empty table as unpowered", function()
			assert.is_false(utils.isMechUpgradeCoresPowered({}))
		end)

		it("requires every list entry to be powered", function()
			assert.is_false(utils.isMechUpgradeCoresPowered({
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NONE,
			}))
			assert.is_true(utils.isMechUpgradeCoresPowered({
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_SKILL_BONUS,
			}))
		end)
	end)

	describe("isCorePowered", function()
		it("treats CORE_TYPE_NONE and nil as unpowered", function()
			assert.is_false(utils.isCorePowered(nil))
			assert.is_false(utils.isCorePowered(memhack.CORE_TYPE_NONE))
		end)

		it("treats other core values as powered", function()
			assert.is_true(utils.isCorePowered(memhack.CORE_TYPE_NORMAL))
			assert.is_true(utils.isCorePowered(memhack.CORE_TYPE_SKILL_BONUS))
		end)
	end)

	describe("getMechUpgradeMemhackCores", function()
		it("reads hp and move core lists from pawn", function()
			local pawn = helper.createMockPawn({
				hpCores = { memhack.CORE_TYPE_NORMAL },
				moveCores = { memhack.CORE_TYPE_NONE },
			})

			assert.are.same({ memhack.CORE_TYPE_NORMAL },
					utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
			assert.are.same({ memhack.CORE_TYPE_NONE },
					utils.getMechUpgradeMemhackCores(pawn, V.MOVE):getList())
		end)

		it("reads multi-slot innate lists at full length", function()
			local pawn = helper.createMockPawn({
				hpCores = {
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_SKILL_BONUS,
				},
				moveCores = {
					memhack.CORE_TYPE_NONE,
					memhack.CORE_TYPE_NONE,
				},
			})

			assert.are.equal(2, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getSize())
			assert.is_false(utils.isMechUpgradePowered(pawn, V.MOVE))
			assert.is_true(utils.isMechUpgradePowered(pawn, V.HEALTH))
		end)

		it("returns nil for missing pawn or unsupported slot", function()
			assert.is_nil(utils.getMechUpgradeMemhackCores(nil, V.HEALTH))
			assert.is_nil(utils.getMechUpgradeMemhackCores(helper.createMockPawn(), "bad"))
		end)
	end)

	describe("getPilotId", function()
		it("reads pilot id from pawn GetPilot memhack struct", function()
			local pawn = helper.createMockPawn({ pilotId = "Pilot_Test" })
			assert.are.equal("Pilot_Test", utils.getPilotId(pawn))
		end)

		it("returns nil when no pilot is assigned", function()
			assert.is_nil(utils.getPilotId(helper.createMockPawn()))
		end)
	end)

	describe("getMechType", function()
		it("returns non-empty pawn type strings", function()
			local pawn = helper.createMockPawn({ mechType = "PrimeMech" })
			assert.are.equal("PrimeMech", utils.getMechType(pawn))
		end)

		it("returns nil for empty type", function()
			local pawn = helper.createMockPawn({ mechType = "" })
			assert.is_nil(utils.getMechType(pawn))
		end)
	end)

	describe("isMechUpgradePowered", function()
		it("reflects live core lists on the pawn", function()
			local pawn = helper.createMockPawn({
				hpCores = { memhack.CORE_TYPE_NORMAL },
				moveCores = { memhack.CORE_TYPE_NONE },
			})
			assert.is_true(utils.isMechUpgradePowered(pawn, V.HEALTH))
			assert.is_false(utils.isMechUpgradePowered(pawn, V.MOVE))
		end)
	end)

	describe("resolveText", function()
		before_each(function()
			_G.GetText = function(id)
				return id
			end
		end)

		it("resolves function labels with the pawn before lookup", function()
			local pawn = helper.createMockPawn({ mechType = "FnMech" })
			local label = utils.resolveText(function(p)
				return p:GetType() .. "_Label"
			end, pawn)
			assert.are.equal("FnMech_Label", label)
		end)

		it("returns nil for nil label", function()
			assert.is_nil(utils.resolveText(nil, helper.createMockPawn()))
		end)
	end)
end)