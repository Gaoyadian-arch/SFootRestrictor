#include "SceneEventListener.h"
#include "Hook.h"
#include "Settings.h"
#include "Utils/ActorUtils.h"
#include "Utils/BoneUtils.h"
#include "Utils/SkeeUtils.h"

#include <charconv>
#include <cstdint>
#include <cstring>
#include <functional>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#undef GetObject

namespace {
    using ScriptObject = RE::BSScript::Object;
    using ScriptObjectPtr = RE::BSTSmartPointer<ScriptObject>;
    using ScriptVariable = RE::BSScript::Variable;

    class StackCallback final : public RE::BSScript::IStackCallbackFunctor {
    public:
        using Fn = std::function<void(const ScriptVariable&)>;

        explicit StackCallback(Fn a_fn) : _fn(std::move(a_fn)) {}

        void operator()(ScriptVariable a_result) override {
            if (_fn) {
                _fn(a_result);
            }
        }

        void SetObject(const ScriptObjectPtr&) override {}

    private:
        Fn _fn;
    };

    ScriptObjectPtr FindThreadObject(RE::TESForm* a_sender) {
        auto* quest = a_sender ? a_sender->As<RE::TESQuest>() : nullptr;
        if (!quest) {
            return {};
        }

        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        auto* policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
        if (!policy) {
            return {};
        }

        const auto handle = policy->GetHandleForObject(static_cast<RE::VMTypeID>(RE::TESQuest::FORMTYPE), quest);
        if (handle == policy->EmptyHandle()) {
            return {};
        }

        for (const char* cls : {"sslThreadController", "sslThreadModel"}) {
            ScriptObjectPtr obj;
            if (vm->FindBoundObject(handle, cls, obj) && obj) {
                return obj;
            }
        }
        return {};
    }

    const ScriptVariable* GetScriptVar(const ScriptObject* a_obj, const char* a_name) {
        return a_obj ? a_obj->GetVariable(a_name) : nullptr;
    }

    bool ParseThreadID(const RE::BSFixedString& a_strArg, const ScriptObjectPtr& a_thread, RE::TESForm* a_sender,
                       int& out) {
        if (const char* s = a_strArg.c_str(); s && *s) {
            const auto len = std::strlen(s);
            const auto result = std::from_chars(s, s + len, out);
            if (result.ec == std::errc() && result.ptr == s + len && out >= 0) {
                return true;
            }
        }

        for (const char* varName : {"thread_id", "::tid_var"}) {
            if (const auto* var = GetScriptVar(a_thread.get(), varName); var && var->IsInt() && var->GetSInt() >= 0) {
                out = var->GetSInt();
                return true;
            }
        }

        if (a_sender) {
            out = static_cast<int>(a_sender->GetFormID());
            return true;
        }
        return false;
    }

    std::vector<RE::FormID> ExtractActorFormIDs(const ScriptVariable& a_arrayVar,
                                                std::optional<std::uint32_t> a_maxCount = std::nullopt) {
        std::vector<RE::FormID> result;
        if (!a_arrayVar.IsArray()) {
            return result;
        }

        const auto arr = a_arrayVar.GetArray();
        if (!arr) {
            return result;
        }

        std::uint32_t count = arr->size();
        if (a_maxCount && *a_maxCount < count) {
            count = *a_maxCount;
        }

        result.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            const auto& elem = (*arr)[i];
            if (!elem.IsObject()) {
                continue;
            }
            if (auto* actor = elem.Unpack<RE::Actor*>()) {
                result.push_back(actor->GetFormID());
            }
        }
        return result;
    }
}  // namespace

namespace Events {
    SceneEventListener* SceneEventListener::GetSingleton() {
        static SceneEventListener instance;
        return std::addressof(instance);
    }

    void SceneEventListener::Register() {
        auto* modEventSource = SKSE::GetModCallbackEventSource();
        if (modEventSource) {
            modEventSource->AddEventSink(this);
            logger::info("SFootRestrictor SexLab ModEvent listener registered");
        }
    }

    void SceneEventListener::Unregister() {
        auto* modEventSource = SKSE::GetModCallbackEventSource();
        if (modEventSource) {
            modEventSource->RemoveEventSink(this);
            logger::info("SFootRestrictor SexLab ModEvent listener unregistered");
        }
    }

    RE::BSEventNotifyControl SceneEventListener::ProcessEvent(
        const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>* /*a_eventSource*/) {
        if (!a_event || a_event->eventName.empty()) {
            return RE::BSEventNotifyControl::kContinue;
        }

        const std::string_view eventName{a_event->eventName};
        const bool isStart = (eventName == "AnimationStart");
        const bool isEnd = (eventName == "AnimationEnd");
        if (!isStart && !isEnd) {
            return RE::BSEventNotifyControl::kContinue;
        }

        // Only handle events originating from a SexLab thread quest.
        auto thread = FindThreadObject(a_event->sender);
        if (!thread) {
            return RE::BSEventNotifyControl::kContinue;
        }

        int threadID = 0;
        if (!ParseThreadID(a_event->strArg, thread, a_event->sender, threadID)) {
            logger::warn("[SFootRestrictor] Failed to resolve thread ID for {}", eventName);
            return RE::BSEventNotifyControl::kContinue;
        }

        if (isEnd) {
            logger::info("[SFootRestrictor] SexLab AnimationEnd received (thread {})", threadID);
            HandleSceneEnd(threadID);
            return RE::BSEventNotifyControl::kContinue;
        }

        logger::info("[SFootRestrictor] SexLab AnimationStart received (thread {})", threadID);

        // SexLab 1.6x stores positions directly in the auto property backing variable "::Positions_var".
        if (const auto* positionsVar = GetScriptVar(thread.get(), "::Positions_var")) {
            std::optional<std::uint32_t> maxCount;
            if (const auto* countVar = GetScriptVar(thread.get(), "::ActorCount_var");
                countVar && countVar->IsInt() && countVar->GetSInt() > 0) {
                maxCount = static_cast<std::uint32_t>(countVar->GetSInt());
            }

            const auto formIDs = ExtractActorFormIDs(*positionsVar, maxCount);
            if (formIDs.empty()) {
                logger::warn("[SFootRestrictor] SexLab 1.6x thread {} has no actors in ::Positions_var", threadID);
                return RE::BSEventNotifyControl::kContinue;
            }

            HandleSceneStart(threadID, formIDs);
            return RE::BSEventNotifyControl::kContinue;
        }

        // SexLab P+ stores positions natively behind sslThreadModel::GetPositions().
        QueryThreadActorsPPlus(threadID, std::move(thread));
        return RE::BSEventNotifyControl::kContinue;
    }

    void SceneEventListener::QueryThreadActorsPPlus(int threadID, ScriptObjectPtr thread) {
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!vm || !thread) {
            logger::warn("[SFootRestrictor] Papyrus VM unavailable for thread {} GetPositions()", threadID);
            return;
        }

        std::uint64_t seq = 0;
        {
            std::unique_lock lock(_sceneMutex);
            seq = ++_nextSeq;
            _threadSeq[threadID] = seq;
        }

        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback{
            new StackCallback([this, threadID, seq](const ScriptVariable& a_result) {
                auto formIDs = ExtractActorFormIDs(a_result);
                if (formIDs.empty()) {
                    logger::warn("[SFootRestrictor] SexLab P+ GetPositions() returned empty actor list (thread {})",
                                 threadID);
                    return;
                }

                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([this, threadID, seq, formIDs = std::move(formIDs)]() {
                        HandleSceneStart(threadID, formIDs, seq);
                    });
                } else {
                    HandleSceneStart(threadID, formIDs, seq);
                }
            })};

        if (!vm->DispatchMethodCall(thread, "GetPositions", RE::MakeFunctionArguments(), callback)) {
            logger::warn("[SFootRestrictor] Failed to dispatch GetPositions() for thread {}; trying _Positions",
                         threadID);
            if (const auto* positionsVar = GetScriptVar(thread.get(), "_Positions")) {
                const auto formIDs = ExtractActorFormIDs(*positionsVar);
                if (!formIDs.empty()) {
                    HandleSceneStart(threadID, formIDs, seq);
                }
            }
        }
    }

    void SceneEventListener::HandleSceneStart(int threadID, const std::vector<RE::FormID>& formIDs,
                                              std::optional<std::uint64_t> expectedSeq) {
        if (formIDs.empty()) {
            logger::warn("[SFootRestrictor] Actor list is empty (thread {})", threadID);
            return;
        }

        auto* actorCheck = Utils::ActorUtils::ActorCheckUtils::GetSingleton();
        auto* boneManager = Utils::BoneUtils::BoneTransformManager::GetSingleton();

        std::unique_lock lock(_sceneMutex);
        if (expectedSeq) {
            auto seqIt = _threadSeq.find(threadID);
            if (seqIt == _threadSeq.end() || seqIt->second != *expectedSeq) {
                logger::info("[SFootRestrictor] Ignoring stale GetPositions() result for thread {}", threadID);
                return;
            }
        } else {
            _threadSeq[threadID] = ++_nextSeq;
        }

        if (auto it = _threadActors.find(threadID); it != _threadActors.end()) {
            logger::warn("[SFootRestrictor] Scene thread {} already active; replacing its actors", threadID);
            ReleaseActors(it->second);
            _threadActors.erase(it);
        }

        std::unordered_set<RE::FormID> actors;
        for (const RE::FormID formID : formIDs) {
            if (actors.contains(formID)) {
                continue;
            }

            auto* actor = RE::TESForm::LookupByID<RE::Actor>(formID);
            if (!actor) {
                logger::warn("[SFootRestrictor] Actor not found for FormID {}", formID);
                continue;
            }

            const float heelHeight = Utils::SkeeUtils::GetHeelHeight(actor);
            const bool wasActive = actorCheck->IsSceneActor(formID);
            if (!actorCheck->RegisterSceneActor(actor, heelHeight)) {
                logger::info("[SFootRestrictor] Skipping actor {} (only female actors are tracked)", actor->GetName());
                continue;
            }

            actors.insert(formID);
            if (actor->IsPlayerRef()) {
                if (auto* console = RE::ConsoleLog::GetSingleton()) {
                    const auto* settings = Settings::Manager::GetSingleton();
                    const auto mode = settings->GetRestrictMode();
                    if (mode == Settings::RestrictMode::kFixedPitch) {
                        console->Print(
                            "SFootRestrictor: player added to actor track (thread %d), fixedPitch=%.2f deg",
                            threadID, settings->GetFixedPitchDegrees());
                    } else if (mode == Settings::RestrictMode::kCustomMinPitch) {
                        console->Print(
                            "SFootRestrictor: player added to actor track (thread %d), customMinPitch=%.2f deg",
                            threadID, settings->GetCustomMinPitchDegrees());
                    } else {
                        const float minPitchDegrees =
                            Utils::BoneUtils::ComputeMinimumFootPitch(heelHeight) * 180.0f / std::numbers::pi_v<float>;
                        console->Print(
                            "SFootRestrictor: player added to actor track (thread %d), heelHeight=%.2f, minPitch=%.2f deg",
                            threadID, heelHeight, minPitchDegrees);
                    }
                }
            }
            if (!wasActive) {
                boneManager->CaptureFootBones(actor);
                logger::info("[SFootRestrictor] Scene start register actor {} (thread {}) heelHeight={:.2f}",
                             actor->GetName(), threadID, heelHeight);
            } else {
                logger::info("[SFootRestrictor] Actor {} already active in another scene (thread {})", actor->GetName(),
                             threadID);
            }
        }

        if (!actors.empty()) {
            _threadActors.emplace(threadID, std::move(actors));
        }
        Hook::CharacterHook::SetActiveThreads(static_cast<std::uint32_t>(_threadActors.size()));
    }

    void SceneEventListener::HandleSceneEnd(int threadID) {
        std::unique_lock lock(_sceneMutex);
        _threadSeq.erase(threadID);

        auto it = _threadActors.find(threadID);
        if (it == _threadActors.end()) {
            logger::warn("[SFootRestrictor] Scene thread {} is not active", threadID);
            return;
        }

        ReleaseActors(it->second);
        _threadActors.erase(it);
        Hook::CharacterHook::SetActiveThreads(static_cast<std::uint32_t>(_threadActors.size()));
    }

    void SceneEventListener::ReleaseActors(const std::unordered_set<RE::FormID>& actors) {
        auto* actorCheck = Utils::ActorUtils::ActorCheckUtils::GetSingleton();
        auto* boneManager = Utils::BoneUtils::BoneTransformManager::GetSingleton();

        for (RE::FormID formID : actors) {
            auto* actor = RE::TESForm::LookupByID<RE::Actor>(formID);
            const auto remaining = actorCheck->UnregisterSceneActor(formID);

            if (remaining == 0) {
                boneManager->RestoreFootBones(actor);
                boneManager->ReleaseActor(formID);
                logger::info("[SFootRestrictor] Scene end unregister actor {} (formID {})",
                             actor ? actor->GetName() : "<missing>", formID);
                if (actor && actor->IsPlayerRef()) {
                    RE::ConsoleLog::GetSingleton()->Print(
                        "SFootRestrictor: player removed from actor track (formID %u)", formID);
                }
            } else {
                logger::info("[SFootRestrictor] Actor {} remains active in {} other scene(s)",
                             actor ? actor->GetName() : "<missing>", remaining);
            }
        }
    }

    void SceneEventListener::ClearAll() {
        std::unique_lock lock(_sceneMutex);
        _threadSeq.clear();
        _threadActors.clear();
        Hook::CharacterHook::SetActiveThreads(0);
        Utils::ActorUtils::ActorCheckUtils::GetSingleton()->Clear();
        Utils::BoneUtils::BoneTransformManager::GetSingleton()->Clear();
    }
}  // namespace Events
