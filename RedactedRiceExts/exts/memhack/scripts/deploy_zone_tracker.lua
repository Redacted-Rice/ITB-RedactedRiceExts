-- Fires deploymentPointsRecalculated when the game paints a deploy zone
-- Called when the selected pawn for deployment changes

local deployZoneTracker = {}

local logger = memhack.logger
local debug = memhack.DEBUG.ENABLED and memhack.DEBUG.DEPLOY_ZONE_TRACKER
local SUBMODULE = logger.register("Memhack", "DeployZoneTracker", debug)

-- Shallow list clone so hooks can mutate the working zone without touching vanilla
function deployZoneTracker:_cloneZoneList(points)
	local out = {}
	for i, point in ipairs(points) do
		out[i] = point
	end
	return out
end

function deployZoneTracker:_liveMatches(points)
	if not Game then
		return points == nil or #points == 0
	end
	local boardPlayer = Game:GetMemhackObj():getBoardPlayer()
	if not boardPlayer then
		return points == nil or #points == 0
	end

	local vec = boardPlayer:getDeployPoints()
	if not vec then
		return points == nil or #points == 0
	end
	return vec:listMatches(points or {})
end

function deployZoneTracker:_reset()
end

function deployZoneTracker:_recalculate(pawnId)
	if not Game then
		return
	end

	local defaultZone = Game:GetDeploymentZone()
	if not defaultZone or #defaultZone < 1 then
		return
	end

	local currentZone = self:_cloneZoneList(defaultZone)
	memhack.hooks.fireDeploymentPointsRecalculatedHooks(defaultZone, currentZone, pawnId)

	if not self:_liveMatches(currentZone) then
		Game:SetDeploymentZone(currentZone)
	end
end

return deployZoneTracker
