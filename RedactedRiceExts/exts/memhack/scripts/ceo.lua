local logger = memhack.logger
local debug = memhack.DEBUG.CEO and memhack.DEBUG.ENABLED
local SUBMODULE = logger.register("Memhack", "Ceo", debug)

local ceo = {
	CORP_KEYS = {
		"Corp_Grass",
		"Corp_Desert",
		"Corp_Snow",
		"Corp_Factory",
		"Corp_Default",
	},
	-- Enums to use for corp keys. Both the internal names and the
	-- island names used in game
	corps = {
		GRASS = "Corp_Grass",
		DESERT = "Corp_Desert",
		SNOW = "Corp_Snow",
		FACTORY = "Corp_Factory",
		DEFAULT = "Corp_Default",
		RST = "Corp_Desert",
		ARCHIVE = "Corp_Grass",
		PINNACLE = "Corp_Snow",
		DETRITUS = "Corp_Factory",
	},

	SCANNER_MAX_RESULTS = 1000,
	-- Instances all have this specific value at -0x30 before the resource pointer
	-- Not sure why or what this is doing. Seems to maybe be a float ~0.1? Not sure
	-- what that would be for though
	OFF_UI_INSTANCE_MAGIC_LEAD = 0x30,
	UI_INSTANCE_MAGIC_BITS = 0x3DCCCCCD,

	rootsByCorp = {},
	_available = false,
	_registered = false,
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

-- Game stores asset paths with an img/ prefix in corp ItBString fields
function ceo:_ceoPortraitMemoryPath(imagePath)
	local path = self:_ceoPortraitPath(imagePath)
	if not path then
		return nil
	end
	if path:find("^img/", 1) then
		return path
	end
	return "img/" .. path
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

-- UI instances have the magic value at -0x30 before the resource pointer
function ceo:_uiInstanceMagicMatches(ptrFieldAddr)
	-- Ensure its safe to read the memory
	local magicAddr = ptrFieldAddr - self.OFF_UI_INSTANCE_MAGIC_LEAD
	if not memhack.dll.memory.isAccessAllowed(magicAddr, 4, false) then
		return false
	end
	return memhack.dll.memory.readInt(magicAddr) == self.UI_INSTANCE_MAGIC_BITS
end

-- Finds all INT-aligned references to the pointer in the process heap only.
function ceo:_scanPointerRefs(resourcePtr)
	if type(resourcePtr) ~= "number" or resourcePtr < 0x10000 then
		return { results = {} }
	end
	local scanner = memhack.dll.scanner.new("INT", {
		maxResults = self.SCANNER_MAX_RESULTS,
		alignment = 4,
		regions = "heap",
	})
	local summary = scanner:firstScan("exact", resourcePtr)
	local totalCount = summary and summary.resultCount or 0
	if summary and summary.maxResultsReached then
		logger.logWarn(SUBMODULE,
			"_findPointerRefs: hit SCANNER_MAX_RESULTS (%d), results may be incomplete",
			self.SCANNER_MAX_RESULTS
		)
	end
	return scanner:getResults({ limit = totalCount })
end

-- Precondition checks/setup for the portrait replacement functions
function ceo:_resolvePortraitReplace(corpKey, toImagePath, needRootAddr)
	if not self._available then
		return nil, nil
	end
	local entry = self.rootsByCorp[corpKey]
	if not entry or (needRootAddr and not entry.rootAddr) then
		return nil, nil
	end
	local toPtr = self:_lookupCeoPtr(toImagePath)
	if not toPtr then
		logger.logWarn(SUBMODULE, "replace %s -> %q: lookup failed (path=%q)",
			tostring(corpKey), tostring(toImagePath), tostring(self:_ceoPortraitPath(toImagePath))
		)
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

-- Replaces instances of the portrait with the new one. Does not
-- replace the source pointer
function ceo:_replacePortraitInstances(fromPtr, toPtr)
	-- Instances have the magic value at -0x30 before the resource pointer
	local page = self:_scanPointerRefs(fromPtr)
	local results = page.results or {}
	local replaced = 0
	for _, row in ipairs(results) do
		-- if its a UI instance replace it
		if self:_uiInstanceMagicMatches(row.address) then
			memhack.dll.memory.writePointer(row.address, toPtr)
			replaced = replaced + 1
		end
	end
	return replaced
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
	if not self._available or type(corpKey) ~= "string" then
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

-- Replaces UI instances of the portrait with the new one. Does not replace the source pointer.
-- On success returns true and the number of heap UI fields written (may be 0).
function ceo:replacePortraitInstances(corpKey, toImagePath)
	local entry, toPtr = self:_resolvePortraitReplace(corpKey, toImagePath, false)
	if not entry then
		return false
	end
	local replaced = self:_replacePortraitInstances(entry.resourcePtr, toPtr)
	return true, replaced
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
	if not self._registered then
		-- onModsFirstLoaded runs once after first loadModContent (mod_loader).
		modApi.events.onModsFirstLoaded:subscribe(function()
			self:bind()
		end)
		self._registered = true
	end
end


-- Tries to read the ceo image path string which should be immediately before the resource pointer
function ceo:_tryReadCorpCeoPath(ptrFieldAddr)
	-- Ensure its safe to read the memory
	local strSize = memhack.structs.ItBString:StructSize()
	local imageStringAddr = ptrFieldAddr - strSize
	if not memhack.dll.memory.isAccessAllowed(imageStringAddr, strSize, false) then
		return nil
	end
	-- don't validate the string, just setup the struct
	local asString = memhack.structs.ItBString.new(imageStringAddr, false)
	if not asString then
		return nil
	end

	-- Ensure sizes are reasonable
	local strLen = asString:getStrLen()
	local allocMaxLen = asString:getAllocMaxLen()
	if strLen < 1 or allocMaxLen > memhack.dll.memory.MAX_NULL_TERM_STRING_LENGTH or strLen > allocMaxLen then
		return nil
	end

	-- If all looks good, read the string and do final validity checks
	local foundString = asString:get()
	if type(foundString) ~= "string" or foundString == "" or #foundString ~= strLen then
		return nil
	end
	return foundString
end

function ceo:_matchesCorpPortraitLayout(ptrFieldAddr, ceoImage)
	local name = self:_tryReadCorpCeoPath(ptrFieldAddr)
	if not name then
		return false
	end
	local expected = self:_ceoPortraitMemoryPath(ceoImage)
	if not expected then
		return false
	end
	return name == expected
end

function ceo:_findCorpPortraitSource(corpKey, resourcePtr, ceoImage)
	-- find all refs, then downselect corp slots based on if it has
	-- the string at -0x18 that matches the CEO_Image path
	local page = self:_scanPointerRefs(resourcePtr)
	local results = page.results or {}
	local rootAddr = nil
	local corpPortraitSourceCount = 0
	for _, row in ipairs(results) do
		if self:_matchesCorpPortraitLayout(row.address, ceoImage) then
			corpPortraitSourceCount = corpPortraitSourceCount + 1
			if not rootAddr then
				rootAddr = row.address
			end
		end
	end
	if #results > 0 and corpPortraitSourceCount == 0 then
		logger.logWarn(SUBMODULE, "bind %s %q: %d scan hit(s), no corp slot at ItBString-0x18",
			corpKey, ceoImage, #results
		)
	end
	if rootAddr then
		if corpPortraitSourceCount ~= 1 then
			logger.logWarn(SUBMODULE, "bind %s %q: expected 1 corp slot, got %d (using first)",
				corpKey, ceoImage, corpPortraitSourceCount
			)
		end
		self.rootsByCorp[corpKey] = {
			corpKey = corpKey,
			ceoImage = ceoImage,
			resourcePtr = resourcePtr,
			rootAddr = rootAddr,
		}
	elseif #results == 0 then
		logger.logWarn(SUBMODULE, "bind %s: scan found no refs for %q (0x%08X)",
			corpKey, ceoImage, resourcePtr
		)
	end
end

function ceo:bind()
	self.rootsByCorp = {}
	self._available = false

	-- For each corp, we will try and find where the game stores the source
	-- portrait pointer so we can replace it
	for _, corpKey in ipairs(self.CORP_KEYS) do
		local ceoImage = self:getLuaSetPortrait(corpKey)
		if ceoImage and ceoImage ~= "" then
			local resourcePtr = self:_lookupCeoPtr(ceoImage)
			if resourcePtr then
				self:_findCorpPortraitSource(corpKey, resourcePtr, ceoImage)
			end
		end
	end

	self._available = next(self.rootsByCorp) ~= nil
	return self._available
end

return ceo