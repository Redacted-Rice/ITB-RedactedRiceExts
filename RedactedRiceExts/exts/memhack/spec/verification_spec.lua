-- Tests for structure verification feature

local helper = require("helpers/spec_helper")

describe("Structure Verification", function()
	local memhack
	local structManager

	setup(function()
		-- Initialize memhack with mock DLL
		memhack = helper.initMemhack()
		structManager = memhack.structManager

		-- Enhance mock memory for verification tests
		local originalReadPointer = memhack.dll.memory.readPointer
		memhack.dll.memory.readPointer = function(addr)
			-- Mock: return specific vtable addresses
			if addr == 0x1000 then return 0x00400042 end  -- Correct vtable
			if addr == 0x2000 then return 0x12345678 end  -- Wrong vtable
			return originalReadPointer(addr)
		end

		local originalReadInt = memhack.dll.memory.readInt
		memhack.dll.memory.readInt = function(addr)
			-- Mock: return specific values for testing
			if addr == 0x1010 then return 42 end
			if addr == 0x2010 then return -1 end
			return originalReadInt(addr)
		end
	end)

	teardown(function()
		-- Clean up test structures
		if structManager then
			for k in pairs(structManager._structures) do
				if k:match("^TestStruct") then
					structManager._structures[k] = nil
				end
			end
		end
	end)

	describe("vtable Verification", function()
		it("should pass verification when vtable matches", function()
			local TestStruct = structManager:define("TestStruct1", {
				value = { offset = 0x10, type = "int" },
			}, 0x00000042)  -- vtable as second parameter

			local instance = TestStruct.new(0x1000)
			local validatedInstance, err = instance:validate()

			assert.is_not_nil(validatedInstance)
			assert.is_nil(err)
		end)

		it("should fail verification when vtable doesn't match", function()
			local TestStruct = structManager:define("TestStruct2", {
				value = { offset = 0x10, type = "int" },
			}, 0x00000042)  -- vtable as second parameter

			local instance = TestStruct.new(0x2000)
			local validatedInstance, err = instance:validate()

			assert.is_nil(validatedInstance)
			assert.is_not_nil(err)
			assert.matches("VTable mismatch", err)
		end)

		it("should automatically add vtable field at offset 0", function()
			local TestStruct = structManager:define("TestStruct3", {
				value = { offset = 0x10, type = "int" },
			}, 0x00000042)  -- vtable as second parameter

			-- Check that vtable field was added
			assert.is_not_nil(TestStruct._layout.vtable)
			assert.equals(0, TestStruct._layout.vtable.offset)
			assert.equals("int", TestStruct._layout.vtable.type)
		end)

		it("should return nil and log error on auto verify failure", function()
			local TestStruct = structManager:define("TestStruct4", {
				value = { offset = 0x10, type = "int" },
			}, 0x00000042)  -- vtable as second parameter

			local result = TestStruct.new(0x2000, true)  -- Auto-verify enabled
			assert.is_nil(result)
		end)
	end)

	describe("Custom Function Verification", function()
		it("should pass verification when function returns true", function()
			local validateFunc = function(self)
				local val = self:getValue()
				if val >= 0 and val <= 100 then
					return true
				end
				return false, "Value out of range"
			end

			local TestStruct = structManager:define("TestStruct5", {
				value = { offset = 0x10, type = "int" },
			}, validateFunc)  -- validation function as second parameter

			local instance = TestStruct.new(0x1000)
			local validatedInstance, err = instance:validate()

			assert.is_not_nil(validatedInstance)
			assert.is_nil(err)
		end)

		it("should fail verification when function returns false", function()
			local validateFunc = function(self)
				local val = self:getValue()
				if val >= 0 and val <= 100 then
					return true
				end
				return false, "Value out of range: " .. val
			end

			local TestStruct = structManager:define("TestStruct6", {
				value = { offset = 0x10, type = "int" },
			}, validateFunc)  -- validation function as second parameter

			local instance = TestStruct.new(0x2000)
			local validatedInstance, err = instance:validate()

			assert.is_nil(validatedInstance)
			assert.is_not_nil(err)
			assert.matches("Value out of range", err)
		end)
	end)

	describe("Basic Verification Checks", function()
		it("should validate with just an address", function()
			local TestStruct = structManager:define("TestStruct7", {
				value = { offset = 0x10, type = "int" },
			})

			-- Call static validate method
			local validatedInstance, err = TestStruct.validate(0x1000)
			assert.is_not_nil(validatedInstance)
			assert.is_nil(err)

			validatedInstance, err = TestStruct:validate(0x1000)
			assert.is_not_nil(validatedInstance)
			assert.is_nil(err)
		end)

		it("should fail verification when address is 0", function()
			local TestStruct = structManager:define("TestStruct8", {
				value = { offset = 0x10, type = "int" },
			})

			-- Use static validation since new(0) returns nil
			local validatedInstance, err = TestStruct.validate(0)

			assert.is_nil(validatedInstance)
			assert.matches("nil or 0", err)
		end)

		it("should fail verification when memory is not readable", function()
			local TestStruct = structManager:define("TestStruct9", {
				value = { offset = 0x10, type = "int" },
			})

			-- Address < 0x1000 is not readable in our mock
			local validatedInstance, err = TestStruct.validate(0x100)

			assert.is_nil(validatedInstance)
			assert.matches("not readable", err)
		end)
	end)

	describe("Validation Errors", function()
		it("should return nil and log error when verify arg is not a number or function", function()
			local result = structManager:define("TestStruct10", {
				value = { offset = 0x10, type = "int" },
			}, "not a number or function")
			assert.is_nil(result)
		end)
	end)

	describe("BoardPawn innate cores", function()
		local BoardPawn
		local CORE_NONE
		local CORE_NORMAL
		local CORE_BONUS
		local nextChunk = 0x50000000

		local function installByteArrayAlloc()
			memhack.dll.memory.allocByteArray = function(byteLen)
				local addr = nextChunk
				nextChunk = nextChunk + byteLen + 64
				return addr
			end
			memhack.dll.memory.freeByteArray = function() end
		end

		local function wireIntVector(vec, values)
			local capBytes = math.max(16, #values * 4 * 2)
			local head = memhack.dll.memory.allocByteArray(capBytes)
			for i, v in ipairs(values) do
				memhack.dll.memory.writeInt(head + (i - 1) * 4, v)
			end
			vec:_setHeadPtr(head)
			vec:_setNextPtr(head + #values * 4)
			vec:_setCapacityPtr(head + capBytes)
		end

		setup(function()
			installByteArrayAlloc()
			BoardPawn = memhack.structs.BoardPawn
			CORE_NONE = memhack.CORE_TYPE_NONE
			CORE_NORMAL = memhack.CORE_TYPE_NORMAL
			CORE_BONUS = memhack.CORE_TYPE_SKILL_BONUS
		end)

		it("reads every slot from a multi-entry hp vector", function()
			local pawn = BoardPawn.new(0x20000000, false)
			wireIntVector(pawn:getHpCores(), { CORE_NORMAL, CORE_BONUS })

			assert.are.same({ CORE_NORMAL, CORE_BONUS }, pawn:getHpCores():getList())
			assert.is_true(pawn:getHpCores():listMatches({ CORE_NORMAL, CORE_BONUS }))
			assert.is_false(pawn:getHpCores():listMatches({ CORE_NORMAL }))
		end)

		it("grows and shrinks hp cores via setListResizingIfNeeded", function()
			local pawn = BoardPawn.new(0x21000000, false)
			wireIntVector(pawn:getHpCores(), { CORE_NONE })
			local hpCores = pawn:getHpCores()

			assert.is_true(hpCores:setListResizingIfNeeded({ CORE_NORMAL, CORE_BONUS, CORE_NONE }))
			assert.are.same({
				CORE_NORMAL,
				CORE_BONUS,
				CORE_NONE,
			}, hpCores:getList())

			assert.is_true(hpCores:setListResizingIfNeeded({ CORE_NORMAL }))
			assert.are.same({ CORE_NORMAL }, hpCores:getList())
		end)

		it("treats partial multi-slot power as unpowered", function()
			local pawn = BoardPawn.new(0x22000000, false)
			wireIntVector(pawn:getHpCores(), { CORE_NORMAL, CORE_NONE })
			wireIntVector(pawn:getMoveCores(), { CORE_NORMAL, CORE_NORMAL })

			assert.is_false(pawn:getHpCores():isFullyPowered())
			assert.is_true(pawn:getMoveCores():isFullyPowered())
		end)

		it("matches move lists with different lengths as unequal", function()
			local pawn = BoardPawn.new(0x23000000, false)
			wireIntVector(pawn:getMoveCores(), { CORE_NORMAL, CORE_NORMAL })
			local moveCores = pawn:getMoveCores()

			assert.is_false(moveCores:listMatches({ CORE_NORMAL }))
			assert.is_true(moveCores:listMatches({ CORE_NORMAL, CORE_NORMAL }))
		end)
	end)

	describe("IntVector and Storage removal", function()
		local BoardPawn
		local Storage
		local UNUSABLE_ENTRIES
		local nextChunk = 0x51000000

		local function installByteArrayAlloc()
			memhack.dll.memory.allocByteArray = function(byteLen)
				local addr = nextChunk
				nextChunk = nextChunk + byteLen + 64
				return addr
			end
			memhack.dll.memory.freeByteArray = function() end
		end

		local function wireIntVector(vec, values)
			local capBytes = math.max(16, #values * 4 * 2)
			local head = memhack.dll.memory.allocByteArray(capBytes)
			for i, v in ipairs(values) do
				memhack.dll.memory.writeInt(head + (i - 1) * 4, v)
			end
			vec:_setHeadPtr(head)
			vec:_setNextPtr(head + #values * 4)
			vec:_setCapacityPtr(head + capBytes)
		end

		local function userVisiblePointers(storage)
			local vec = storage:_getVector()
			local out = {}
			for i = 1, storage:getSize() do
				out[i] = vec:getAt(i + UNUSABLE_ENTRIES)
			end
			return out
		end

		local function wireStorage(storage, prefix, userSlots)
			local full = {}
			for i = 1, UNUSABLE_ENTRIES do
				full[i] = prefix[i]
			end
			for i, ptr in ipairs(userSlots) do
				full[UNUSABLE_ENTRIES + i] = ptr
			end
			wireIntVector(storage:_getVector(), full)
		end

		setup(function()
			installByteArrayAlloc()
			BoardPawn = memhack.structs.BoardPawn
			Storage = memhack.structs.Storage
			UNUSABLE_ENTRIES = Storage.UNUSABLE_ENTRIES
		end)

		it("removeAt compacts an IntVector without changing capacity", function()
			local pawn = BoardPawn.new(0x24000000, false)
			local vec = pawn:getHpCores()
			wireIntVector(vec, { 10, 20, 30, 40 })

			assert.is_true(vec:removeAt(2))
			assert.are.same({ 10, 30, 40 }, vec:getList())
			assert.are.equal(3, vec:getSize())
			assert.is_true(vec:getCapacity() >= 4)
		end)

		it("removeAtIndices removes multiple slots in one pass", function()
			local pawn = BoardPawn.new(0x24010000, false)
			local vec = pawn:getHpCores()
			wireIntVector(vec, { 1, 2, 3, 4, 5 })

			assert.is_true(vec:removeAtIndices({ 2, 4 }))
			assert.are.same({ 1, 3, 5 }, vec:getList())
		end)

		it("removeAtIndices accepts variadic indices and ignores duplicates", function()
			local pawn = BoardPawn.new(0x24020000, false)
			local vec = pawn:getHpCores()
			wireIntVector(vec, { 7, 8, 9 })

			assert.is_true(vec:removeAtIndices(2, 2, 1))
			assert.are.same({ 9 }, vec:getList())
		end)

		it("removeAt rejects out-of-range indices", function()
			local pawn = BoardPawn.new(0x24030000, false)
			local vec = pawn:getHpCores()
			wireIntVector(vec, { 1, 2 })

			assert.is_false(vec:removeAt(0))
			assert.is_false(vec:removeAt(3))
			assert.are.same({ 1, 2 }, vec:getList())
		end)

		it("Storage removeAt skips UNUSABLE_ENTRIES", function()
			local storage = Storage.new(0x25000000, false)
			wireStorage(storage, { 0x111, 0x222, 0x333 }, {
				0xA001, 0xA002, 0xA003,
			})

			assert.is_true(storage:removeAt(2))
			assert.are.equal(2, storage:getSize())
			assert.are.same({ 0x111, 0x222, 0x333, 0xA001, 0xA003 },
					storage:_getVector():getList())
			assert.are.same({ 0xA001, 0xA003 }, userVisiblePointers(storage))
		end)

		it("Storage removeAtIndices removes multiple user slots", function()
			local storage = Storage.new(0x25010000, false)
			wireStorage(storage, { 0x111, 0x222, 0x333 }, {
				0xB001, 0xB002, 0xB003, 0xB004,
			})

			assert.is_true(storage:removeAtIndices(1, 3))
			assert.are.equal(2, storage:getSize())
			assert.are.same({ 0xB002, 0xB004 }, userVisiblePointers(storage))
			assert.are.same({
				0x111, 0x222, 0x333, 0xB002, 0xB004,
			}, storage:_getVector():getList())
		end)
	end)
end)
