#include "Settings.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string>
#include <system_error>

#include "nlohmann/json.hpp"

namespace Settings {
    namespace {
        constexpr const char* kConfigRelativePath = "Data/SKSE/Plugins/SFootRestrictor.json";
        constexpr const char* kKeyEnableHotkey = "enableHotkey";
        constexpr const char* kKeyRestrictMode = "restrictMode";
        constexpr const char* kKeyFixedPitchDegrees = "fixedPitchDegrees";
        constexpr const char* kKeyCustomMinPitchDegrees = "customMinPitchDegrees";
        constexpr const char* kModeHeelHeight = "heelHeightMinPitch";
        constexpr const char* kModeFixedPitch = "fixedPitch";
        constexpr const char* kModeCustomMinPitch = "customMinPitch";

        const char* ModeToString(RestrictMode a_mode) noexcept {
            switch (a_mode) {
                case RestrictMode::kFixedPitch:
                    return kModeFixedPitch;
                case RestrictMode::kCustomMinPitch:
                    return kModeCustomMinPitch;
                case RestrictMode::kHeelHeightMinPitch:
                default:
                    return kModeHeelHeight;
            }
        }

        float SanitizePitch(float a_degrees, float a_defaultDegrees) noexcept {
            if (!std::isfinite(a_degrees)) {
                return a_defaultDegrees;
            }
            return std::clamp(a_degrees, kMinFixedPitchDegrees, kMaxFixedPitchDegrees);
        }
    }  // namespace

    Manager* Manager::GetSingleton() {
        static Manager instance;
        return std::addressof(instance);
    }

    std::filesystem::path Manager::GetConfigPath() {
        return std::filesystem::path(kConfigRelativePath);
    }

    void Manager::Load() {
        std::scoped_lock lock(_fileMutex);

        const auto path = GetConfigPath();
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            logger::info(
                "[SFootRestrictor] Settings file {} not found; using defaults (enableHotkey={}, mode={}, "
                "fixedPitch={:.1f} deg, customMinPitch={:.1f} deg)",
                path.string(), GetEnableHotkey(), ModeToString(GetRestrictMode()), GetFixedPitchDegrees(),
                GetCustomMinPitchDegrees());
            return;
        }

        std::ifstream in(path, std::ios::binary);
        if (!in.is_open()) {
            logger::warn("[SFootRestrictor] Failed to open settings file {}; using defaults", path.string());
            return;
        }

        const auto parsed = nlohmann::json::parse(in, nullptr, false, true);
        if (parsed.is_discarded() || !parsed.is_object()) {
            logger::warn("[SFootRestrictor] Settings file {} is not a valid JSON object; using defaults",
                         path.string());
            return;
        }

        if (const auto it = parsed.find(kKeyEnableHotkey); it != parsed.end() && it->is_boolean()) {
            _enableHotkey.store(it->get<bool>(), std::memory_order_release);
        }

        if (const auto it = parsed.find(kKeyRestrictMode); it != parsed.end()) {
            if (it->is_string()) {
                const auto modeStr = it->get<std::string>();
                if (modeStr == kModeFixedPitch) {
                    SetRestrictMode(RestrictMode::kFixedPitch);
                } else if (modeStr == kModeCustomMinPitch) {
                    SetRestrictMode(RestrictMode::kCustomMinPitch);
                } else if (modeStr == kModeHeelHeight) {
                    SetRestrictMode(RestrictMode::kHeelHeightMinPitch);
                }
            } else if (it->is_number_integer()) {
                const int rawMode = it->get<int>();
                if (rawMode == static_cast<int>(RestrictMode::kFixedPitch)) {
                    SetRestrictMode(RestrictMode::kFixedPitch);
                } else if (rawMode == static_cast<int>(RestrictMode::kCustomMinPitch)) {
                    SetRestrictMode(RestrictMode::kCustomMinPitch);
                } else if (rawMode == static_cast<int>(RestrictMode::kHeelHeightMinPitch)) {
                    SetRestrictMode(RestrictMode::kHeelHeightMinPitch);
                }
            }
        }

        if (const auto it = parsed.find(kKeyFixedPitchDegrees); it != parsed.end() && it->is_number()) {
            SetFixedPitchDegrees(it->get<float>());
        }

        if (const auto it = parsed.find(kKeyCustomMinPitchDegrees); it != parsed.end() && it->is_number()) {
            SetCustomMinPitchDegrees(it->get<float>());
        }

        logger::info(
            "[SFootRestrictor] Loaded settings from {} (enableHotkey={}, mode={}, fixedPitch={:.1f} deg, "
            "customMinPitch={:.1f} deg)",
            path.string(), GetEnableHotkey(), ModeToString(GetRestrictMode()), GetFixedPitchDegrees(),
            GetCustomMinPitchDegrees());
    }

    bool Manager::Save() const {
        std::scoped_lock lock(_fileMutex);

        const auto path = GetConfigPath();
        std::error_code ec;
        if (const auto parent = path.parent_path(); !parent.empty()) {
            std::filesystem::create_directories(parent, ec);
            if (ec) {
                logger::error("[SFootRestrictor] Failed to create settings directory {}: {}", parent.string(),
                              ec.message());
                return false;
            }
        }

        nlohmann::json data;
        data[kKeyEnableHotkey] = GetEnableHotkey();
        data[kKeyRestrictMode] = ModeToString(GetRestrictMode());
        data[kKeyFixedPitchDegrees] = GetFixedPitchDegrees();
        data[kKeyCustomMinPitchDegrees] = GetCustomMinPitchDegrees();

        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            logger::error("[SFootRestrictor] Failed to open settings file {} for writing", path.string());
            return false;
        }

        out << data.dump(2) << '\n';
        if (!out.good()) {
            logger::error("[SFootRestrictor] Failed to write settings file {}", path.string());
            return false;
        }

        logger::info(
            "[SFootRestrictor] Saved settings to {} (enableHotkey={}, mode={}, fixedPitch={:.1f} deg, "
            "customMinPitch={:.1f} deg)",
            path.string(), GetEnableHotkey(), ModeToString(GetRestrictMode()), GetFixedPitchDegrees(),
            GetCustomMinPitchDegrees());
        return true;
    }

    bool Manager::GetEnableHotkey() const noexcept {
        return _enableHotkey.load(std::memory_order_acquire);
    }

    void Manager::SetEnableHotkey(bool a_enabled) noexcept {
        _enableHotkey.store(a_enabled, std::memory_order_release);
    }

    RestrictMode Manager::GetRestrictMode() const noexcept {
        const auto raw = _restrictMode.load(std::memory_order_acquire);
        if (raw == static_cast<std::uint8_t>(RestrictMode::kFixedPitch)) {
            return RestrictMode::kFixedPitch;
        }
        if (raw == static_cast<std::uint8_t>(RestrictMode::kCustomMinPitch)) {
            return RestrictMode::kCustomMinPitch;
        }
        return RestrictMode::kHeelHeightMinPitch;
    }

    void Manager::SetRestrictMode(RestrictMode a_mode) noexcept {
        _restrictMode.store(static_cast<std::uint8_t>(a_mode), std::memory_order_release);
    }

    float Manager::GetFixedPitchDegrees() const noexcept {
        return _fixedPitchDegrees.load(std::memory_order_acquire);
    }

    void Manager::SetFixedPitchDegrees(float a_degrees) noexcept {
        _fixedPitchDegrees.store(SanitizePitch(a_degrees, kDefaultFixedPitchDegrees), std::memory_order_release);
    }

    float Manager::GetCustomMinPitchDegrees() const noexcept {
        return _customMinPitchDegrees.load(std::memory_order_acquire);
    }

    void Manager::SetCustomMinPitchDegrees(float a_degrees) noexcept {
        _customMinPitchDegrees.store(SanitizePitch(a_degrees, kDefaultCustomMinPitchDegrees),
                                     std::memory_order_release);
    }
}  // namespace Settings
