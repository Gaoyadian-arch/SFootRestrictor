#include "UI/Menu.h"

#include <atomic>

#include "Events/InputEventSink.h"
#include "Settings.h"
#include "UI/SKSEMenuFramework.h"

namespace UI::Menu {
    namespace {
        constexpr const char* kSectionName = "SFootRestrictor";
        constexpr const char* kSettingsPageName = "Settings";

        std::atomic_bool g_registered{false};
        std::atomic_bool g_menuOpen{false};

        void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType a_type) {
            if (a_type == SKSEMenuFramework::Model::kOpenMenu) {
                g_menuOpen.store(true, std::memory_order_release);
                Events::InputEventSink::GetSingleton().ResetChordState();
            } else if (a_type == SKSEMenuFramework::Model::kCloseMenu) {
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

                const char* consoleMsg = enableHotkey ? "Hotkey for SFootRestrictor is now enabled"
                                                      : "Hotkey for SFootRestrictor is now disabled";
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([consoleMsg]() {
                        if (auto* console = RE::ConsoleLog::GetSingleton()) {
                            console->Print("%s", consoleMsg);
                        }
                    });
                } else if (auto* console = RE::ConsoleLog::GetSingleton()) {
                    console->Print("%s", consoleMsg);
                }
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
