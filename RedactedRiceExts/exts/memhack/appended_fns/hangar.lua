local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Hangar", memhack.DEBUG.ENABLED)

local hangar = modApi.hangar

function hangar._patchForMemhack()
	-- Save only the original vanilla if called more than once
	if not hangar._originGetSelectedMechs then
		hangar._originGetSelectedMechs = hangar.getSelectedMechs
	end
	function hangar.getSelectedMechs()
		-- If memhacks is bound and we get all mech type ids back correctly,
		-- use that. Otherwise use the original vanilla fn
		local hangarUi = memhack.tryGetHangarUi()
		if hangarUi then
			local mechIds = hangarUi:getSelectedMechTypes()
			if #mechIds == 3 then
				return mechIds
			end
		end
		return hangar:_originGetSelectedMechs()
	end

	logger.logInfo(SUBMODULE, "patched modApi.hangar for memhack")
	return true
end

modApi.events.onModsInitialized:subscribe(function()
	hangar._patchForMemhack()
end)

