#pragma once

#include <cstdint>
#include <optional>
#include <shared_mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

namespace Events {
    class SceneEventListener final : public RE::BSTEventSink<SKSE::ModCallbackEvent> {
    public:
        static SceneEventListener* GetSingleton();

        void Register();
        void Unregister();
        void ClearAll();

        virtual RE::BSEventNotifyControl ProcessEvent(
            const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>* a_eventSource) override;

    private:
        SceneEventListener() = default;

        void QueryThreadActorsPPlus(int threadID, RE::BSTSmartPointer<RE::BSScript::Object> thread);
        void HandleSceneStart(int threadID, const std::vector<RE::FormID>& formIDs,
                              std::optional<std::uint64_t> expectedSeq = std::nullopt);
        void HandleSceneEnd(int threadID);
        void ReleaseActors(const std::unordered_set<RE::FormID>& actors);

        std::unordered_map<int, std::unordered_set<RE::FormID>> _threadActors;
        std::unordered_map<int, std::uint64_t> _threadSeq;
        std::uint64_t _nextSeq{0};
        mutable std::shared_mutex _sceneMutex;
    };
}  // namespace Events
