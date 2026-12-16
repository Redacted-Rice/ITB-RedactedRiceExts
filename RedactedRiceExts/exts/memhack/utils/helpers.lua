-- Shared memhack helpers (variadic / table parsing, etc.).
local helpers = {}

function helpers.normalizeIndexList(...)
	local nargs = select("#", ...)
	if nargs < 1 then
		return nil
	end
	if nargs == 1 and type(select(1, ...)) == "table" then
		return select(1, ...)
	end
	return { ... }
end

function helpers.isAdvancedPilot(pilotId)
	local list = _G.New_PilotList
	if type(list) ~= "table" or not pilotId then
		return false
	end
	return list_contains(list, pilotId)
end

return helpers
