#include "Settings.h"

#include <fstream>
#include <system_error>

#include "nlohmann/json.hpp"

namespace Settings {
    namespace {
        constexpr const char* kConfigRelativePath = "Data/SKSE/Plugins/SFootRestrictor.json";
        constexpr const char* kKeyEnableHotkey = "enableHotkey";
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
            logger::info("[SFootRestrictor] Settings file {} not found; using defaults (enableHotkey={})",
                         path.string(), GetEnableHotkey());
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

        logger::info("[SFootRestrictor] Loaded settings from {} (enableHotkey={})", path.string(), GetEnableHotkey());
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
        data[kKeyEnableHotkey] = _enableHotkey.load(std::memory_order_acquire);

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

        logger::info("[SFootRestrictor] Saved settings to {} (enableHotkey={})", path.string(), GetEnableHotkey());
        return true;
    }

    bool Manager::GetEnableHotkey() const noexcept {
        return _enableHotkey.load(std::memory_order_acquire);
    }

    void Manager::SetEnableHotkey(bool a_enabled) noexcept {
        _enableHotkey.store(a_enabled, std::memory_order_release);
    }
}  // namespace Settings
