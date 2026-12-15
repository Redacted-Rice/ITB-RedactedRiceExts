-- Shared memhack helpers (variadic / table parsing, etc.).
local helpers = {}

-- Missing paths resolve to nullResource.png via engine lookup. Lazy init after dynamic bind.
helpers._nullResource = nil

function helpers.resetNullResourceCache()
	helpers._nullResource = nil
end

function helpers.lookupResourcePtr(path)
	if not path then
		return nil
	end
	return memhack.dll.dynamic.lookupResourcePtr(path)
end

function helpers.getNullResource()
	if helpers._nullResource ~= nil then
		return helpers._nullResource
	end
	helpers._nullResource = helpers.lookupResourcePtr("nullResource.png")
	return helpers._nullResource
end

function helpers.resourceFound(addr)
	local nullResource = helpers.getNullResource()
	return addr ~= nil and addr ~= 0 and addr ~= nullResource
end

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
