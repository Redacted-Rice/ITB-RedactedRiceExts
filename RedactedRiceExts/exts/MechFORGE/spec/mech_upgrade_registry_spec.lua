local helper = require("helpers/forge_helper")
local forge = helper.forge
local V = forge.VANILLA_UPGRADES

describe("MechFORGE registry", function()
	before_each(function()
		helper.resetState()
	end)

	it("registers a custom upgrade with name and callbacks", function()
		local ok = forge:registerMechUpgrade(V.HEALTH, {
			mechType = "StarMech",
			name = "Custom Reactor",
			onPowered = function() end,
			onUnpowered = function() end,
		})
		assert.is_true(ok)

		local config = forge:getCustomMechUpgradeConfig("StarMech", V.HEALTH)
		assert.is_not_nil(config)
		assert.are.equal("Custom Reactor", config.name)
	end)

	it("rejects mismatched onPowered/onUnpowered pairs", function()
		local ok = forge:registerMechUpgrade(V.MOVE, {
			mechType = "StarMech",
			name = "Label",
			onPowered = function() end,
		})
		assert.is_false(ok)
		assert.is_nil(forge:getCustomMechUpgradeConfig("StarMech", V.MOVE))
	end)

	it("accepts mechType-only registration", function()
		assert.is_true(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "Mech",
			name = "Label",
		}))
	end)

	it("requires name for a standard upgrade", function()
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "Mech",
			tooltip = "TipKey",
		}))
	end)

	it("allows removeUpgrade without a name", function()
		assert.is_true(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "RemovedNoName",
			removeUpgrade = true,
			tooltip = "TipKey",
		}))
		local config = forge:getCustomMechUpgradeConfig("RemovedNoName", V.HEALTH)
		assert.is_nil(config.name)
		assert.are.equal(0, config.coreSlots)
	end)

	it("rejects missing or invalid mechType and slot", function()
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, { name = "Label" }))
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, { mechType = "" }))
		assert.is_false(forge:registerMechUpgrade("bad-slot", { mechType = "Mech" }))
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, "not-a-table"))
	end)

	it("lists mechs with custom upgrades", function()
		forge:registerMechUpgrade(V.HEALTH, { mechType = "MechA", name = "A" })
		forge:registerMechUpgrade(V.MOVE, { mechType = "MechB", name = "B" })

		local mechs = forge:listMechsWithCustomUpgrades()
		table.sort(mechs)
		assert.are.same({ "MechA", "MechB" }, mechs)
	end)

	it("accepts optional tooltip in options", function()
		assert.is_true(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "LabelOnly",
			name = "Reactor",
		}))
		local config = forge:getCustomMechUpgradeConfig("LabelOnly", V.HEALTH)
		assert.is_nil(config.onPowered)
		assert.is_nil(config.tooltip)

		assert.is_true(forge:registerMechUpgrade(V.MOVE, {
			mechType = "WithTip",
			name = "MoveX",
			tooltip = "TipKey",
		}))
		config = forge:getCustomMechUpgradeConfig("WithTip", V.MOVE)
		assert.are.equal("TipKey", config.tooltip)
	end)

	it("rejects empty tooltip strings", function()
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "BadTip",
			name = "L",
			tooltip = "",
		}))
	end)

	it("accepts removeUpgrade and ignores conflicting numCores", function()
		assert.is_true(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "Removed",
			removeUpgrade = true,
			tooltip = "Gone",
		}))
		local config = forge:getCustomMechUpgradeConfig("Removed", V.HEALTH)
		assert.is_true(config.removeUpgrade)
		assert.are.equal(0, config.coreSlots)

		assert.is_true(forge:registerMechUpgrade(V.MOVE, {
			mechType = "RemovedWithCores",
			removeUpgrade = true,
			numCores = 2,
		}))
		config = forge:getCustomMechUpgradeConfig("RemovedWithCores", V.MOVE)
		assert.are.equal(0, config.coreSlots)
	end)

	it("requires numCores greater than 1 when set", function()
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "BadCores",
			name = "L",
			numCores = 1,
		}))
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "BadCores",
			name = "L",
			numCores = 0,
		}))
		assert.is_true(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "Multi",
			name = "L",
			numCores = 2,
		}))
		assert.are.equal(2, forge:getCustomMechUpgradeConfig("Multi", V.HEALTH).coreSlots)
	end)

	it("defaults coreSlots to 1 for a standard registration", function()
		forge:registerMechUpgrade(V.MOVE, { mechType = "DefaultCores", name = "Move" })
		assert.are.equal(1, forge:getCustomMechUpgradeConfig("DefaultCores", V.MOVE).coreSlots)
	end)

	it("defaults mech upgrade priority to DEFAULT_MECH_UPGRADE_PRIORITY", function()
		forge:registerMechUpgrade(V.HEALTH, { mechType = "PriMech", name = "X" })
		local config = forge:getCustomMechUpgradeConfig("PriMech", V.HEALTH)
		assert.are.equal(forge.DEFAULT_MECH_UPGRADE_PRIORITY, config.priority)
	end)

	it("rejects non-numeric options.priority", function()
		assert.is_false(forge:registerMechUpgrade(V.HEALTH, {
			mechType = "BadPri",
			name = "X",
			priority = "high",
		}))
	end)
end)
