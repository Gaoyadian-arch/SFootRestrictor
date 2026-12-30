#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>

namespace Settings {
    class Manager {
    public:
        static Manager* GetSingleton();

        void Load();
        bool Save() const;

        bool GetEnableHotkey() const noexcept;
        void SetEnableHotkey(bool a_enabled) noexcept;

    private:
        Manager() = default;

        static std::filesystem::path GetConfigPath();

        std::atomic_bool _enableHotkey{true};
        mutable std::mutex _fileMutex;
    };
}  // namespace Settings
