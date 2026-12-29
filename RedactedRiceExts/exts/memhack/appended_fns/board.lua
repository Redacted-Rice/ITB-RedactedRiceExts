local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Board", memhack.DEBUG.ENABLED)

local function onBoardClassInitialized(BoardClass)
	BoardClass.GetMemhackObj = function(self)
		if not self.memhackObj or memhack.dll.memory.getUserdataAddr(self) ~= self.memhackObj._address then
			self.memhackObj = memhack.structs.Board.new(memhack.dll.memory.getUserdataAddr(self), true)
		end
		return self.memhackObj
	end

	-- Upper case to align with BoardPawn conventions
	BoardClass.GetPodLandingPoint = function(self)
		local point = self:GetMemhackObj():getPodLandingAsPoint()
		return point
	end

	BoardClass.SetPodLandingPoint = function(self, point)
		if type(point) ~= "userdata" or GetUserdataType(point) ~= "Point" then
			logger.logError(
				SUBMODULE,
				"SetPodLandingPoint: expected game Point userdata, got type=%s userdataType=%s",
				type(point),
				type(point) == "userdata" and tostring(GetUserdataType(point)) or "n/a"
			)
			return
		end
		 self:GetMemhackObj():setPodLandingLoc(point)
	end

	-- Whether a point is safe to deploy the given pawn onto matching vanilla logic
	BoardClass.IsSafeForDeployment = function(self, pawn, point, ignoreMechs)
		if type(pawn) ~= "userdata" or GetUserdataType(pawn) ~= "Pawn" then
			logger.logError(
				SUBMODULE,
				"IsSafeForDeployment: expected board Pawn userdata, got type=%s userdataType=%s",
				type(pawn),
				type(pawn) == "userdata" and tostring(GetUserdataType(pawn)) or "n/a"
			)
			return false
		end
		if type(point) ~= "userdata" or GetUserdataType(point) ~= "Point" then
			logger.logError(
				SUBMODULE,
				"IsSafeForDeployment: expected game Point userdata, got type=%s userdataType=%s",
				type(point),
				type(point) == "userdata" and tostring(GetUserdataType(point)) or "n/a"
			)
			return false
		end
		-- Mechs generally can swap with other mechs
		if ignoreMechs == nil then
			ignoreMechs = true
		end

		if not self:IsValid(point) then
			return false
		end

		-- Pylon spaces are not valid deploy targets
		local pylons = self.GetZone and self:GetZone("pylons") or nil
		if pylons and list_contains(extract_table(pylons), point) then
			return false
		end

		local podPoint = self:GetPodLandingPoint()
		if podPoint and self:IsValid(podPoint) and point == podPoint then
			return false
		end

		local terrain = self:GetTerrain(point)
		if terrain == TERRAIN_MOUNTAIN or terrain == TERRAIN_BUILDING then
			return false
		end
		local otherPawn = self:GetPawn(point)
		if otherPawn and otherPawn:GetId() ~= pawn:GetId() and
			not (otherPawn:GetId() <= 2 and ignoreMechs) then
			return false
		end
		if terrain == TERRAIN_HOLE and not pawn:IsFlying() then
			return false
		end

		local isLiquid = terrain == TERRAIN_WATER
			or terrain == TERRAIN_LAVA
			or terrain == TERRAIN_ACID
		if isLiquid and not pawn:IsMassive() then
			return false
		end

		return true
	end

	-------------- BoardPlayer fields wrapped onto Board --------------------
	-- Internally there are different structs for this through Game but for
	-- logical consistency I rdefine them here regardless. All are just
	-- passthroughs to the Game equivalent

	BoardClass.GetTurnResetsRemaining = function(self)
		if Game then
			return Game:GetTurnResetsRemaining()
		end
		return nil
	end

	BoardClass.SetTurnResetsRemaining = function(self, count)
		if Game then
			return Game:SetTurnResetsRemaining(count)
		end
		logger.logError(SUBMODULE, "SetTurnResetsRemaining: Game is not available")
		return false
	end

	BoardClass.AddTurnResetsRemaining = function(self, amount)
		if Game then
			return Game:AddTurnResetsRemaining(amount)
		end
		logger.logError(SUBMODULE, "AddTurnResetsRemaining: Game is not available")
		return false
	end

	BoardClass.GetHoveredPawn = function(self)
		if Game then
			return Game:GetHoveredPawn()
		end
		return nil
	end

	-- Override the modloader version with this which will be more accurate
	-- Keep the original on BoardClass so Game:GetSelectedPawn can fall back to it
	BoardClass._origGetSelectedPawn = BoardClass.GetSelectedPawn
	BoardClass.GetSelectedPawn = function(self)
		if Game then
			return Game:GetSelectedPawn()
		end
		return BoardClass._origGetSelectedPawn(self)
	end

	-- Also add an alias in Board class for api symmetry
	BoardClass.SetSelectedPawn = function(self, pawn)
		if Game then
			Game:SetSelectedPawn(pawn)
			return
		end
		logger.logError(SUBMODULE, "SetSelectedPawn: Game is not available")
	end

	-- Gets the current shown deployment zone. Resets on pawn select/deselect
	BoardClass.GetDeploymentZone = function(self)
		if Game then
			return Game:GetDeploymentZone()
		end
		return {}
	end

	-- Sets the current shown deployment zone. Resets on pawn select/deselect.
	-- Empty tables clear the displayed zone
	BoardClass.SetDeploymentZone = function(self, points)
		if Game then
			return Game:SetDeploymentZone(points)
		end
		logger.logError(SUBMODULE, "SetDeploymentZone: Game is not available")
		return false
	end
end

modApi.events.onBoardClassInitialized:subscribe(onBoardClassInitialized)