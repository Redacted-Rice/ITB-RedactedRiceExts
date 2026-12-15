local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "Ceo", memhack.DEBUG.ENABLED)

local ceo = {
	CORP_KEYS = {
		"Corp_Grass",
		"Corp_Desert",
		"Corp_Snow",
		"Corp_Factory",
		"Corp_Default",
	},
	rootsByCorp = {},
	rootAddrs = {},
	SCANNER_MAX_RESULTS = 1000,
	_available = false,
}

-- Adds the standard ceo path if no path present or else uses the passed path
function ceo:_ceoPortraitPath(imagePath)
	if type(imagePath) ~= "string" or imagePath == "" then
		return nil
	end
	if imagePath:find("/", 1, true) then
		return imagePath
	end
	return "portraits/ceo/" .. imagePath
end

-- Gets the pointer for the ceo portrait resource
function ceo:_lookupCeoPtr(imagePath)
	local path = self:_ceoPortraitPath(imagePath)
	if not path then
		return nil
	end
	local ptr = memhack.helpers.lookupResourcePtr(path)
	if not memhack.helpers.resourceFound(ptr) then
		return nil
	end
	return ptr
end

-- Finds any refs in the heap to the given resource pointer
function ceo:_findPointerRefs(resourcePtr)
	if type(resourcePtr) ~= "number" or resourcePtr < 0x10000 then
		return {}
	end
	local scanner = memhack.dll.scanner.new("INT", {
		maxResults = self.SCANNER_MAX_RESULTS,
		alignment = 4,
		heapOnly = true,
	})
	local summary = scanner:firstScan("exact", resourcePtr)
	local totalCount = summary and summary.resultCount or 0
	if summary and summary.maxResultsReached then
		logger.logWarn(
			SUBMODULE,
			"_findPointerRefs: hit SCANNER_MAX_RESULTS (%d), results may be incomplete",
			self.SCANNER_MAX_RESULTS
		)
	end
	if totalCount == 0 then
		return {}
	end

	local page = scanner:getResults({ limit = totalCount })
	if type(page.results) ~= "table" then
		return {}
	end
	local hits = {}
	for i, row in ipairs(page.results) do
		hits[i] = row.address
	end
	return hits
end

-- Precondition checks/setup for the portrait replacement functions
function ceo:_resolvePortraitReplace(corpKey, toImagePath, needRootAddr)
	if not self._available then
		return nil, nil
	end
	local entry = self.rootsByCorp[corpKey]
	if not entry then
		return nil, nil
	end
	if needRootAddr and not entry.rootAddr then
		return nil, nil
	end
	local toPtr = self:_lookupCeoPtr(toImagePath)
	if not toPtr then
		return nil, nil
	end
	return entry, toPtr
end

-- Writes the new source pointer for the portrait
function ceo:_writePortraitSource(entry, toImagePath, toPtr)
	-- Ensure and write the pointer
	if not memhack.dll.memory.isAccessAllowed(entry.rootAddr, 4, true) then
		return false
	end
	memhack.dll.memory.writePointer(entry.rootAddr, toPtr)
	-- Update our trackers
	entry.resourcePtr = toPtr
	entry.ceoImage = toImagePath
	return true
end

-- Replaces exisitng heap instances of the one resource pointer wiht the other
-- Does not replace the source pointer we found at init
function ceo:_replacePortraitInstances(fromPtr, toPtr)
	local refs = self:_findPointerRefs(fromPtr)
	local replaced = 0
	for _, addr in ipairs(refs) do
		-- if its not the source ref and we can access it, replace it with the new one
		if not self.rootAddrs[addr] and memhack.dll.memory.isAccessAllowed(addr, 4, true) then
			memhack.dll.memory.writePointer(addr, toPtr)
			replaced = replaced + 1
		end
	end
	return replaced > 0
end

-- Gets the lua CEO portrait set in the game
function ceo:getLuaSetPortrait(corpKey)
	if type(corpKey) ~= "string" then
		return nil
	end
	local t = _G[corpKey]
	if type(t) ~= "table" then
		return nil
	end
	return t.CEO_Image or t.ceo_image
end

-- Gets the current ceo portrait being used in memory
function ceo:getCurrentPortrait(corpKey)
	if not self._available then
		return nil
	end
	if type(corpKey) ~= "string" then
		return nil
	end
	local entry = self.rootsByCorp[corpKey]
	return entry and entry.ceoImage or nil
end

-- Replaces the bound root portrait for a corp
function ceo:replacePortraitSource(corpKey, toImagePath)
	local entry, toPtr = self:_resolvePortraitReplace(corpKey, toImagePath, true)
	if not entry then
		return false
	end
	return self:_writePortraitSource(entry, toImagePath, toPtr)
end

-- Replaces instances of the portrait with the new one. Does not
-- replace the source pointer
function ceo:replacePortraitInstances(corpKey, toImagePath)
	local entry, toPtr = self:_resolvePortraitReplace(corpKey, toImagePath, false)
	if not entry then
		return false
	end
	return self:_replacePortraitInstances(entry.resourcePtr, toPtr)
end

-- Replaces the corp portrait entirely with the new one
function ceo:replacePortrait(corpKey, toImagePath)
	local entry, toPtr = self:_resolvePortraitReplace(corpKey, toImagePath, true)
	if not entry then
		return false
	end
	-- Store off first as write changes it
	local fromPtr = entry.resourcePtr
	if not self:_writePortraitSource(entry, toImagePath, toPtr) then
		return false
	end
	self:_replacePortraitInstances(fromPtr, toPtr)
	return true
end

function ceo:init()
	self.rootsByCorp = {}
	self.rootAddrs = {}
	self._available = false

	-- For each corp, we will try and find where the game stores the source
	-- portrait pointer so we can replace it
	for _, corpKey in ipairs(self.CORP_KEYS) do
		local ceoImage = self:getLuaSetPortrait(corpKey)
		if ceoImage and ceoImage ~= "" then
			local resourcePtr = self:_lookupCeoPtr(ceoImage)
			if resourcePtr then
				-- find all refs - we should expect only one though
				local refs = self:_findPointerRefs(resourcePtr)
				if #refs == 1 then
					local entry = {
						corpKey = corpKey,
						ceoImage = ceoImage,
						resourcePtr = resourcePtr,
						rootAddr = refs[1],
					}
					self.rootsByCorp[corpKey] = entry
					self.rootAddrs[refs[1]] = true
				elseif #refs ~= 1 then
					logger.logWarn(SUBMODULE, "init(%s): expected 1 heap ref for %q, got %d", corpKey, ceoImage, #refs)
				end
			end
		end
	end

	self._available = next(self.rootsByCorp) ~= nil
	return self._available
end

return ceo
