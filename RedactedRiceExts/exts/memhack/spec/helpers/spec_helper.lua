-- Sets up the globals and memhack extension for testing
local M = {}

-- Lua 5.1 compatibility: unpack is global in 5.1, table.unpack in 5.2+
local unpack = unpack or table.unpack

-- Create a mock DLL
local function createMockDll()
	local mockMemory = {}
	local nextAddr = 0x10000000

	return {
		memory = {
			MAX_CSTRING_LENGTH = 1024,
			MAX_NULL_TERM_STRING_LENGTH = 2048,
			MAX_BYTE_ARRAY_LENGTH = 65536,
			STRING_BUFFER_SEGMENT_SIZE = 16,

			-- Allocate a mock C string and return userdata-like object
			allocCString = function(str)
				local addr = nextAddr
				nextAddr = nextAddr + #str + 1
				mockMemory[addr] = str
				return {_addr = addr, _type = "cstring"}
			end,

			-- Get address from userdata
			getUserdataAddr = function(obj)
				if type(obj) == "table" and obj._addr then
					return obj._addr
				end
				-- For real game objects, return a mock address
				return nextAddr
			end,

			-- Read pointer at address
			readPointer = function(addr)
				return mockMemory[addr] or 0
			end,

			-- Write pointer at address
			writePointer = function(addr, value)
				mockMemory[addr] = value
			end,

			-- Read int at address
			readInt = function(addr)
				return mockMemory[addr] or 0
			end,

			-- Write int at address
			writeInt = function(addr, value)
				mockMemory[addr] = value
			end,

			-- Read string at address
			readNullTermString = function(addr, maxLen)
				return mockMemory[addr] or ""
			end,

			-- Additional mock functions for struct system
			readBool = function(addr) return mockMemory[addr] or false end,
			writeBool = function(addr, value) mockMemory[addr] = value end,
			readDouble = function(addr) return mockMemory[addr] or 0.0 end,
			writeDouble = function(addr, value) mockMemory[addr] = value end,
			readFloat = function(addr) return mockMemory[addr] or 0.0 end,
			writeFloat = function(addr, value) mockMemory[addr] = value end,
			readByte = function(addr) return mockMemory[addr] or 0 end,
			writeByte = function(addr, value) mockMemory[addr] = value end,
			readByteArray = function(addr, len) return mockMemory[addr] or string.rep("\0", len) end,
			writeByteArray = function(addr, value) mockMemory[addr] = value end,

			-- Memory verification
			isAccessAllowed = function(addr, size, write)
				-- Mock: addresses >= 0x1000 are readable
				return addr >= 0x1000 and size > 0
			end,
		},

		process = {
			-- Get mock exe base address
			getExeBase = function()
				return 0x00400000
			end
		},

		dynamic = (function()
			local state = {
				bound = false,
				nullResource = 0x0E000001,
				nextPtr = 0x0E001000,
			}
			return {
				bind = function()
					state.bound = true
					return true
				end,
				applyDefaultPatches = function()
					return true
				end,
				logCommonBindings = function() end,
				getActiveProfile = function()
					return nil
				end,
				isGetActiveProfileBound = function()
					return state.bound
				end,
				logGetActiveProfileBindings = function() end,
				getApp = function()
					return nil
				end,
				isGetAppBound = function()
					return state.bound
				end,
				logGetAppBindings = function() end,
				isLookupResourcePtrBound = function()
					return state.bound
				end,
				logLookupResourcePtrBindings = function() end,
				lookupResourcePtr = function(path)
					if not state.bound or not path then
						return nil
					end
					if path == "nullResource.png" then
						return state.nullResource
					end
					state.nextPtr = state.nextPtr + 4
					return state.nextPtr
				end,
				isMechsDisabledEndsGameBound = function()
					return false
				end,
				logMechsDisabledEndsGameBindings = function() end,
				getMechsDisabledEndsGame = function()
					return false
				end,
				setMechsDisabledEndsGame = function()
					return false, "mock"
				end,
				isResetTurnCountLabelEnabledBound = function()
					return false
				end,
				logResetTurnCountLabelEnabledBindings = function() end,
				getResetTurnCountLabelEnabled = function()
					return false
				end,
				setResetTurnCountLabelEnabled = function()
					return true
				end,
				console = {
					isBound = function()
						return false
					end,
					isWinBound = function()
						return false
					end,
					isSecretBound = function()
						return false
					end,
					logBindings = function() end,
				},
			}
		end)(),
	}
end

-- Setup globals needed by the extension
function M.setupGlobals()
	_G.LOG = _G.LOG or function(msg) end

	if not _G.list_contains then
		function list_contains(list, obj)
			for _, v in ipairs(list) do
				if obj == v then
					return true
				end
			end
			return false
		end
	end

	-- Setup mod_loader for logger
	_G.mod_loader = _G.mod_loader or {
		logger = {
			log = function(caller, ...) end
		}
	}

	_G.GetParentPath = _G.GetParentPath or function(modPath)
		-- Extract directory path from module path
		-- For "utils/memory_analyzer/init", returns "utils/memory_analyzer/"
		-- For "utils/debug", returns "utils/"
		if not modPath or modPath == "" then
			return ""
		end
		local path = modPath:match("(.*/)[^/]*$")
		return path or ""
	end

	_G.try = _G.try or function(fn)
		return {
			catch = function(self, catchFn)
				local success, err = pcall(fn)
				if not success then
					catchFn(err)
				end
			end
		}
	end

	-- Mock modApi events
	_G.modApi = _G.modApi or {}
	_G.modApi.events = _G.modApi.events or {}
	_G.modApi.events.onSaveGame = { subscribe = function() end }
	_G.modApi.events.onConsoleToggled = { subscribe = function() end }
	_G.modApi.events.onGameEntered = { subscribe = function() end }
	_G.modApi.events.onGameExited = { subscribe = function() end }
	_G.modApi.events.onGameVictory = { subscribe = function() end }
	_G.modApi.events.onGameClassInitialized = { subscribe = function() end }
	_G.modApi.events.onPawnClassInitialized = { subscribe = function() end }
	_G.modApi.events.onBoardClassInitialized = { subscribe = function() end }
	_G.modApi.events.onPostLoadGame = { subscribe = function() end }
	_G.modApi.events.onMissionStart = { subscribe = function() end }
	_G.modApi.events.onMissionEnd = { subscribe = function() end }
	_G.modApi.events.onFrameDrawStart = { subscribe = function() end }
	_G.modApi.events.onPawnSelectedForDeployment = { subscribe = function() end }
	_G.modApi.events.onPawnUnselectedForDeployment = { subscribe = function() end }
	_G.modApi.events.onDeploymentPhaseStart = { subscribe = function() end }
	_G.modApi.events.onDeploymentPhaseEnd = { subscribe = function() end }
	_G.modApi.runLater = _G.modApi.runLater or function(_, fn) fn() end
	_G.modApi.hangar = _G.modApi.hangar or {
		getSelectedMechs = function()
			return {}
		end,
	}
	-- onModsFirstLoaded fires immediately to initialize structs
	_G.modApi.events.onModsFirstLoaded = { subscribe = function(self, fn) if fn then fn() end end }
	_G.modApi.events.onModsInitialized = _G.modApi.events.onModsInitialized or { subscribe = function() end }

	_G.Event = _G.Event or setmetatable({
		buildErrorMessage = function(prefix, errorMsg, ...)
			return prefix .. tostring(errorMsg)
		end,
		isStackOverflowError = function(errorMsg)
			return type(errorMsg) == "string" and errorMsg:match("stack overflow")
		end
	}, {
		__call = function(self, config)
			local event = {
				subscribers = {},
				subscribe = function(eventSelf, fn)
					local sub = {
						listenerFn = fn,
						event = eventSelf,
						isClosed = function()
							return sub.event == nil
						end,
					}
					table.insert(eventSelf.subscribers, sub)
					return sub
				end,
				unsubscribe = function(eventSelf, subscription)
					for i, sub in ipairs(eventSelf.subscribers) do
						if sub == subscription or sub.listenerFn == subscription then
							table.remove(eventSelf.subscribers, i)
							sub.event = nil
							return true
						end
					end
					return false
				end,
				dispatch = function(eventSelf, ...)
					local args = {...}
					for _, sub in ipairs(eventSelf.subscribers) do
						sub.listenerFn(unpack(args))
					end
				end,
			}
			return event
		end
	})
	_G.Game = _G.Game or {}
end

-- Initialize the memhack extension with mock DLL
function M.initMemhack()
	-- Preinitialize memhack hooks stub BEFORE setupGlobals
	-- This is needed because pilot.lua references memhack.hooks when onModsFirstLoaded fires
	_G.memhack = _G.memhack or {}
	_G.memhack.hooks = {
		firePilotChangedHooks = function() end,
		firePilotLvlUpSkillChangedHooks = function() end,
		fireUpgradeSelectedPawnChangedHooks = function() end,
		fireUpgradeSelectedPilotChangedHooks = function() end,
		fireDeploymentPointsRecalculatedHooks = function() end,
	}

	M.setupGlobals()

	-- Load memhack module
	require("memhack")

	-- Initialize with mock DLL
	local mockDll = createMockDll()
	memhack:init(mockDll)

	-- Load memhack as well
	memhack:load()

	return memhack
end

return M
