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

        float g_editPitch = Settings::kDefaultFixedPitchDegrees;
        bool g_editPitchInit = false;
        bool g_editPitchPending = false;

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
            const float clamped = std::isfinite(g_editPitch)
                                      ? std::clamp(g_editPitch, Settings::kMinFixedPitchDegrees,
                                                   Settings::kMaxFixedPitchDegrees)
                                      : Settings::kDefaultFixedPitchDegrees;
            g_editPitch = clamped;
            g_editPitchPending = false;

            if (clamped != settings->GetFixedPitchDegrees()) {
                settings->SetFixedPitchDegrees(clamped);
                settings->Save();
                logger::info("[SFootRestrictor] Fixed pitch angle set to {:.1f} deg", clamped);
            }
        }

        void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType a_type) {
            if (a_type == SKSEMenuFramework::Model::kOpenMenu) {
                g_menuOpen.store(true, std::memory_order_release);
                Events::InputEventSink::GetSingleton().ResetChordState();
            } else if (a_type == SKSEMenuFramework::Model::kCloseMenu) {
                if (g_editPitchPending) {
                    CommitFixedPitchEdit();
                }
                g_menuOpen.store(false, std::memory_order_release);
            }
        }

        void __stdcall RenderSettings() {
            auto* settings = Settings::Manager::GetSingleton();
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
            if (ImGuiMCP::RadioButton("Minimum pitch from high heels height", &mode,
                                      static_cast<int>(Settings::RestrictMode::kHeelHeightMinPitch))) {
                modeChanged = true;
            }
            if (ImGuiMCP::RadioButton("Fixed pitch angle", &mode,
                                      static_cast<int>(Settings::RestrictMode::kFixedPitch))) {
                modeChanged = true;
            }

            if (modeChanged) {
                const auto newMode = static_cast<Settings::RestrictMode>(mode);
                settings->SetRestrictMode(newMode);
                settings->Save();
                logger::info("[SFootRestrictor] Restrict mode changed to {}",
                             newMode == Settings::RestrictMode::kFixedPitch ? "FixedPitch" : "HeelHeightMinPitch");
            }

            const bool isFixedMode = (mode == static_cast<int>(Settings::RestrictMode::kFixedPitch));
            if (!g_editPitchInit || !g_editPitchPending) {
                g_editPitch = settings->GetFixedPitchDegrees();
                g_editPitchInit = true;
            }

            ImGuiMCP::Indent();
            ImGuiMCP::BeginDisabled(!isFixedMode);
            ImGuiMCP::SetNextItemWidth(160.0f);

            const bool pitchChanged = ImGuiMCP::InputFloat("Fixed Pitch (deg)", &g_editPitch, 1.0f, 5.0f, "%.1f");
            const bool pitchActive = ImGuiMCP::IsItemActive();
            const bool pitchDeactivated = ImGuiMCP::IsItemDeactivatedAfterEdit();

            if (pitchChanged && pitchActive) {
                g_editPitchPending = true;
            }
            if (pitchDeactivated || (pitchChanged && !pitchActive)) {
                CommitFixedPitchEdit();
            }

            ImGuiMCP::TextDisabled("Range: %.0f - %.0f deg (default: %.0f deg)", Settings::kMinFixedPitchDegrees,
                                   Settings::kMaxFixedPitchDegrees, Settings::kDefaultFixedPitchDegrees);
            ImGuiMCP::EndDisabled();
            ImGuiMCP::Unindent();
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
