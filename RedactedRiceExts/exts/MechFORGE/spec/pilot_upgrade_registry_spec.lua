local helper = require("helpers/forge_helper")
local forge = helper.forge
local V = forge.VANILLA_UPGRADES

describe("MechFORGE pilot upgrades via registerMechUpgrade", function()
	before_each(function()
		helper.resetState()
	end)

	it("registers pilot upgrades with options.pilotId", function()
		assert.is_true(forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_Luke",
			name = "Force Reactor",
		}))

		local config = forge:getCustomPilotUpgradeConfig("Pilot_Luke", V.HEALTH)
		assert.are.equal("Force Reactor", config.name)
		assert.are.equal(1, config.coreSlots)
		assert.are.equal(forge.DEFAULT_PILOT_UPGRADE_PRIORITY, config.priority)
	end)

	it("rejects both mechType and pilotId", function()
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "Mech",
			pilotId = "Pilot_Luke",
			name = "X",
		}))
	end)

	it("prefers lower priority config when mech and pilot both match", function()
		forge:registerMechUpgrade(V.HEALTH, {
			mechType = "GenericMech",
			name = "Mech Reactor",
		})
		forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_Luke",
			name = "Pilot Reactor",
		})

		local pawn = helper.createMockPawn({
			mechType = "GenericMech",
			pilotId = "Pilot_Luke",
		})

		local config = forge:getUpgradeConfigForPawn(pawn, V.HEALTH)
		assert.are.equal("Pilot Reactor", config.name)
	end)

	it("lets mech config win when priority is lower than pilot default", function()
		forge:registerMechUpgrade(V.HEALTH, {
			mechType = "GenericMech",
			name = "Mech Reactor",
			priority = 25,
		})
		forge:registerMechUpgrade(V.HEALTH, {
			pilotId = "Pilot_Luke",
			name = "Pilot Reactor",
		})

		local pawn = helper.createMockPawn({
			mechType = "GenericMech",
			pilotId = "Pilot_Luke",
		})

		assert.are.equal("Mech Reactor",
			forge:getUpgradeConfigForPawn(pawn, V.HEALTH).name)
	end)

	it("falls back to mech type when the pilot has no override", function()
		forge:registerMechUpgrade(V.MOVE, {
			mechType = "GenericMech",
			name = "Mech Jets",
		})

		local pawn = helper.createMockPawn({
			mechType = "GenericMech",
			pilotId = "Pilot_NoForge",
		})

		assert.are.equal("Mech Jets",
				forge:getUpgradeConfigForPawn(pawn, V.MOVE).name)
	end)

	it("lists pilots with custom upgrades", function()
		forge:registerMechUpgrade(V.HEALTH, { pilotId = "Pilot_A", name = "A" })
		forge:registerMechUpgrade(V.MOVE, { pilotId = "Pilot_B", name = "B" })

		local pilots = forge:listPilotsWithCustomUpgrades()
		table.sort(pilots)
		assert.are.same({ "Pilot_A", "Pilot_B" }, pilots)
	end)
end)
