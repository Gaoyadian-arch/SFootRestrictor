#include <string>


#include "Hook.h"
#include "UI/Menu.h"
#include "Utils/BoneUtils.h"
#include "InputEventSink.h"
#include "Utils/ActorUtils.h"

namespace Events {
    static std::mutex _lock;

    InputEventSink& InputEventSink::GetSingleton() noexcept {
        static InputEventSink inst;
        return inst;
    }

    void InputEventSink::Register() {
        auto dev = RE::BSInputDeviceManager::GetSingleton();
        if (dev) {
            dev->AddEventSink(&InputEventSink::GetSingleton());
            logger::info("InputEventSink installed.");
        }
    }

    void InputEventSink::SetToggleKeys(std::uint32_t key1, std::uint32_t key2) noexcept {
        std::lock_guard<std::mutex> lock(_lock);
        _key1 = key1;
        _key2 = key2;
        _chord.SetKeys(key1, key2);
    }

    void InputEventSink::SetHotkeyEnabled(bool enabled) noexcept {
        _hotkeyEnabled.store(enabled, std::memory_order_release);
        if (!enabled) {
            ResetChordState();
        }
    }

    bool InputEventSink::IsHotkeyEnabled() const noexcept {
        return _hotkeyEnabled.load(std::memory_order_acquire);
    }

    void InputEventSink::ResetChordState() noexcept {
        std::lock_guard<std::mutex> lock(_lock);
        _chord.Reset();
    }

    RE::BSEventNotifyControl InputEventSink::ProcessEvent(RE::InputEvent* const* evns,
                                                          RE::BSTEventSource<RE::InputEvent*>*) {
        if (!_hotkeyEnabled.load(std::memory_order_acquire)) return RE::BSEventNotifyControl::kContinue;

        if (!evns || !*evns) return RE::BSEventNotifyControl::kContinue;

        auto* ui = RE::UI::GetSingleton();
        if (!ui || ui->GameIsPaused() || UI::Menu::IsMenuOpen()) return RE::BSEventNotifyControl::kContinue;

        bool doToggle = false;
        for (auto* ev = *evns; ev; ev = ev->next) {
            if (ev->GetEventType() != RE::INPUT_EVENT_TYPE::kButton ||
                ev->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
                continue;
            }

            auto* btn = ev->AsButtonEvent();
            if (!btn) {
                continue;
            }

            std::lock_guard<std::mutex> lock(_lock);
            if (_chord.OnButtonEvent(btn)) {
                doToggle = true;
            }
        }

        if (doToggle) {
            Hook::CharacterHook::EnableHook();
        }
        
        return RE::BSEventNotifyControl::kContinue;
    }


}  // namespace Input