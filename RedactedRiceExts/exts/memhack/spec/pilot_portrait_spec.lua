local specHelper = require("helpers/spec_helper")

describe("Pilot portrait lookup", function()
	local memhack
	local Pilot

	setup(function()
		memhack = specHelper.initMemhack()
		Pilot = memhack.structs.Pilot
	end)

	it("binds the mock dynamic module during init", function()
		assert.is_true(memhack.dll.dynamic.isLookupResourcePtrBound())
	end)

	it("_findPortraitPaths uses Portrait when set", function()
		_G.Pilot_PortraitTest = { Portrait = "pilots/custom" }
		local paths = Pilot._findPortraitPaths("Pilot_PortraitTest")
		assert.are.equal("portraits/pilots/custom.png", paths.base)
		assert.are.equal("portraits/pilots/custom_2.png", paths.damaged)
		assert.are.equal("portraits/pilots/custom_blink.png", paths.blink)
		_G.Pilot_PortraitTest = nil
	end)

	it("_findPortraitPaths uses npc Portrait for corp pilots", function()
		_G.Pilot_RustPath = { Portrait = "npcs/sand1" }
		local paths = Pilot._findPortraitPaths("Pilot_RustPath")
		assert.are.equal("portraits/npcs/sand1.png", paths.base)
		assert.are.equal("portraits/npcs/sand1_2.png", paths.damaged)
		assert.are.equal("portraits/npcs/sand1_blink.png", paths.blink)
		_G.Pilot_RustPath = nil
	end)

	it("_findPortraitPaths defaults to portraits/pilots/<id>", function()
		_G.Pilot_DefaultPath = {}
		local paths = Pilot._findPortraitPaths("Pilot_DefaultPath")
		assert.are.equal("portraits/pilots/Pilot_DefaultPath.png", paths.base)
		_G.Pilot_DefaultPath = nil
	end)

	it("_findPortraitPaths uses advanced/ for New_PilotList ids", function()
		_G.New_PilotList = { "Pilot_Arrogant" }
		_G.Pilot_Arrogant = {}
		local paths = Pilot._findPortraitPaths("Pilot_Arrogant")
		assert.are.equal("advanced/portraits/pilots/Pilot_Arrogant.png", paths.base)
		assert.are.equal("advanced/portraits/pilots/Pilot_Arrogant_2.png", paths.damaged)
		_G.New_PilotList = nil
		_G.Pilot_Arrogant = nil
	end)

	it("resourceFound treats null resource as missing after bind", function()
		assert.is_false(memhack.helpers.resourceFound(0x0E000001))
		assert.is_false(memhack.helpers.resourceFound(nil))
		assert.is_true(memhack.helpers.resourceFound(0xCAFE))
	end)

	it("resourceFound uses overridden null resource cache when set", function()
		memhack.helpers.resetNullResourceCache()
		memhack.helpers._nullResource = 0xBEEF
		assert.is_false(memhack.helpers.resourceFound(0xBEEF))
		memhack.helpers.resetNullResourceCache()
		assert.is_false(memhack.helpers.resourceFound(0x0E000001))
	end)

	it("setPortraits returns false when pilot id is not in _G", function()
		local pilot = {}
		assert.is_false(Pilot.setPortraits(pilot, "Pilot_NotInGlobal"))
	end)

	it("setPortraits returns false when portrait pointers cannot be resolved", function()
		local origLookup = Pilot._lookupPortraitPtrs
		Pilot._lookupPortraitPtrs = function()
			return nil
		end

		_G.Pilot_Missing = {}
		local pilot = {}
		assert.is_false(Pilot.setPortraits(pilot, "Pilot_Missing"))
		_G.Pilot_Missing = nil

		Pilot._lookupPortraitPtrs = origLookup
	end)

	it("setPortraits writes portrait pointers when lookup succeeds", function()
		local written = {}
		local pilot = {
			setPortraitBasePtr = function(_, v) written.base = v end,
			setPortraitDamagedPtr = function(_, v) written.damaged = v end,
			setPortraitBlinkPtr = function(_, v) written.blink = v end,
			setPortraitGlarePtr = function(_, v) written.glare = v end,
		}

		local origLookup = Pilot._lookupPortraitPtrs
		Pilot._lookupPortraitPtrs = function()
			return { base = 1, damaged = 2, blink = 3, glare = 4 }
		end

		_G.Pilot_Any = {}
		assert.is_true(Pilot.setPortraits(pilot, "Pilot_Any"))
		assert.are.same({ base = 1, damaged = 2, blink = 3, glare = 4 }, written)
		_G.Pilot_Any = nil

		Pilot._lookupPortraitPtrs = origLookup
	end)
end)
