#include "CustomGatheringHub/ConfigLoader.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <variant>
#include <vector>

namespace CustomGatheringHub {
namespace {

struct JsonValue {
    using Object = std::map<std::string, JsonValue>;
    using Array = std::vector<JsonValue>;
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> data;

    bool IsObject() const noexcept { return std::holds_alternative<Object>(data); }
    bool IsString() const noexcept { return std::holds_alternative<std::string>(data); }
    bool IsBool() const noexcept { return std::holds_alternative<bool>(data); }
    bool IsNumber() const noexcept { return std::holds_alternative<double>(data); }

    const Object* AsObject() const noexcept { return std::get_if<Object>(&data); }
    const std::string* AsString() const noexcept { return std::get_if<std::string>(&data); }
    const bool* AsBool() const noexcept { return std::get_if<bool>(&data); }
    const double* AsNumber() const noexcept { return std::get_if<double>(&data); }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& input) : s_(input) {}

    bool Parse(JsonValue& out, std::string& err) {
        SkipWs();
        if (!ParseValue(out, err, 0)) return false;
        SkipWs();
        if (pos_ != s_.size()) {
            err = "Unexpected trailing characters at offset " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    static constexpr int kMaxDepth = 32;

    void SkipWs() noexcept {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
    }

    bool Match(const char* lit) noexcept {
        size_t len = 0;
        while (lit[len] != '\0') ++len;
        if (s_.compare(pos_, len, lit) == 0) {
            pos_ += len;
            return true;
        }
        return false;
    }

    bool ParseValue(JsonValue& out, std::string& err, int depth) {
        if (depth > kMaxDepth) {
            err = "JSON nesting exceeds maximum depth";
            return false;
        }
        SkipWs();
        if (pos_ >= s_.size()) {
            err = "Unexpected end of JSON input";
            return false;
        }
        char ch = s_[pos_];
        if (ch == '{') return ParseObject(out, err, depth + 1);
        if (ch == '[') return ParseArray(out, err, depth + 1);
        if (ch == '"') {
            std::string str;
            if (!ParseString(str, err)) return false;
            out.data = std::move(str);
            return true;
        }
        if (Match("true")) {
            out.data = true;
            return true;
        }
        if (Match("false")) {
            out.data = false;
            return true;
        }
        if (Match("null")) {
            out.data = nullptr;
            return true;
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
            return ParseNumber(out, err);
        }
        err = std::string("Unexpected character '") + ch + "' at offset " + std::to_string(pos_);
        return false;
    }

    bool ParseObject(JsonValue& out, std::string& err, int depth) {
        ++pos_; // '{'
        JsonValue::Object obj;
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            out.data = std::move(obj);
            return true;
        }
        while (pos_ < s_.size()) {
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != '"') {
                err = "Expected string key in object at offset " + std::to_string(pos_);
                return false;
            }
            std::string key;
            if (!ParseString(key, err)) return false;
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') {
                err = "Expected ':' after key '" + key + "'";
                return false;
            }
            ++pos_;
            JsonValue val;
            if (!ParseValue(val, err, depth)) return false;
            obj[std::move(key)] = std::move(val);
            SkipWs();
            if (pos_ >= s_.size()) {
                err = "Unterminated object";
                return false;
            }
            if (s_[pos_] == '}') {
                ++pos_;
                out.data = std::move(obj);
                return true;
            }
            if (s_[pos_] != ',') {
                err = "Expected ',' or '}' in object at offset " + std::to_string(pos_);
                return false;
            }
            ++pos_;
        }
        err = "Unterminated object";
        return false;
    }

    bool ParseArray(JsonValue& out, std::string& err, int depth) {
        ++pos_; // '['
        JsonValue::Array arr;
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            out.data = std::move(arr);
            return true;
        }
        while (pos_ < s_.size()) {
            JsonValue val;
            if (!ParseValue(val, err, depth)) return false;
            arr.push_back(std::move(val));
            SkipWs();
            if (pos_ >= s_.size()) {
                err = "Unterminated array";
                return false;
            }
            if (s_[pos_] == ']') {
                ++pos_;
                out.data = std::move(arr);
                return true;
            }
            if (s_[pos_] != ',') {
                err = "Expected ',' or ']' in array at offset " + std::to_string(pos_);
                return false;
            }
            ++pos_;
        }
        err = "Unterminated array";
        return false;
    }

    bool ParseString(std::string& out, std::string& err) {
        ++pos_; // '"'
        out.clear();
        while (pos_ < s_.size()) {
            char ch = s_[pos_++];
            if (ch == '"') return true;
            if (ch == '\\') {
                if (pos_ >= s_.size()) {
                    err = "Unterminated escape sequence";
                    return false;
                }
                char esc = s_[pos_++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default:
                        err = std::string("Unsupported escape sequence \\") + esc;
                        return false;
                }
            } else if (static_cast<unsigned char>(ch) < 0x20) {
                err = "Control character in JSON string";
                return false;
            } else {
                out.push_back(ch);
            }
        }
        err = "Unterminated JSON string";
        return false;
    }

    bool ParseNumber(JsonValue& out, std::string& err) {
        const char* start = s_.c_str() + pos_;
        char* end = nullptr;
        double v = std::strtod(start, &end);
        if (end == start) {
            err = "Invalid number at offset " + std::to_string(pos_);
            return false;
        }
        pos_ = static_cast<size_t>(end - s_.c_str());
        out.data = v;
        return true;
    }

    const std::string& s_;
    size_t pos_ = 0;
};

bool IsValidIdChar(char c) noexcept {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '.';
}

} // namespace

ErrorCode ValidateHubConfig(const HubConfig& config, std::string* out_error) {
    auto fail = [&](const std::string& msg) {
        if (out_error) *out_error = msg;
        return ErrorCode::ConfigValidationError;
    };

    if (config.id.empty()) {
        return fail("Hub config 'id' must not be empty");
    }
    if (config.id.size() > 64) {
        return fail("Hub config 'id' exceeds maximum length of 64 characters");
    }
    for (char c : config.id) {
        if (!IsValidIdChar(c)) {
            return fail("Hub config 'id' contains invalid character: '" + std::string(1, c) + "'");
        }
    }
    if (config.name.empty()) {
        return fail("Hub config 'name' must not be empty");
    }
    if (config.name.size() > 128) {
        return fail("Hub config 'name' exceeds maximum length of 128 characters");
    }
    if (!IsGatheringHubLocation(config.scene.carrier_location_id)) {
        return fail("Hub config 'scene.carrier_location_id' must be 0 (Hunters Hub) or 7 (Hunters Pub)");
    }
    return ErrorCode::Ok;
}

Result<HubConfig> ParseHubConfigJson(const std::string& json_text) {
    if (json_text.empty()) {
        return Result<HubConfig>::Failure(ErrorCode::ConfigParseError, "JSON input is empty");
    }

    JsonValue root;
    std::string parse_err;
    JsonParser parser(json_text);
    if (!parser.Parse(root, parse_err)) {
        return Result<HubConfig>::Failure(ErrorCode::ConfigParseError, parse_err);
    }

    const auto* obj = root.AsObject();
    if (!obj) {
        return Result<HubConfig>::Failure(ErrorCode::ConfigParseError, "Root JSON value must be an object");
    }

    HubConfig cfg;

    if (auto it = obj->find("id"); it != obj->end()) {
        if (!it->second.IsString()) {
            return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'id' must be a string");
        }
        cfg.id = *it->second.AsString();
    }

    if (auto it = obj->find("name"); it != obj->end()) {
        if (!it->second.IsString()) {
            return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'name' must be a string");
        }
        cfg.name = *it->second.AsString();
    } else if (!cfg.id.empty()) {
        cfg.name = cfg.id;
    }

    if (auto it = obj->find("enabled"); it != obj->end()) {
        if (!it->second.IsBool()) {
            return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'enabled' must be a boolean");
        }
        cfg.enabled = *it->second.AsBool();
    }

    if (auto it = obj->find("scene"); it != obj->end()) {
        const auto* scene_obj = it->second.AsObject();
        if (!scene_obj) {
            return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene' must be an object");
        }
        if (auto sit = scene_obj->find("scene_id"); sit != scene_obj->end()) {
            if (!sit->second.IsString()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene.scene_id' must be a string");
            }
            cfg.scene.scene_id = *sit->second.AsString();
        }
        if (auto sit = scene_obj->find("load_on_demand"); sit != scene_obj->end()) {
            if (!sit->second.IsBool()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene.load_on_demand' must be a boolean");
            }
            cfg.scene.load_on_demand = *sit->second.AsBool();
        }
        if (auto sit = scene_obj->find("carrier_location_id"); sit != scene_obj->end()) {
            if (!sit->second.IsNumber()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene.carrier_location_id' must be a number");
            }
            double v = *sit->second.AsNumber();
            if (v < 0.0 || v > 255.0) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene.carrier_location_id' out of range");
            }
            cfg.scene.carrier_location_id = static_cast<uint8_t>(v);
        }
        if (auto sit = scene_obj->find("sub_area"); sit != scene_obj->end()) {
            if (!sit->second.IsNumber()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene.sub_area' must be a number");
            }
            double v = *sit->second.AsNumber();
            if (v < 0.0 || v > 255.0) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'scene.sub_area' out of range");
            }
            cfg.scene.sub_area = static_cast<uint8_t>(v);
        }
    }

    if (auto it = obj->find("features"); it != obj->end()) {
        const auto* feat_obj = it->second.AsObject();
        if (!feat_obj) {
            return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'features' must be an object");
        }
        if (auto fit = feat_obj->find("npc_support"); fit != feat_obj->end()) {
            if (!fit->second.IsBool()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'features.npc_support' must be a boolean");
            }
            cfg.features.npc_support = *fit->second.AsBool();
        }
        if (auto fit = feat_obj->find("object_support"); fit != feat_obj->end()) {
            if (!fit->second.IsBool()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'features.object_support' must be a boolean");
            }
            cfg.features.object_support = *fit->second.AsBool();
        }
        if (auto fit = feat_obj->find("event_support"); fit != feat_obj->end()) {
            if (!fit->second.IsBool()) {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'features.event_support' must be a boolean");
            }
            cfg.features.event_support = *fit->second.AsBool();
        }
    }

    if (auto it = obj->find("metadata"); it != obj->end()) {
        const auto* meta_obj = it->second.AsObject();
        if (!meta_obj) {
            return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'metadata' must be an object");
        }
        for (const auto& [k, v] : *meta_obj) {
            if (v.IsString()) {
                cfg.metadata[k] = *v.AsString();
            } else {
                return Result<HubConfig>::Failure(ErrorCode::ConfigValidationError, "'metadata' values must be strings");
            }
        }
    }

    std::string val_err;
    ErrorCode ec = ValidateHubConfig(cfg, &val_err);
    if (ec != ErrorCode::Ok) {
        return Result<HubConfig>::Failure(ec, val_err);
    }

    return Result<HubConfig>::Success(std::move(cfg));
}

Result<HubConfig> LoadHubConfigFile(const std::string& file_path) {
    if (file_path.empty()) {
        return Result<HubConfig>::Failure(ErrorCode::InvalidArgument, "Config file path is empty");
    }
    std::ifstream ifs(file_path, std::ios::in | std::ios::binary);
    if (!ifs.is_open()) {
        return Result<HubConfig>::Failure(ErrorCode::NotFound, "Cannot open config file: " + file_path);
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ParseHubConfigJson(oss.str());
}

} // namespace CustomGatheringHub
