-- Fires deploymentPointsRecalculated when the game paints a deploy zone
-- Called when the selected pawn for deployment changes

local deployZoneTracker = {}

local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "DeployZoneTracker", memhack.DEBUG.ENABLED)

-- Shallow list clone so hooks can mutate the working zone without touching vanilla
function deployZoneTracker:_cloneZoneList(points)
	local out = {}
	for i, point in ipairs(points) do
		out[i] = point
	end
	return out
end

function deployZoneTracker:_liveMatches(points)
	if not Game or not Game.GetMemhackObj then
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

function deployZoneTracker:_writeLiveZone(points)
	if not Game or not Game.SetDeploymentZone then
		return false
	end
	return Game:SetDeploymentZone(points)
end

function deployZoneTracker:_recalculate()
	if not Game then
		return
	end

	local vanilla = Game:GetDeploymentZone()
	if not vanilla or #vanilla < 1 then
		return
	end

	local currentZone = self:_cloneZoneList(vanilla)
	memhack.hooks.fireDeploymentPointsRecalculatedHooks(vanilla, currentZone)

	if not self:_liveMatches(currentZone) then
		self:_writeLiveZone(currentZone)
	end
end

return deployZoneTracker
