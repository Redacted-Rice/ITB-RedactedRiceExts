local specHelper = require("helpers/spec_helper")

describe("CEO portrait replacement", function()
	local memhack
	local ceo
	local realScanPointerRefs
	local realUiInstanceMagicMatches

	setup(function()
		memhack = specHelper.initMemhack()
		ceo = memhack.ceo
		realScanPointerRefs = ceo._scanPointerRefs
		realUiInstanceMagicMatches = ceo._uiInstanceMagicMatches
	end)

	after_each(function()
		ceo._scanPointerRefs = realScanPointerRefs
		ceo._uiInstanceMagicMatches = realUiInstanceMagicMatches
	end)

	describe("_ceoPortraitPath", function()
		it("prefixes bare filenames with portraits/ceo/", function()
			assert.are.equal("portraits/ceo/boss.png", ceo:_ceoPortraitPath("boss.png"))
		end)

		it("keeps paths that already contain a slash", function()
			assert.are.equal("mods/custom/ceo.png", ceo:_ceoPortraitPath("mods/custom/ceo.png"))
		end)

		it("returns nil for empty or non-string input", function()
			assert.is_nil(ceo:_ceoPortraitPath(""))
			assert.is_nil(ceo:_ceoPortraitPath(nil))
		end)
	end)

	describe("replacePortrait", function()
		it("scans heap for the old resource pointer after updating the root", function()
			local fromPtr = 0x0E001234
			local toPtr = 0x0E005678
			local rootAddr = 0x7000
			local instanceAddr = 0x8000
			local scannedFromPtr

			ceo._available = true
			ceo.rootsByCorp = {
				Corp_Grass = {
					corpKey = "Corp_Grass",
					ceoImage = "grass_ceo.png",
					resourcePtr = fromPtr,
					rootAddr = rootAddr,
				},
			}
			memhack.dll.memory.writePointer(instanceAddr, fromPtr)

			ceo._lookupCeoPtr = function(_, imagePath)
				if imagePath == "new_ceo.png" then
					return toPtr
				end
				return nil
			end

			ceo._scanPointerRefs = function(_, resourcePtr)
				scannedFromPtr = resourcePtr
				if resourcePtr == fromPtr then
					return { results = { { address = instanceAddr } } }
				end
				return { results = {} }
			end
			ceo._uiInstanceMagicMatches = function(_, addr)
				return addr == instanceAddr
			end

			assert.is_true(ceo:replacePortrait(memhack.corps.GRASS, "new_ceo.png"))
			assert.are.equal(fromPtr, scannedFromPtr)
			assert.are.equal(toPtr, memhack.dll.memory.readPointer(rootAddr))
			assert.are.equal(toPtr, memhack.dll.memory.readPointer(instanceAddr))
			assert.are.equal("new_ceo.png", ceo:getCurrentPortrait(memhack.corps.GRASS))
		end)
	end)

	describe("replacePortraitInstances", function()
		it("returns true with zero count when no UI instances match", function()
			ceo._available = true
			ceo.rootsByCorp = {
				Corp_Grass = {
					corpKey = "Corp_Grass",
					ceoImage = "grass_ceo.png",
					resourcePtr = 0x0E001234,
					rootAddr = 0x7000,
				},
			}
			ceo._lookupCeoPtr = function()
				return 0x0E005678
			end
			ceo._scanPointerRefs = function()
				return { results = {} }
			end

			local ok, replaced = ceo:replacePortraitInstances(memhack.corps.GRASS, "new_ceo.png")
			assert.is_true(ok)
			assert.are.equal(0, replaced)
		end)
	end)
end)