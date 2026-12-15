#ifndef DYNAMIC_BINDING_STATUS_H
#define DYNAMIC_BINDING_STATUS_H

#include <cstdint>
#include <string>
#include <vector>

enum class DiscoveryStage {
	Image,
	String,
	Xref,
	Disambiguate,
	Validate,
};

struct DiscoveryError {
	DiscoveryStage stage = DiscoveryStage::Image;
	const char* code = "unknown";
	std::string detail;
};

void discovery_error_set(DiscoveryError& err, DiscoveryStage stage, const char* code,
	std::string detail = {});

const char* discovery_stage_name(DiscoveryStage stage);

std::string format_discovery_error(const DiscoveryError& err);

void discovery_fail(std::string& err, DiscoveryStage stage, const char* code, std::string detail = {});

namespace dynamic {

// Overall report of any failures. A failure will not prevent future bindings from being attempted
// so there may be multiple failures
class BindingReport {
public:
	void add_failure(const std::string& component, const std::string& message);

	void add_failure(const std::string& component, DiscoveryStage stage, const char* code,
		std::string detail = {});

	bool success() const { return failures_.empty(); }

	std::string format_errors() const;

	const std::vector<std::string>& failures() const { return failures_; }

private:
	std::vector<std::string> failures_;
};

} // namespace dynamic

void discovery_fail(dynamic::BindingReport& report, const char* component, DiscoveryStage stage, const char* code,
	std::string detail = {});

#endif