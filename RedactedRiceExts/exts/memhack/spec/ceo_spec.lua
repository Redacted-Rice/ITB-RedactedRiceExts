local specHelper = require("helpers/spec_helper")

describe("CEO portrait replacement", function()
	local memhack
	local ceo
	local realFindPointerRefs

	setup(function()
		memhack = specHelper.initMemhack()
		ceo = memhack.ceo
		realFindPointerRefs = ceo._findPointerRefs
	end)

	after_each(function()
		ceo._findPointerRefs = realFindPointerRefs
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
			ceo.rootAddrs = { [rootAddr] = true }
			memhack.dll.memory.writePointer(instanceAddr, fromPtr)

			ceo._lookupCeoPtr = function(_, imagePath)
				if imagePath == "new_ceo.png" then
					return toPtr
				end
				return nil
			end

			ceo._findPointerRefs = function(_, resourcePtr)
				scannedFromPtr = resourcePtr
				if resourcePtr == fromPtr then
					return { instanceAddr }
				end
				return {}
			end

			assert.is_true(ceo:replacePortrait("Corp_Grass", "new_ceo.png"))
			assert.are.equal(fromPtr, scannedFromPtr)
			assert.are.equal(toPtr, memhack.dll.memory.readPointer(rootAddr))
			assert.are.equal(toPtr, memhack.dll.memory.readPointer(instanceAddr))
			assert.are.equal("new_ceo.png", ceo:getCurrentPortrait("Corp_Grass"))
		end)
	end)

	describe("_findPointerRefs", function()
		it("still returns scanner hits when maxResults is reached", function()
			memhack.dll.scanner = {
				new = function()
					return {
						firstScan = function()
							return { resultCount = 1, maxResultsReached = true }
						end,
						getResults = function()
							return { results = { { address = 0x9000 } } }
						end,
					}
				end,
			}

			local refs = ceo:_findPointerRefs(0x0E00BEEF)
			assert.are.equal(1, #refs)
			assert.are.equal(0x9000, refs[1])
		end)
	end)
end)