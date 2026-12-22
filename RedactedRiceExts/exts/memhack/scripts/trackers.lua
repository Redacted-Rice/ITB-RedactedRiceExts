-- Loads memhack tracker submodules.

local path = GetParentPath(...)
local trackersPath = path.."trackers/"

local trackers = {}

function trackers:init(subobjects)
	self.stateTracker = require(trackersPath.."state_tracker")
	self.upgradeMenuTracker = require(trackersPath.."upgrade_menu_tracker")
	self.deployZoneTracker = require(trackersPath.."deploy_zone_tracker")

	subobjects.trackers = self
	subobjects.stateTracker = self.stateTracker
	subobjects.upgradeMenuTracker = self.upgradeMenuTracker
	subobjects.deployZoneTracker = self.deployZoneTracker
end

return trackers