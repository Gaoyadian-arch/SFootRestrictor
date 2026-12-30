#include "UI/Menu.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "Events/InputEventSink.h"
#include "Settings.h"
#include "UI/SKSEMenuFramework.h"

namespace UI::Menu {
    namespace {
        constexpr const char* kSectionName = "SFootRestrictor";
        constexpr const char* kSettingsPageName = "Settings";

        std::atomic_bool g_registered{false};
        std::atomic_bool g_menuOpen{false};

        float g_editFixedPitch = Settings::kDefaultFixedPitchDegrees;
        bool g_editFixedPitchInit = false;
        bool g_editFixedPitchPending = false;

        float g_editCustomMinPitch = Settings::kDefaultCustomMinPitchDegrees;
        bool g_editCustomMinPitchInit = false;
        bool g_editCustomMinPitchPending = false;

        const char* ModeDisplayName(Settings::RestrictMode a_mode) noexcept {
            switch (a_mode) {
                case Settings::RestrictMode::kFixedPitch:
                    return "FixedPitch";
                case Settings::RestrictMode::kCustomMinPitch:
                    return "CustomMinPitch";
                case Settings::RestrictMode::kHeelHeightMinPitch:
                default:
                    return "HeelHeightMinPitch";
            }
        }

        void PrintConsole(const char* a_message) {
            if (auto* tasks = SKSE::GetTaskInterface()) {
                tasks->AddTask([a_message]() {
                    if (auto* console = RE::ConsoleLog::GetSingleton()) {
                        console->Print("%s", a_message);
                    }
                });
            } else if (auto* console = RE::ConsoleLog::GetSingleton()) {
                console->Print("%s", a_message);
            }
        }

        void CommitFixedPitchEdit() {
            auto* settings = Settings::Manager::GetSingleton();
            const float clamped = std::isfinite(g_editFixedPitch)
                                      ? std::clamp(g_editFixedPitch, Settings::kMinFixedPitchDegrees,
                                                   Settings::kMaxFixedPitchDegrees)
                                      : Settings::kDefaultFixedPitchDegrees;
            g_editFixedPitch = clamped;
            g_editFixedPitchPending = false;

            if (clamped != settings->GetFixedPitchDegrees()) {
                settings->SetFixedPitchDegrees(clamped);
                settings->Save();
                logger::info("[SFootRestrictor] Fixed pitch angle set to {:.1f} deg", clamped);
            }
        }

        void CommitCustomMinPitchEdit() {
            auto* settings = Settings::Manager::GetSingleton();
            const float clamped = std::isfinite(g_editCustomMinPitch)
                                      ? std::clamp(g_editCustomMinPitch, Settings::kMinFixedPitchDegrees,
                                                   Settings::kMaxFixedPitchDegrees)
                                      : Settings::kDefaultCustomMinPitchDegrees;
            g_editCustomMinPitch = clamped;
            g_editCustomMinPitchPending = false;

            if (clamped != settings->GetCustomMinPitchDegrees()) {
                settings->SetCustomMinPitchDegrees(clamped);
                settings->Save();
                logger::info("[SFootRestrictor] Custom minimum pitch angle set to {:.1f} deg", clamped);
            }
        }

        void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType a_type) {
            if (a_type == SKSEMenuFramework::Model::kOpenMenu) {
                g_menuOpen.store(true, std::memory_order_release);
                Events::InputEventSink::GetSingleton().ResetChordState();
            } else if (a_type == SKSEMenuFramework::Model::kCloseMenu) {
                if (g_editFixedPitchPending) {
                    CommitFixedPitchEdit();
                }
                if (g_editCustomMinPitchPending) {
                    CommitCustomMinPitchEdit();
                }
                g_menuOpen.store(false, std::memory_order_release);
            }
        }

        void __stdcall RenderSettings() {
            auto* settings = Settings::Manager::GetSingleton();

            ImGuiMCP::SeparatorText("General");

            bool enableHotkey = settings->GetEnableHotkey();
            if (ImGuiMCP::Checkbox("Enable Hotkey", &enableHotkey)) {
                settings->SetEnableHotkey(enableHotkey);
                Events::InputEventSink::GetSingleton().SetHotkeyEnabled(enableHotkey);
                settings->Save();
                logger::info("[SFootRestrictor] Hotkey {}", enableHotkey ? "enabled" : "disabled");
                PrintConsole(enableHotkey ? "Hotkey for SFootRestrictor is now enabled"
                                          : "Hotkey for SFootRestrictor is now disabled");
            }

            ImGuiMCP::Spacing();
            ImGuiMCP::SeparatorText("Foot Restrictor Mechanism");

            int mode = static_cast<int>(settings->GetRestrictMode());
            bool modeChanged = false;
            if (ImGuiMCP::RadioButton("Method 1: Auto minimum pitch from high heels height", &mode,
                                      static_cast<int>(Settings::RestrictMode::kHeelHeightMinPitch))) {
                modeChanged = true;
            }

            if (ImGuiMCP::RadioButton("Method 2: Fixed pitch angle from manual input", &mode,
                                      static_cast<int>(Settings::RestrictMode::kFixedPitch))) {
                modeChanged = true;
            }

            const bool isFixedMode = (mode == static_cast<int>(Settings::RestrictMode::kFixedPitch));
            if (!g_editFixedPitchInit || !g_editFixedPitchPending) {
                g_editFixedPitch = settings->GetFixedPitchDegrees();
                g_editFixedPitchInit = true;
            }

            ImGuiMCP::Indent();
            ImGuiMCP::BeginDisabled(!isFixedMode);
            ImGuiMCP::SetNextItemWidth(160.0f);

            const bool fixedPitchChanged =
                ImGuiMCP::InputFloat("Fixed Pitch (deg)", &g_editFixedPitch, 1.0f, 5.0f, "%.1f");
            const bool fixedPitchActive = ImGuiMCP::IsItemActive();
            const bool fixedPitchDeactivated = ImGuiMCP::IsItemDeactivatedAfterEdit();

            if (fixedPitchChanged && fixedPitchActive) {
                g_editFixedPitchPending = true;
            }
            if (fixedPitchDeactivated || (fixedPitchChanged && !fixedPitchActive)) {
                CommitFixedPitchEdit();
            }

            ImGuiMCP::TextDisabled("Range: %.0f - %.0f deg (default: %.0f deg)", Settings::kMinFixedPitchDegrees,
                                   Settings::kMaxFixedPitchDegrees, Settings::kDefaultFixedPitchDegrees);
            ImGuiMCP::EndDisabled();
            ImGuiMCP::Unindent();

            if (ImGuiMCP::RadioButton("Method 3: Custom minimum pitch angle from manual input", &mode,
                                      static_cast<int>(Settings::RestrictMode::kCustomMinPitch))) {
                modeChanged = true;
            }

            const bool isCustomMinMode = (mode == static_cast<int>(Settings::RestrictMode::kCustomMinPitch));
            if (!g_editCustomMinPitchInit || !g_editCustomMinPitchPending) {
                g_editCustomMinPitch = settings->GetCustomMinPitchDegrees();
                g_editCustomMinPitchInit = true;
            }

            ImGuiMCP::Indent();
            ImGuiMCP::BeginDisabled(!isCustomMinMode);
            ImGuiMCP::SetNextItemWidth(160.0f);

            const bool customMinPitchChanged =
                ImGuiMCP::InputFloat("Minimum Pitch (deg)", &g_editCustomMinPitch, 1.0f, 5.0f, "%.1f");
            const bool customMinPitchActive = ImGuiMCP::IsItemActive();
            const bool customMinPitchDeactivated = ImGuiMCP::IsItemDeactivatedAfterEdit();

            if (customMinPitchChanged && customMinPitchActive) {
                g_editCustomMinPitchPending = true;
            }
            if (customMinPitchDeactivated || (customMinPitchChanged && !customMinPitchActive)) {
                CommitCustomMinPitchEdit();
            }

            ImGuiMCP::TextDisabled("Range: %.0f - %.0f deg (default: %.0f deg)", Settings::kMinFixedPitchDegrees,
                                   Settings::kMaxFixedPitchDegrees, Settings::kDefaultCustomMinPitchDegrees);
            ImGuiMCP::EndDisabled();
            ImGuiMCP::Unindent();

            if (modeChanged) {
                const auto newMode = static_cast<Settings::RestrictMode>(mode);
                settings->SetRestrictMode(newMode);
                settings->Save();
                logger::info("[SFootRestrictor] Restrict mode changed to {}", ModeDisplayName(newMode));
            }
        }
    }  // namespace

    void Register() {
        if (g_registered.load(std::memory_order_acquire)) {
            return;
        }

        if (!GetMenuFrameworkModule() || !GetMenuFrameworkFunction<void*>("AddSectionItem")) {
            logger::info("[SFootRestrictor] SKSE Menu Framework not loaded; running without in-game menu");
            return;
        }

        SKSEMenuFramework::SetSection(kSectionName);
        SKSEMenuFramework::AddSectionItem(kSettingsPageName, RenderSettings);
        SKSEMenuFramework::AddEvent(OnMenuEvent, 0.0f);
        g_registered.store(true, std::memory_order_release);

        const float version = SKSEMenuFramework::GetMenuFrameworkVersion();
        if (version > 0.0f) {
            logger::info("[SFootRestrictor] Registered menu with SKSE Menu Framework {:.2f}", version);
        } else {
            logger::info("[SFootRestrictor] Registered menu with SKSE Menu Framework");
        }
    }

    bool IsMenuOpen() noexcept {
        return g_registered.load(std::memory_order_acquire) && g_menuOpen.load(std::memory_order_acquire);
    }
}  // namespace UI::Menu
