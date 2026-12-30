#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>

namespace Settings {
    enum class RestrictMode : std::uint8_t {
        kHeelHeightMinPitch = 0,
        kFixedPitch = 1,
        kCustomMinPitch = 2,
    };

    inline constexpr float kDefaultFixedPitchDegrees = 75.0f;
    inline constexpr float kDefaultCustomMinPitchDegrees = 75.0f;
    inline constexpr float kMinFixedPitchDegrees = 0.0f;
    inline constexpr float kMaxFixedPitchDegrees = 120.0f;

    class Manager {
    public:
        static Manager* GetSingleton();

        void Load();
        bool Save() const;

        bool GetEnableHotkey() const noexcept;
        void SetEnableHotkey(bool a_enabled) noexcept;

        RestrictMode GetRestrictMode() const noexcept;
        void SetRestrictMode(RestrictMode a_mode) noexcept;

        float GetFixedPitchDegrees() const noexcept;
        void SetFixedPitchDegrees(float a_degrees) noexcept;

        float GetCustomMinPitchDegrees() const noexcept;
        void SetCustomMinPitchDegrees(float a_degrees) noexcept;

    private:
        Manager() = default;

        static std::filesystem::path GetConfigPath();

        std::atomic_bool _enableHotkey{true};
        std::atomic<std::uint8_t> _restrictMode{static_cast<std::uint8_t>(RestrictMode::kHeelHeightMinPitch)};
        std::atomic<float> _fixedPitchDegrees{kDefaultFixedPitchDegrees};
        std::atomic<float> _customMinPitchDegrees{kDefaultCustomMinPitchDegrees};
        mutable std::mutex _fileMutex;
    };
}  // namespace Settings
