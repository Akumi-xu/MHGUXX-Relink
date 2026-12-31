#pragma once

#include "CustomGatheringHub/Types.hpp"

#include <string>

namespace CustomGatheringHub {

Result<HubConfig> ParseHubConfigJson(const std::string& json_text);
Result<HubConfig> LoadHubConfigFile(const std::string& file_path);
ErrorCode ValidateHubConfig(const HubConfig& config, std::string* out_error = nullptr);

} // namespace CustomGatheringHub
