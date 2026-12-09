local helper = require("helpers/forge_helper")
local forge = helper.forge
local hooks = forge.hooks

describe("MechFORGE upgrade hooks", function()
	local originalCoreHooks
	local originalPoweredHooks

	before_each(function()
		helper.resetState()
		originalCoreHooks = hooks.mechUpgradeCoreChangedHooks
		originalPoweredHooks = hooks.mechUpgradePoweredHooks
		hooks.mechUpgradeCoreChangedHooks = {}
		hooks.mechUpgradePoweredHooks = {}
		hooks:initBroadcastHooks()
	end)

	after_each(function()
		hooks.mechUpgradeCoreChangedHooks = originalCoreHooks
		hooks.mechUpgradePoweredHooks = originalPoweredHooks
		hooks:initBroadcastHooks()
	end)

	it("fires registered mechUpgradeCoreChanged hooks", function()
		local seen = {}

		local oldConfig = nil
		local newConfig = { name = "Hook upgrade", mechType = "HookMech" }
		forge:addMechUpgradeCoreChangedHook(function(slot, pawn, pawnId, oldCfg, newCfg, oldList, newList)
			table.insert(seen, { slot, pawnId, oldCfg, newCfg, oldList, newList })
		end)

		local pawn = helper.createMockPawn({ mechType = "HookMech" })
		hooks.fireMechUpgradeCoreChangedHooks(
				forge.VANILLA_UPGRADES.HEALTH, pawn, 1, oldConfig, newConfig,
				nil, { memhack.CORE_TYPE_NORMAL })

		assert.are.equal(1, #seen)
		assert.are.equal(forge.VANILLA_UPGRADES.HEALTH, seen[1][1])
		assert.are.equal(1, seen[1][2])
		assert.is_nil(seen[1][3])
		assert.are.equal(newConfig, seen[1][4])
		assert.is_nil(seen[1][5])
		assert.are.same({ memhack.CORE_TYPE_NORMAL }, seen[1][6])
	end)

	it("fires mechUpgradePowered hooks with arguments", function()
		local slotSeen
		local coreSeen

		local config = { name = "Hook move", mechType = "HookMech", coreSlots = 1 }
		forge:addMechUpgradePoweredHook(function(slot, pawn, pawnId, cfg, newList)
			slotSeen = slot
			coreSeen = newList
			assert.are.equal(config, cfg)
		end)

		hooks.fireMechUpgradePoweredHooks(
				forge.VANILLA_UPGRADES.MOVE, {}, 2, config, { memhack.CORE_TYPE_SKILL_BONUS })

		assert.are.equal(forge.VANILLA_UPGRADES.MOVE, slotSeen)
		assert.are.same({ memhack.CORE_TYPE_SKILL_BONUS }, coreSeen)
	end)

	it("passes multi-slot core lists to coreChanged hooks", function()
		local seen = {}

		forge:addMechUpgradeCoreChangedHook(function(slot, _, pawnId, _, _, oldList, newList)
			table.insert(seen, { slot, pawnId, oldList, newList })
		end)

		local oldList = { memhack.CORE_TYPE_NORMAL, memhack.CORE_TYPE_NONE }
		local newList = { memhack.CORE_TYPE_NORMAL, memhack.CORE_TYPE_NORMAL }
		hooks.fireMechUpgradeCoreChangedHooks(
				forge.VANILLA_UPGRADES.HEALTH, {}, 0, nil, nil, oldList, newList)

		assert.are.equal(1, #seen)
		assert.are.same(oldList, seen[1][3])
		assert.are.same(newList, seen[1][4])
	end)
end)
