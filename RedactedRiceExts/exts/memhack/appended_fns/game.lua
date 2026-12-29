local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Game", memhack.DEBUG.ENABLED)

local function onGameClassInitialized(GameClass)
	GameClass.GetMemhackObj = function(self)
		if not self.memhackObj or memhack.dll.memory.getUserdataAddr(self) ~= self.memhackObj._address then
			self.memhackObj = memhack.structs.GameMap.new(memhack.dll.memory.getUserdataAddr(self), true)
		end
		return self.memhackObj
	end

	-- Upper case to align with BoardPawn conventions
	GameClass.GetReputation = function(self)
		local reputation = self:GetMemhackObj():getReputation()
		return reputation
	end

	GameClass.SetReputation = function(self, reputation)
		if type(reputation) ~= "number" then
			logger.logError(SUBMODULE, "Reputation must be a number, got %s", type(reputation))
			return
		end
		 self:GetMemhackObj():setReputation(reputation)
	end

	-- Convenience function to add/subtract reputation
	GameClass.AddReputation = function(self, amount)
		if type(amount) ~= "number" then
			logger.logError(SUBMODULE, "Amount must be a number, got %s", type(amount))
			return
		end
		local obj = self:GetMemhackObj()
		obj:setReputation(obj:getReputation() + amount)
	end

	GameClass.GetCores = function(self)
		return self:GetMemhackObj():getCores()
	end

	GameClass.SetCores = function(self, cores)
		if type(cores) ~= "number" then
			logger.logError(SUBMODULE, "Cores must be a number, got %s", type(cores))
			return
		end
		self:GetMemhackObj():setCores(cores)
	end

	GameClass.AddCores = function(self, amount)
		if type(amount) ~= "number" then
			logger.logError(SUBMODULE, "Amount must be a number, got %s", type(amount))
			return
		end
		local obj = self:GetMemhackObj()
		obj:setCores(obj:getCores() + amount)
	end

	-- Upper case to align with BoardPawn conventions
	GameClass.GetGridPower = function(self)
		local gridPower = self:GetMemhackObj():getGridPower()
		return gridPower
	end

	GameClass.SetGridPower = function(self, gridPower)
		if type(gridPower) ~= "number" then
			logger.logError(SUBMODULE, "GridPower must be a number, got %s", type(gridPower))
			return
		end
		self:GetMemhackObj():setGridPower(gridPower)
	end

	-- Convenience function to add/subtract grid power
	GameClass.AddGridPower = function(self, amount)
		if type(amount) ~= "number" then
			logger.logError(SUBMODULE, "Amount must be a number, got %s", type(amount))
			return
		end
		local obj = self:GetMemhackObj()
		obj:setGridPower(obj:getGridPower() + amount)
	end

	-- Tries to get the active profile from dynamic DLL
	-- can fail in which case it will return nil
	GameClass.TryGetActiveProfile = function(self)
		-- Just create each time instead of caching since this
		-- can change without restarting the game
		return memhack.structs.Profile.tryGetActive()
	end

	-- Tries to get the score for the game using the active profile
	-- can fail (return nil) if the active profile is not found/
	-- the dynamic DLL bound failed
	GameClass.TryGetScore = function(self)
		local profile = self:TryGetActiveProfile()
		if not profile then
			logger.logError(SUBMODULE, "TryGetScore failed: no active profile")
			return nil
		end
		return profile:getScore()
	end

	-- Tries to get the score for the game using the active profile
	-- can fail (returns false) if the active profile is not found/
	-- the dynamic DLL bound failed
	-- Returns true on success, false on failure
	GameClass.TrySetScore = function(self, score)
		if type(score) ~= "number" then
			logger.logError(SUBMODULE, "score must be a number, got %s", type(score))
			return false
		end
		local profile = self:TryGetActiveProfile()
		if not profile then
			logger.logError(SUBMODULE, "SetScore failed: no active profile")
			return false
		end
		profile:setScore(score)
		return true
	end

	-- Tries to add the score for the game using the active profile
	-- can fail (returns false) if the active profile is not found/
	-- the dynamic DLL bound failed
	-- Returns true on success, false on failure
	GameClass.TryAddScore = function(self, amount)
		if type(amount) ~= "number" then
			logger.logError(SUBMODULE, "Amount must be a number, got %s", type(amount))
			return false
		end
		local profile = self:TryGetActiveProfile()
		if not profile then
			logger.logError(SUBMODULE, "AddScore failed: no active profile")
			return false
		end
		profile:setScore(profile:getScore() + amount)
		return true
	end

	-- Gets the memhack storage struct which can be used to read the
	-- current pilots and weapons in storage. Write is not currently
	-- supported due to complexity required and lack of need for it
	GameClass.GetStorage = function(self)
		local storage = self:GetMemhackObj():getResearchControl():getStorage()
		return storage
	end

	-- Get all memhack pilot structs for pilots currently in the squad
	-- Returns array of Pilot structs (up to 3, some mechs may not have pilots)
	-- Order/alignment to pawnId is not guaranteed
	-- All returned pilots will be non-nil
	GameClass.GetSquadPilots = function(self)
		local pilots = {}
		for i = 0, 2 do
			local pawn = self:GetPawn(i)
			if pawn then
				local pilot = pawn:GetPilot()
				if pilot then
					table.insert(pilots, pilot)
				end
			end
		end
		return pilots
	end

	-- Gets all memhack pilot structs for pilots currently in storage
	-- All returned pilots will be non-nil
	GameClass.GetStoragePilots = function(self)
		local allPilots = self:GetStorage():getAllOfType(memhack.structs.StorageObject.TYPE_PILOT)
		-- Filter out any nil pilots. I don't think this should happen but just in case
		local pilots = {}
		for _, pilot in ipairs(allPilots) do
			if pilot then
				table.insert(pilots, pilot)
			end
		end
		return pilots
	end

	-- Gets all memhack pilot structs for pilots that are available currently
	-- This is the squad pilots and storage pilots. This does not include pod
	-- rewards or perfect island rewards that are displayed and have not been
	-- claimed yet
	-- All returned pilots will be non-nil
	GameClass.GetAvailablePilots = function(self)
		-- Both of this already handle/remove nil pilots so we don't need to do that here
		local pilots = self:GetSquadPilots()
		for _, pilot in ipairs(self:GetStoragePilots()) do
			table.insert(pilots, pilot)
		end
		return pilots
	end

	-- Returns the pilot for time pod rewards before they are claimed to
	-- your storage. If there is no pilot or the pod UI is not open, will
	-- return nil
	GameClass.GetPodRewardPilot = function(self)
		local pilot = self:GetMemhackObj():getVictoryScreen():getPodRewardPilot()
		return pilot
	end

	-- Returns the pilot for perfect island rewards before they are claimed to
	-- your storage. If there is no pilot or the perfect reward UI is not open, will
	-- return nil
	-- Actually not sure if this will still work if the reward UI is "minimized" or not
	GameClass.GetPerfectIslandRewardPilot = function(self)
		local pilot = self:GetMemhackObj():getUnknownObj1():getPerfectIslandRewardPilot()
		return pilot
	end

	-- True when the inbetween mission upgrade screen is open
	-- This is detected by checking if a pawn is selected on it. This seems reliable
	GameClass.IsUpgradeMenuOpen = function(self)
		return self:GetUpgradeSelectedPawnId() ~= nil
	end

	-- In between mission upgrade menu selected pawn
	GameClass.GetUpgradeSelectedPawnId = function(self)
		local selected = self:GetMemhackObj():getUpgradeSelectedPawn()
		if selected >= 0 and selected <= 2 then
			return selected
		else
			return nil
		end
	end

	-- In between mission upgrade menu selected pawn
	GameClass.GetUpgradeSelectedPawn = function(self)
		local pawnId = self:GetUpgradeSelectedPawnId()
		if pawnId == nil then
			return nil
		end
		return self:GetPawn(pawnId)
	end

	-- Legacy API - rerouted to GetUpgradeSelectedPawnId
	-- In between mission upgrade menu selected pawn
	GameClass.GetStrategySelectedPawn = function(self)
		return self:GetUpgradeSelectedPawnId()
	end

	-- Number of turn resets remaining
	GameClass.GetTurnResetsRemaining = function(self)
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			return nil
		end
		return boardPlayer:getTurnResetsRemaining()
	end

	GameClass.SetTurnResetsRemaining = function(self, count)
		if type(count) ~= "number" then
			logger.logError(SUBMODULE, "TurnResetsRemaining must be a number, got %s", type(count))
			return false
		end
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			logger.logError(SUBMODULE, "SetTurnResetsRemaining: BoardPlayer is not available")
			return false
		end
		boardPlayer:setTurnResetsRemaining(count)
		return true
	end

	GameClass.AddTurnResetsRemaining = function(self, amount)
		if type(amount) ~= "number" then
			logger.logError(SUBMODULE, "Amount must be a number, got %s", type(amount))
			return false
		end
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			logger.logError(SUBMODULE, "AddTurnResetsRemaining: BoardPlayer is not available")
			return false
		end
		boardPlayer:setTurnResetsRemaining(boardPlayer:getTurnResetsRemaining() + amount)
		return true
	end

	-- In mission selected pawn
	GameClass.GetSelectedPawn = function(self)
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			-- Try to fallback to board version
			return Board and Board._origGetSelectedPawn and Board._origGetSelectedPawn(Board) or nil
		end

		local memPawn = boardPlayer:_getSelectedPawn()
		if not memPawn then
			-- Try to fallback to board version
			return Board and Board._origGetSelectedPawn and Board._origGetSelectedPawn(Board) or nil
		end

		-- Convert it to a vanilla pawn for API consistency
		return memPawn:toVanilla()
	end

	-- Pawn being hovered over with the cursor. Still valid even if a pawn is selected
	-- Returns nil if nothing is hovered.
	GameClass.GetHoveredPawn = function(self)
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			return nil
		end

		local memPawn = boardPlayer:_getHoveredPawn()
		if not memPawn then
			return nil
		end

		-- Convert it to a vanilla pawn for API consistency
		return memPawn:toVanilla()
	end

	-- Gets the current shown deployment zone. Resets on pawn select/deselect
	GameClass.GetDeploymentZone = function(self)
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			return {}
		end
		local vec = boardPlayer:getDeployPoints()
		if not vec then
			return {}
		end
		local memPoints = vec:getAll()
		local points = {}
		for i, memPoint in ipairs(memPoints) do
			points[i] = memPoint:get()
		end
		return points
	end

	-- Sets the current shown deployment zone. Resets on pawn select/deselect.
	-- Empty tables clear the displayed zone
	GameClass.SetDeploymentZone = function(self, points)
		if type(points) ~= "table" then
			logger.logError(SUBMODULE, "SetDeploymentZone: expected point list")
			return false
		end
		local boardPlayer = self:GetMemhackObj():getBoardPlayer()
		if not boardPlayer then
			logger.logError(SUBMODULE, "SetDeploymentZone: BoardPlayer is not available")
			return false
		end
		return boardPlayer:getDeployPoints():setListResizingIfNeeded(points)
	end

	GameClass.SetSelectedPawn = function(self, pawn)
		if type(pawn) ~= "userdata" or GetUserdataType(pawn) ~= "Pawn" then
			logger.logError(
				SUBMODULE,
				"SetSelectedPawn: expected board Pawn userdata, got type=%s userdataType=%s",
				type(pawn),
				type(pawn) == "userdata" and tostring(GetUserdataType(pawn)) or "n/a"
			)
			return
		end

		local gameMap = self:GetMemhackObj()
		local boardPlayer = gameMap:getBoardPlayer()
		if not boardPlayer then
			logger.logError(SUBMODULE, "SetSelectedPawn: BoardPlayer is not available")
			return
		end

		-- Ensure we can get the new pawn
		local newPawn = pawn:GetMemhackObj()
		if not newPawn then
			logger.logError(SUBMODULE, "SetSelectedPawn: could not get memhack object for pawn")
			return
		end

		-- If we already have a selected pawn, deselect it
		local current = boardPlayer:_getSelectedPawn()
		if current then
			current:_setSelected(false)
		end

		-- Set the new selected pawn
		newPawn:_setSelected(true)
		boardPlayer:_setSelectedPawnPtr(newPawn._address)
	end
end

modApi.events.onGameClassInitialized:subscribe(onGameClassInitialized)