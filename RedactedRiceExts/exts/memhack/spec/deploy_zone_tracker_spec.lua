-- Tests for deploy_zone_tracker.lua

local specHelper = require("helpers/spec_helper")

local memhack = specHelper.initMemhack()
local tracker = memhack._subobjects.deployZoneTracker

describe("DeployZoneTracker", function()
	local liveZone
	local zoneCalls
	local pawnSpaces

	local function P(x, y)
		return Point(x, y)
	end

	local function cloneList(points)
		local out = {}
		for i, point in ipairs(points) do
			out[i] = point
		end
		return out
	end

	local function zonesMatch(a, b)
		if #a ~= #b then
			return false
		end
		for i = 1, #a do
			if a[i].x ~= b[i].x or a[i].y ~= b[i].y then
				return false
			end
		end
		return true
	end

	before_each(function()
		liveZone = {}
		zoneCalls = {}
		tracker:_reset()

		local pointMt = {
			__eq = function(a, b)
				return a and b and a.x == b.x and a.y == b.y
			end,
		}
		_G.Point = function(x, y)
			return setmetatable({ x = x, y = y }, pointMt)
		end

		-- Undeployed pawns have no space (nil), not an OOB sentinel
		pawnSpaces = {
			[0] = nil,
			[1] = nil,
			[2] = nil,
		}

		_G.Board = {
			GetPawn = function(_, pawnId)
				return {
					GetSpace = function()
						return pawnSpaces[pawnId]
					end,
				}
			end,
			IsValid = function(_, space)
				return space ~= nil
			end,
		}

		local deployPoints = {
			listMatches = function(_, points)
				return zonesMatch(liveZone, points or {})
			end,
		}
		_G.Game = {
			GetMemhackObj = function()
				return {
					getBoardPlayer = function()
						return {
							getDeployPoints = function()
								return deployPoints
							end,
						}
					end,
				}
			end,
			GetDeploymentZone = function()
				return cloneList(liveZone)
			end,
			SetDeploymentZone = function(_, points)
				liveZone = cloneList(points)
				return true
			end,
		}

		memhack.hooks.fireDeploymentPointsRecalculatedHooks = function(defaultZone, currentZone, pawnId)
			table.insert(zoneCalls, {
				defaultZone = cloneList(defaultZone),
				currentZone = currentZone,
				pawnId = pawnId,
			})
		end
	end)

	it("uses the live in-memory zone as the hook baseline and stores it", function()
		liveZone = { P(1, 1), P(2, 2) }
		tracker:_recalculate(0)

		assert.are.equal(1, #zoneCalls)
		assert.are.equal(2, #zoneCalls[1].defaultZone)
		assert.are.equal(0, zoneCalls[1].pawnId)
		assert.are.equal(2, #tracker._zonesByPawn[0])
		assert.are.equal(1, tracker._zonesByPawn[0][1].x)
	end)

	it("writes back when hooks mutate currentZone", function()
		liveZone = { P(0, 0) }

		memhack.hooks.fireDeploymentPointsRecalculatedHooks = function(defaultZone, currentZone, pawnId)
			table.insert(zoneCalls, {
				defaultZone = cloneList(defaultZone),
				currentZone = currentZone,
				pawnId = pawnId,
			})
			currentZone[2] = P(9, 9)
		end

		tracker:_recalculate(1)
		assert.are.equal(2, #liveZone)
		assert.are.equal(9, liveZone[2].x)
		assert.are.equal(9, tracker._zonesByPawn[1][2].x)
	end)

	it("removes an uncalculated other pawn's space as unswappable", function()
		liveZone = { P(0, 0), P(3, 3) }
		pawnSpaces[0] = P(1, 1)
		pawnSpaces[1] = P(3, 3)

		tracker:_recalculate(0)
		assert.are.equal(1, #liveZone)
		assert.are.equal(0, liveZone[1].x)
		assert.is_nil(tracker._zonesByPawn[1])
	end)

	it("keeps another pawn's space when current space is in their saved zone", function()
		liveZone = { P(0, 0), P(3, 3) }
		pawnSpaces[0] = P(1, 1)
		pawnSpaces[1] = P(3, 3)
		tracker._zonesByPawn[1] = { P(1, 1), P(4, 4) }

		tracker:_recalculate(0)
		assert.are.equal(2, #liveZone)
		assert.are.equal(3, liveZone[2].x)
	end)

	it("removes another pawn's space when current space is not in their saved zone", function()
		liveZone = { P(0, 0), P(3, 3) }
		pawnSpaces[0] = P(1, 1)
		pawnSpaces[1] = P(3, 3)
		tracker._zonesByPawn[1] = { P(5, 5) }

		tracker:_recalculate(0)
		assert.are.equal(1, #liveZone)
		assert.are.equal(0, liveZone[1].x)
	end)

	it("does not drop a zone point when another pawn sits outside the zone", function()
		liveZone = { P(0, 0), P(1, 1), P(2, 2) }
		pawnSpaces[0] = P(0, 0)
		pawnSpaces[1] = P(9, 9) -- outside the current deploy list

		tracker:_recalculate(0)
		assert.are.equal(3, #liveZone)
		assert.are.equal(2, liveZone[3].x)
	end)

	it("clears stored zones on reset", function()
		liveZone = { P(0, 0) }
		tracker:_recalculate(0)
		assert.are.equal(1, #tracker._zonesByPawn[0])
		tracker:_reset()
		assert.is_nil(tracker._zonesByPawn[0])
	end)

	it("does nothing when the live zone is empty", function()
		liveZone = {}
		tracker:_recalculate(0)
		assert.are.equal(0, #zoneCalls)
		assert.is_nil(tracker._zonesByPawn[0])
	end)
end)

describe("deploymentPointsRecalculated hooks", function()
	local hooks = memhack.hooks
	local originalHooks
	local fireFunc

	before_each(function()
		_G.Point = function(x, y)
			return { x = x, y = y }
		end
		originalHooks = hooks.deploymentPointsRecalculatedHooks
		hooks.deploymentPointsRecalculatedHooks = {}
		fireFunc = hooks:buildBroadcastFunc("deploymentPointsRecalculatedHooks", nil, nil, "test")
	end)

	after_each(function()
		hooks.deploymentPointsRecalculatedHooks = originalHooks
	end)

	it("runs lower priority hooks first and mutates currentZone in place", function()
		local order = {}

		hooks:addDeploymentPointsRecalculatedHook(function(defaultZone, currentZone, pawnId)
			table.insert(order, "late")
			assert.are.equal(5, currentZone[1].x)
			assert.are.equal(2, defaultZone[1].x)
			assert.are.equal(0, pawnId)
		end, 200)

		hooks:addDeploymentPointsRecalculatedHook(function(defaultZone, currentZone, pawnId)
			table.insert(order, "early")
			assert.are.equal(0, pawnId)
			currentZone[1] = Point(5, 6)
		end, 10)

		local defaultZone = { Point(2, 2) }
		local currentZone = { Point(2, 2) }
		fireFunc(defaultZone, currentZone, 0)

		assert.are.same({ "early", "late" }, order)
		assert.are.equal(1, #currentZone)
		assert.are.equal(5, currentZone[1].x)
		assert.are.equal(6, currentZone[1].y)
		assert.are.equal(2, defaultZone[1].x)
	end)
end)
