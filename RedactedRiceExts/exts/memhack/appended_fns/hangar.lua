local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Hangar", memhack.DEBUG.ENABLED)

local hangar = modApi.hangar

function hangar._patchForMemhack()
	-- Make "public" function for refreshing selected mechs
	function hangar.refreshSelectedMechs()
		hangar._populateSelectedSquad()
	end
	HangarRefreshSelectedMechs = hangar.refreshSelectedMechs

	-- Save only the original vanilla if called more than once
	if not hangar._origPopulateSelectedSquad then
		hangar._origPopulateSelectedSquad = hangar._populateSelectedSquad
	end
	function hangar._populateSelectedSquad()
		-- If memhacks is bound and we get all mech type ids back correctly,
		-- use that. Otherwise use the original vanilla fn
		local hangarUi = memhack.tryGetHangarUi()
		if hangarUi then
			local mechIds = hangarUi:getSelectedMechTypeIds()
			if #mechIds == 3 then
				hangar._selectedMechs = mechIds
				return
			end
		end
		hangar._origPopulateSelectedSquad()
	end

	logger.logInfo(SUBMODULE, "patched modApi.hangar for memhack")
	return true
end

modApi.events.onModsInitialized:subscribe(function()
	hangar._patchForMemhack()
end)