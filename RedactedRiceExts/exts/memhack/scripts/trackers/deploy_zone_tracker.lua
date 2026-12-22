-- Fires deploymentPointsRecalculated when the game paints a deploy zone
-- Called when the selected pawn for deployment changes

local deployZoneTracker = {}

local logger = memhack.logger
local debug = memhack.DEBUG.ENABLED and memhack.DEBUG.DEPLOY_ZONE_TRACKER
local SUBMODULE = logger.register("Memhack", "DeployZoneTracker", debug)

-- pawnId -> last calculated deploy point list for that pawn
deployZoneTracker._zonesByPawn = nil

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
	self._zonesByPawn = {}
end

function deployZoneTracker:_findPointIndex(points, space)
	if not points or not space then
		return nil
	end
	for i, point in ipairs(points) do
		if point == space then
			return i
		end
	end
	return nil
end

-- After hoooks we need to prevent pawns from invalidly swapping places
-- as vanilla does not expect/handle this
function deployZoneTracker:_preventInvalidSwaps(zone, selectedPawnId)
	if selectedPawnId == nil or not Board then
		return
	end

	if not self._zonesByPawn then
		self._zonesByPawn = {}
	end

	local currentSpace = Board:GetPawn(selectedPawnId):GetSpace()
	for otherId = 0, 2 do
		if otherId ~= selectedPawnId then
			-- See if is already deployed
			local otherSpace = Board:GetPawn(otherId):GetSpace()
			if otherSpace and Board:IsValid(otherSpace) then
				-- If it is deployed, check if it can be in our current space
				-- because if it can't we need to prevent swapping so it
				-- doesn't end up in an invalid space for it
				local otherZone = self._zonesByPawn[otherId]
				local canSwap = self:_findPointIndex(otherZone, currentSpace) ~= nil
				if not canSwap then
					local otherIdx = self:_findPointIndex(zone, otherSpace)
					-- Remove nil index causes the last to be removed... 
					-- we need to check for that first
					if otherIdx then
						table.remove(zone, otherIdx)
					end
				end
			end
		end
	end
end

function deployZoneTracker:_recalculate(pawnId)
	if not Game then
		return
	end

	if not self._zonesByPawn then
		self._zonesByPawn = {}
	end

	local defaultZone = Game:GetDeploymentZone()
	if not defaultZone or #defaultZone < 1 then
		return
	end

	local currentZone = self:_cloneZoneList(defaultZone)
	memhack.hooks.fireDeploymentPointsRecalculatedHooks(defaultZone, currentZone, pawnId)

	if pawnId ~= nil then
		self._zonesByPawn[pawnId] = self:_cloneZoneList(currentZone)
	end

	-- Remove any pawns we want to prevent swapping for after we
	-- store the list as these aren't real modifications
	self:_preventInvalidSwaps(currentZone, pawnId)

	if not self:_liveMatches(currentZone) then
		Game:SetDeploymentZone(currentZone)
	end
end

return deployZoneTracker
