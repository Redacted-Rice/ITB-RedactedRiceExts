local helper = require("helpers/forge_helper")
local forge = helper.forge
local manager = forge._subobjects.manager
local registry = forge._subobjects.registry
local utils = forge._subobjects.utils
local V = forge.VANILLA_UPGRADES

describe("MechFORGE upgrade manager", function()
	before_each(function()
		helper.resetState()
	end)

	describe("vanilla bonus compensation", function()
		it("subtracts and restores max health for custom upgrades at full HP", function()
			helper.setUpgradeMenuOpen(true)
			local pawn = helper.createMockPawn({
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 5,
			})
			local config = { label = "Custom HP" }

			manager:_adjustVanillaHealthBonus(pawn, config, false)
			assert.are.equal(3, pawn:GetMaxBaseHealth())
			assert.are.equal(3, pawn:GetMaxHealth())
			assert.are.equal(3, pawn:GetHealth())

			manager:_adjustVanillaHealthBonus(pawn, config, true)
			assert.are.equal(5, pawn:GetMaxBaseHealth())
			assert.are.equal(5, pawn:GetMaxHealth())
			assert.are.equal(5, pawn:GetHealth())
		end)

		it("only adjusts maxBase health outside the upgrade menu", function()
			helper.setUpgradeMenuOpen(false)
			local pawn = helper.createMockPawn({
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 4,
			})
			manager:_adjustVanillaHealthBonus(pawn, { label = "Custom HP" }, false)
			assert.are.equal(3, pawn:GetMaxBaseHealth())
			assert.are.equal(5, pawn:GetMaxHealth())
			assert.are.equal(4, pawn:GetHealth())
		end)

		it("sets mission max and current HP when upgrade menu is open", function()
			helper.setUpgradeMenuOpen(true)
			local config = { label = "Custom HP" }

			local damaged = helper.createMockPawn({
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 2,
			})
			manager:_adjustVanillaHealthBonus(damaged, config, false)
			assert.are.equal(3, damaged:GetMaxHealth())
			assert.are.equal(3, damaged:GetHealth())

			local overMax = helper.createMockPawn({
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 4,
			})
			manager:_adjustVanillaHealthBonus(overMax, config, false)
			assert.are.equal(3, overMax:GetMaxHealth())
			assert.are.equal(3, overMax:GetHealth())
		end)

		it("does not change mission HP when restoring max base health outside the upgrade menu", function()
			helper.setUpgradeMenuOpen(false)
			local pawn = helper.createMockPawn({
				maxBaseHealth = 3,
				maxHealth = 3,
				health = 2,
			})
			manager:_adjustVanillaHealthBonus(pawn, { label = "Custom HP" }, true)
			assert.are.equal(5, pawn:GetMaxBaseHealth())
			assert.are.equal(3, pawn:GetMaxHealth())
			assert.are.equal(2, pawn:GetHealth())
		end)

		it("subtracts and restores raw move speed", function()
			local pawn = helper.createMockPawn({ rawMoveSpeed = 0 })
			local config = { label = "Custom Move" }

			manager:_adjustVanillaMoveBonus(pawn, config, false)
			assert.are.equal(-1, pawn:GetRawMoveSpeed())

			manager:_adjustVanillaMoveBonus(pawn, config, true)
			assert.are.equal(0, pawn:GetRawMoveSpeed())
		end)

		it("does not adjust vanilla health when removeUpgrade is registered", function()
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "RemovedMech",
				removeUpgrade = true,
			})
			helper.setUpgradeMenuOpen(true)
			local pawn = helper.createMockPawn({
				mechType = "RemovedMech",
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 5,
			})

			local config = registry:getUpgradeConfigForPawn(pawn, V.HEALTH)
			forge.hooks.fireMechUpgradePoweredHooks(V.HEALTH, pawn, 0, config, {})

			assert.are.equal(5, pawn:GetMaxBaseHealth())
		end)

		it("uses pilot upgrade callbacks when a pilot override is equipped", function()
			local poweredCount = 0
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "PilotMgrMech",
				name = "Mech upgrade",
				onPowered = function()
					poweredCount = poweredCount + 100
				end,
				onUnpowered = function() end,
			})
			forge:registerMechUpgrade(V.HEALTH, {
				pilotId = "Pilot_Forge",
				name = "Pilot upgrade",
				onPowered = function()
					poweredCount = poweredCount + 1
				end,
				onUnpowered = function() end,
			})

			local pawn = helper.createMockPawn({
				mechType = "PilotMgrMech",
				pilotId = "Pilot_Forge",
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 5,
			})
			helper.setUpgradeMenuOpen(true)

			local config = registry:getUpgradeConfigForPawn(pawn, V.HEALTH)
			forge.hooks.fireMechUpgradePoweredHooks(
					V.HEALTH, pawn, 0, config, { memhack.CORE_TYPE_NORMAL })

			assert.are.equal(1, poweredCount)
			assert.are.equal(3, pawn:GetMaxBaseHealth())
		end)

		it("runs registered onPowered via event wiring when core hook fires", function()
			local poweredCount = 0
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "MgrMech",
				name = "Core upgrade",
				onPowered = function()
					poweredCount = poweredCount + 1
				end,
				onUnpowered = function() end,
			})

			local pawn = helper.createMockPawn({
				mechType = "MgrMech",
				maxBaseHealth = 5,
				maxHealth = 5,
				health = 5,
			})

			local config = registry:getUpgradeConfigForPawn(pawn, V.HEALTH)
			forge.hooks.fireMechUpgradePoweredHooks(
					V.HEALTH, pawn, 0, config, { memhack.CORE_TYPE_NORMAL })

			assert.are.equal(1, poweredCount)
			assert.are.equal(3, pawn:GetMaxBaseHealth())
		end)

		it("runs onCoreChanged once when the active config is unchanged", function()
			local changedCount = 0
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "CoreChangedMech",
				name = "Core upgrade",
				onCoreChanged = function()
					changedCount = changedCount + 1
				end,
			})

			local pawn = helper.createMockPawn({ mechType = "CoreChangedMech" })
			local config = registry:getUpgradeConfigForPawn(pawn, V.HEALTH)
			forge.hooks.fireMechUpgradeCoreChangedHooks(
					V.HEALTH, pawn, 0, config, config,
					{ memhack.CORE_TYPE_NONE }, { memhack.CORE_TYPE_NORMAL })

			assert.are.equal(1, changedCount)
		end)

		it("runs onCoreChanged on both configs when the active config changes", function()
			local seen = {}
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "DualCoreMech",
				name = "Mech upgrade",
				onCoreChanged = function(config)
					seen[config.name] = (seen[config.name] or 0) + 1
				end,
			})
			forge:registerMechUpgrade(V.HEALTH, {
				pilotId = "Pilot_Dual",
				name = "Pilot upgrade",
				onCoreChanged = function(config)
					seen[config.name] = (seen[config.name] or 0) + 1
				end,
			})

			local mechConfig = registry:getCustomMechUpgradeConfig("DualCoreMech", V.HEALTH)
			local pilotConfig = registry:getCustomPilotUpgradeConfig("Pilot_Dual", V.HEALTH)
			forge.hooks.fireMechUpgradeCoreChangedHooks(
					V.HEALTH, {}, 0, mechConfig, pilotConfig,
					{ memhack.CORE_TYPE_NORMAL }, { memhack.CORE_TYPE_NORMAL })

			assert.are.equal(1, seen["Mech upgrade"])
			assert.are.equal(1, seen["Pilot upgrade"])
		end)
	end)

	describe("reconcile core layouts", function()
		it("noops when slot count matches and cores are not partial", function()
			local pawn = helper.createMockPawn({
				hpCores = {
					memhack.CORE_TYPE_NONE,
					memhack.CORE_TYPE_NONE,
				},
			})

			assert.is_false(manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 2))
		end)

		it("fills when vanilla leaves a single core in a multi-core layout after power-on", function()
			local pawn = helper.createMockPawn({
				mechType = "SingleAssignMech",
				hpCores = { memhack.CORE_TYPE_SKILL_BONUS },
			})

			manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 2)

			assert.are.same({
				memhack.CORE_TYPE_SKILL_BONUS,
				memhack.CORE_TYPE_NORMAL,
			}, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
		end)

		it("fills partial multi-core layouts when the core pool has spare cores", function()
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "FillMech",
				name = "Heavy Plating",
				numCores = 3,
			})
			local pawn = helper.createMockPawn({
				mechType = "FillMech",
				hpCores = {
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_NONE,
					memhack.CORE_TYPE_NONE,
				},
			})

			manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 3)

			assert.are.same({
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NORMAL,
			}, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
		end)

		it("clears powered slots when the pool cannot fill the layout", function()
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "ClearMech",
				name = "Heavy Plating",
				numCores = 3,
			})
			local unassigned = {}
			local pawn = helper.createMockPawn({
				mechType = "ClearMech",
				hpCores = {
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_NONE,
					memhack.CORE_TYPE_NONE,
				},
				assignMechCore = function()
					return memhack.CORE_TYPE_NONE
				end,
				unassignMechCore = function(_, coreType)
					table.insert(unassigned, coreType)
					return coreType
				end,
			})

			manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 3)

			assert.are.same({
				memhack.CORE_TYPE_NONE,
				memhack.CORE_TYPE_NONE,
				memhack.CORE_TYPE_NONE,
			}, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
			assert.are.same({ memhack.CORE_TYPE_NORMAL }, unassigned)
		end)

		it("returns dropped cores to the pool when shrinking below current layout size", function()
			local unassigned = {}
			local pawn = helper.createMockPawn({
				hpCores = {
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_SKILL_BONUS,
				},
				unassignMechCore = function(_, coreType)
					table.insert(unassigned, coreType)
					return coreType
				end,
			})

			manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 1)

			assert.are.same({ memhack.CORE_TYPE_NORMAL },
					utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
			assert.are.same({ memhack.CORE_TYPE_SKILL_BONUS }, unassigned)
		end)

		it("grows with empty sockets when the layout is unpowered", function()
			local assigned = 0
			local pawn = helper.createMockPawn({
				hpCores = {},
				assignMechCore = function()
					assigned = assigned + 1
					return memhack.CORE_TYPE_NORMAL
				end,
			})

			assert.is_true(manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 1))

			assert.are.same({ memhack.CORE_TYPE_NONE },
					utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
			assert.are.equal(0, assigned)
		end)

		it("shrinks innate cores to length zero when required core count is zero", function()
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "ZeroCoreMech",
				removeUpgrade = true,
			})
			local unassigned = {}
			local pawn = helper.createMockPawn({
				mechType = "ZeroCoreMech",
				hpCores = { memhack.CORE_TYPE_NORMAL },
				unassignMechCore = function(_, coreType)
					table.insert(unassigned, coreType)
					return coreType
				end,
			})

			assert.is_true(manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 0))
			assert.are.same({}, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
			assert.are.same({ memhack.CORE_TYPE_NORMAL }, unassigned)
			assert.is_false(utils.isMechUpgradePowered(pawn, V.HEALTH))

			assert.is_false(manager:_reconcileCustomCoreUpgrade(pawn, V.HEALTH, 0))
		end)

		it("reconcileCustomCoreUpgrade uses registered numCores", function()
			forge:registerMechUpgrade(V.HEALTH, {
				mechType = "WrapMech",
				name = "Heavy Plating",
				numCores = 2,
			})
			local pawn = helper.createMockPawn({
				mechType = "WrapMech",
				hpCores = {
					memhack.CORE_TYPE_NORMAL,
					memhack.CORE_TYPE_NONE,
				},
			})

			manager:reconcileCustomCoreUpgrade(pawn, V.HEALTH)

			assert.are.same({
				memhack.CORE_TYPE_NORMAL,
				memhack.CORE_TYPE_NORMAL,
			}, utils.getMechUpgradeMemhackCores(pawn, V.HEALTH):getList())
		end)
	end)
end)
