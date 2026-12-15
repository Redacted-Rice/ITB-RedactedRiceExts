#include "stdafx.h"
#include "binding_status.h"

#include <sstream>

void discovery_error_set(DiscoveryError& err, DiscoveryStage stage, const char* code, std::string detail) {
	err.stage = stage;
	err.code = code ? code : "unknown";
	err.detail = std::move(detail);
}

const char* discovery_stage_name(DiscoveryStage stage) {
	switch (stage) {
	case DiscoveryStage::Image: return "image";
	case DiscoveryStage::String: return "string";
	case DiscoveryStage::Xref: return "xref";
	case DiscoveryStage::Disambiguate: return "disambiguate";
	case DiscoveryStage::Validate: return "validate";
	}
	return "unknown";
}

std::string format_discovery_error(const DiscoveryError& err) {
	std::ostringstream out;
	out << discovery_stage_name(err.stage) << ":" << (err.code ? err.code : "unknown");
	if (!err.detail.empty()) {
		out << " (" << err.detail << ")";
	}
	return out.str();
}

void discovery_fail(std::string& err, DiscoveryStage stage, const char* code, std::string detail) {
	DiscoveryError derr{};
	discovery_error_set(derr, stage, code, std::move(detail));
	err = format_discovery_error(derr);
}

namespace dynamic {

void BindingReport::add_failure(const std::string& component, const std::string& message) {
	if (component.empty()) {
		failures_.push_back(message);
		return;
	}
	failures_.push_back(component + ": " + message);
}

void BindingReport::add_failure(const std::string& component, DiscoveryStage stage, const char* code,
	std::string detail) {
	DiscoveryError derr{};
	discovery_error_set(derr, stage, code, std::move(detail));
	add_failure(component, format_discovery_error(derr));
}

std::string BindingReport::format_errors() const {
	std::ostringstream out;
	for (size_t i = 0; i < failures_.size(); ++i) {
		if (i > 0) {
			out << '\n';
		}
		out << failures_[i];
	}
	return out.str();
}

} // namespace dynamic

void discovery_fail(dynamic::BindingReport& report, const char* component, DiscoveryStage stage, const char* code,
	std::string detail) {
	report.add_failure(component, stage, code, std::move(detail));
}