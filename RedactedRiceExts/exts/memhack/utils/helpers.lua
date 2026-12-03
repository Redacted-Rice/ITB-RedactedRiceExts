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

return helpers
