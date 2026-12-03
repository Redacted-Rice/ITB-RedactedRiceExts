-- Structure creation and public API functions

local logger = memhack.logger
local SUBMODULE = logger.register("Memhack", "StructManager", memhack.DEBUG.ENABLED)

local structureCreation = {}

local TYPE_HANDLERS = StructManager.TYPE_HANDLERS

-- Cache for struct sizes to prevent redundant recursive calculations
local _structSizeCache = {}
-- Track structs currently being calculated to detect circular references
local _structSizeInProgress = {}

-- Create base structure metatable with layout
function structureCreation.createStructureType(name, layout)
	local StructType = {}
	StructType.__index = StructType
	StructType._layout = layout
	StructType._name = name
	return StructType
end

-- Add instance methods to structure type
function structureCreation.addInstanceMethods(StructType, layout)
	-- Get relative field offset
	function StructType:_getFieldOffset(fieldName)
		local field = layout[fieldName]
		if not field then
			logger.logError(SUBMODULE, "Unknown field: %s", fieldName)
			return nil
		end
		return field.offset
	end

	-- Get absolute field address
	function StructType:_getFieldAddress(fieldName)
		local field = layout[fieldName]
		if not field then
			logger.logError(SUBMODULE, "Unknown field: %s", fieldName)
			return nil
		end
		return self._address + field.offset
	end
end

-- Helper: Calculate size for a single field
function structureCreation._calculateFieldSize(field)
	local handler = TYPE_HANDLERS[field.type]

	if handler.size then
		return handler.size
	elseif field.length then
		return field.length
	elseif field.type == "struct" and field.subType then
		-- Get size from the nested struct
		local structType = field.subType
		if type(structType) == "string" then
			structType = StructManager._structures[structType]
		end
		if structType and structType.StructSize then
			return structType:StructSize()
		else
			return nil  -- Struct type not found or has no size
		end
	else
		return nil  -- Cannot determine size
	end
end

-- Helper: Find the field with the maximum offset
function structureCreation._findMaxOffsetField(layout)
	local maxOffset = -1
	local maxField = nil

	for fieldName, field in pairs(layout) do
		if field.offset and field.offset > maxOffset then
			maxOffset = field.offset
			maxField = field
		end
	end

	return maxOffset, maxField
end

-- Add static methods to structure type
-- Don't use "get..." to avoid conflicting with defined types
function structureCreation.addStaticMethods(StructType, name, layout, vtableAddr, validateFn)
	-- Store validation info on the StructType for use by validate()
	StructType._vtableAddr = vtableAddr
	StructType._validateFn = validateFn

	-- Constructor
	function StructType.new(address, doValidate)
		if not address or address == 0 then
			logger.logError(SUBMODULE, "Invalid nil address 0 for %s", name)
			return nil
		end

		local instance = setmetatable({}, StructType)
		instance.isMemhackObj = true
		instance._address = address
		instance.getAddress = function(self)
			return self._address
		end

		-- Copy methods onto the instance for base types. Derived types inherit via __index.
		if StructType and not StructType._derivedFrom then
			for k, v in pairs(StructType) do
				instance[k] = v
			end
		end

		-- Auto-validate if requested
		if doValidate then
			local success, err = instance:validate()
			if not success then
				logger.logError(SUBMODULE, "Structure validation failed for %s at 0x%X: %s", name, address, err)
				return nil
			end
		end

		return instance
	end

	-- Validate structure validity
	-- Can be called as instance method: instance:validate()
	-- Or as static method with address: StructType.validate(address)
	-- Returns: struct or nil (if invalid), errorMessage (string or nil)
	function StructType:validate(addressArg)
		-- Determine the address and whether to use an instance
		local addr, instance

		-- Check if this is a static call (self is a number, the address)
		-- or instance call (self has _address field)
		if type(self) == "number" then
			-- Static call: StructType.validate(address) - self IS the address
			addr = self
		elseif addressArg then
			-- Called with explicit address parameter
			addr = addressArg
		else
			-- Instance call: instance:validate()
			addr = self._address
			instance = self
		end

		-- Check if address is nil or 0
		if not addr or addr == 0 then
			return nil, "Address is nil or 0"
		end

		-- Calculate struct size
		local structSize = StructType:StructSize()
		if not structSize then
			return nil, "Cannot determine structure size"
		end

		-- Check if memory is readable
		if not StructManager._dll.memory.isAccessAllowed(addr, structSize, false) then
			return nil, string.format("Memory at address 0x%X (size %d) is not readable", addr, structSize)
		end

		-- VTable verification if specified
		if StructType._vtableAddr then
			local vtable = StructManager._dll.memory.readPointer(addr)
			if vtable ~= StructType._vtableAddr then
				return nil, string.format("VTable mismatch: expected 0x%X, got 0x%X", StructType._vtableAddr, vtable)
			end
		end

		-- create an instance if not already provided
		if not instance then
			-- don't validate it.. we already are doing that
			instance =  StructType.new(addr, false)
		end

		-- Custom validation function if specified
		if StructType._validateFn then
			local success, err = StructType._validateFn(instance)
			if not success then
				return nil, err or "Custom validation function failed for unspecified reason"
			end
		end

		return instance, nil
	end


	-- Calculate structure size
	function StructType:StructSize()
		-- Check cache first
		if _structSizeCache[name] then
			return _structSizeCache[name]
		end

		-- Check for circular reference
		if _structSizeInProgress[name] then
			return nil
		end

		-- Mark as in progress
		_structSizeInProgress[name] = true

		local maxOffset, maxField = structureCreation._findMaxOffsetField(layout)
		if not maxField then
			_structSizeInProgress[name] = nil
			_structSizeCache[name] = 0
			return 0
		end

		local maxSize = structureCreation._calculateFieldSize(maxField)
		if not maxSize then
			_structSizeInProgress[name] = nil
			return nil  -- Cannot determine size
		end

		local totalSize = maxOffset + maxSize

		-- Cache the result and clear in-progress flag
		_structSizeCache[name] = totalSize
		_structSizeInProgress[name] = nil

		return totalSize
	end

	-- Generate debug string by calling get on each field
	function StructType:_toDebugString()
		local lines = {}
		table.insert(lines, string.format("%s @ 0x%X", self._name, self._address))

		-- TODO: Can I make this same order as defined?
		-- If not, maybe alphabetical?
		for fieldName, fieldDef in pairs(self._layout) do
			local val = nil
			local valType = fieldDef.type
			if fieldDef.hideGetter then
				val = "<no safe getter>"
			else
				local getterName = StructManager:makeStdGetterName(fieldName, false)
				local ptrGetterName = StructManager:makeStdPtrGetterName(fieldName, false)

				-- Try to call the appropriate getter based on field type
				-- pcall is lua's try/catch equivalent - this protects against
				-- errors in the getters
				local success = pcall(function()
					local customToString = self["toString"]
					if customToString then
					val = customToString(self)
				elseif valType == "pointer" then
					val = self[ptrGetterName](self)
					if fieldDef.subType then
						local valObj = self[getterName](self)
						val = objGetter(self) .. "(" .. val .. ")"
					end
					else
						val = self[getterName](self)
					end
				end)

				if not success or val == nil then
					val = "<error reading>"
				end
			end
			if valType == "struct" then
				valType = valType .. " - " .. fieldDef.subType
			elseif valType == "pointer" and fieldDef.subType ~= nil then
				valType = valType .. " - " .. fieldDef.subType
			end
			table.insert(lines, string.format("%s(%s): {%s}", fieldName, valType, tostring(val)))
		end
		-- LOG doesn't like newlines...
		local result = table.concat(lines, ", ")
		return result
	end

	function StructType:__tostring()
		local result = self:_toDebugString()
		return result
	end

	function StructType.__eq(a, b)
		return a._address == b._address
	end

end

-- Register structure to structs table
function structureCreation.registerStructure(name, StructType)
	StructManager._structures[name] = StructType
end

-- Same memory layout as. Generates accessors for this name fields, other methods fall through to parent.
function structureCreation.registerDerivedStructure(name, parentName)
	local parent = StructManager._structures[parentName]
	if not parent then
		logger.logError(SUBMODULE, "Cannot derive unknown structure: %s", parentName)
		return nil
	end

	local layout = parent._layout
	local StructType = structureCreation.createStructureType(name, layout)
	StructType._derivedFrom = parentName

	StructManager._methodGeneration.buildStructureMethods(StructType, layout)
	structureCreation.addInstanceMethods(StructType, layout)
	structureCreation.addStaticMethods(StructType, name, layout, parent._vtableAddr, parent._validateFn)

	local function resolveDerivedKey(structType, key)
		local t = structType
		while t do
			local v = rawget(t, key)
			if v ~= nil then
				return v
			end
			if t._derivedFrom then
				t = StructManager._structures[t._derivedFrom]
			else
				break
			end
		end
		return nil
	end

	-- Child overrides parent for instance dispatch
	StructType.__index = function(_, key)
		return resolveDerivedKey(StructType, key)
	end

	structureCreation.registerStructure(name, StructType)
	return StructType
end

-- Clear the struct size cache (useful if struct definitions change at runtime)
function structureCreation.clearStructSizeCache()
	_structSizeCache = {}
	_structSizeInProgress = {}
	logger.logDebug(SUBMODULE, "Struct size cache cleared")
end

return structureCreation
