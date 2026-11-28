#include "pch.h"
#include "ModuleManager.h"
#include "../Localization.h"   // ★ 本地化

#include "../../Archon.h"
#include "../../modules/impl/AntiAim.h"
#include "../../modules/impl/AntiCrash.h"
#include "../../modules/impl/ArrayList.h"
#include "../../modules/impl/AutoConnect.h"
#include "../../modules/impl/BHop.h"
// [BET] #include "../../modules/impl/BugGod.h"
#include "../../modules/impl/CameraManager.h"
// [BET] BET无文字聊天,只有语音 -> #include "../../modules/impl/ChatSystem.h"
#include "../../modules/impl/DynamicIsland.h"
#include "../../modules/impl/ESP.h"
// [BET] #include "../../modules/impl/FastUse.h"
#include "../../modules/impl/Flight.h"
#include "../../modules/impl/Glide.h"
#include "../../modules/impl/FreeCam.h"
// [BET] #include "../../modules/impl/ItemCleaner.h"
#include "../../modules/impl/ItemSpawner.h"
// [BET] #include "../../modules/impl/LongJump.h"
#include "../../modules/impl/NameTags.h"
#include "../../modules/impl/FullBright.h"
// [BET] #include "../../modules/impl/KillAura.h"
#include "../../modules/impl/NameChanger.h"
#include "../../modules/impl/NoRender.h"
#include "../../modules/impl/PlayerManager.h"
// [BET] #include "../../modules/impl/Reach.h"
// [BET] #include "../../modules/impl/ServerLagger.h"
// [BET] BET无对应系统 #include "../../modules/impl/SkinBlinker.h"
#include "../../modules/impl/SoundFX.h"
// [BET] #include "../../modules/impl/Spam.h"
// [BET] #include "../../modules/impl/SpawnTest.h"
#include "../../modules/impl/Speed.h"
#include "../../modules/impl/TimeSpeed.h"
#include "../../modules/impl/RoomSlots.h"
// [BET] BET无对应系统 #include "../../modules/impl/Test.h"
#include "../../modules/impl/Timer.h"
#include "../../modules/impl/UnLoad.h"

void ModuleManager::Init()
{
    VMProtectBeginUltra("Initializing Modules");
    if (!modules.empty()) return;

// [BET]     modules.push_back(std::make_shared<KillAura>());
    modules.push_back(std::make_shared<AntiAim>());
    modules.push_back(std::make_shared<BHop>());
    modules.push_back(std::make_shared<Speed>());
    modules.push_back(std::make_shared<TimeSpeed>());
    modules.push_back(std::make_shared<RoomSlots>());
    // modules.push_back(std::make_shared<LongJump>());   // ★ 用户要求删除 长跳
    modules.push_back(std::make_shared<Flight>());
    modules.push_back(std::make_shared<Glide>());
    // modules.push_back(std::make_shared<Airship>());   // 用户要求删除 飞船
    // modules.push_back(std::make_shared<NoPullback>());   // 用户要求删除 禁拉回
    // modules.push_back(std::make_shared<BugGod>());   // ★ 用户要求删除 BUG无敌
// [BET] BET无对应系统     modules.push_back(std::make_shared<SkinBlinker>());
    modules.push_back(std::make_shared<NameTags>());
    modules.push_back(std::make_shared<ESP>());
    modules.push_back(std::make_shared<NoRender>());
    modules.push_back(std::make_shared<FullBright>());
    modules.push_back(std::make_shared<CameraManager>());
    modules.push_back(std::make_shared<PlayerManager>());
    modules.push_back(std::make_shared<FreeCam>());
// [BET]     modules.push_back(std::make_shared<Reach>());
    // modules.push_back(std::make_shared<Timer>());   // ★ 用户要求删除 计时器
// [BET] BET无对应系统     modules.push_back(std::make_shared<Test>());
    // modules.push_back(std::make_shared<SpawnTest>());   // ★ 用户要求删除 SpawnTest
// [BET]     modules.push_back(std::make_shared<Spam>());
    modules.push_back(std::make_shared<NameChanger>());
    modules.push_back(std::make_shared<ItemSpawner>());
// [BET]     modules.push_back(std::make_shared<ItemCleaner>());
    modules.push_back(std::make_shared<AntiCrash>());
// [BET]     modules.push_back(std::make_shared<ServerLagger>());
    modules.push_back(std::make_shared<AutoConnect>());
    // [BET] BET无文字聊天 -> modules.push_back(std::make_shared<ChatSystem>());
    modules.push_back(std::make_shared<DynamicIsland>());
    modules.push_back(std::make_shared<ArrayList>());
    modules.push_back(std::make_shared<ClickGUI>());
    modules.push_back(std::make_shared<SoundFX>());
    modules.push_back(std::make_shared<UnLoad>());

    // ★ 本地化：读 C:\BETArchon\lang_zh.txt，把显示名换成中文（内部 name 不变）
    Lang::Load();
    Lang::Apply(modules);

    bIsShutdown = false;
    VMProtectEnd();
}

// ★ Lang::Apply 实现（放这里因为需要 Module/Setting 完整定义）
namespace Lang {
void Apply(std::vector<std::shared_ptr<Module>>& modules)
{
    if (!g_loaded) return;
    for (auto& m : modules)
    {
        if (!m) continue;
        m->displayName = T(m->name);
        for (auto& s : m->settings)
        {
            if (!s) continue;
            s->displayName = T(s->name);
            if (s->type == SettingType::Mode)
            {
                auto* ms = static_cast<ModeSetting*>(s.get());
                for (size_t i = 0; i < ms->modeDisplay.size(); ++i)
                    ms->modeDisplay[i] = T(ms->modes[i]);
            }
        }
    }
}
} // namespace Lang

void ModuleManager::Shutdown()
{
    bIsShutdown = true;
    
    for (auto& module : modules)
    {
        if (module) module->OnShutdown();
    }
}

void ModuleManager::OnRender2D(DX12DrawContext context)
{
    if (bIsShutdown) return;
    
    for (auto& module : modules)
    {
        if (module && module->IsEnabled())
        {
            module->OnRender2D(context);
        }
    }
}
void ModuleManager::OnFunctionEvent(FunctionEvent* event)
{
    if (bIsShutdown) return;
    
    for (auto& module : modules)
    {
        if (module && module->IsEnabled())
        {
            module->OnFunctionEvent(event);
        }
    }
}

void ModuleManager::OnRespawnChange()
{
    if (bIsShutdown) return;
    for (auto& module : modules)
    {
        if (module && module->IsEnabled())
        {
            module->OnRespawnChange();
        }
    }
}

void ModuleManager::OnWorldChange()
{
    if (bIsShutdown) return;
    for (auto& module : modules)
    {
        if (module && module->IsEnabled())
        {
            module->OnWorldChange();
        }
    }
}



void ModuleManager::OnKeyEvent(KeyEvent* event)
{
    if (bIsShutdown) return;

    for (auto& module : modules)
    {
        if (module && 
            event->mouse == module->bind->bind.mouse && 
            event->key == module->bind->bind.key && 
            Archon::GetCurrentUI() == None)
        {
            event->cancel = true;

            if (event->type == Pressed)
            {
                if (module->bind->bind.hold)
                {
                    if (module->IsDisabled()) 
                    {
                        module->Enable();
                    }
                }
                else 
                {
                    if (!event->repeat)
                    {
                        module->Toggle();
                    }
                }
            }
            else if (event->type == Released)
            {
                if (module->bind->bind.hold && module->IsEnabled())
                {
                    module->Disable();
                }
            }
        }
        else if (module->IsEnabled())
        {
            module->OnKeyEvent(event);
        }
    }
}

void ModuleManager::OnUpdate()
{
    if (bIsShutdown) return;
    for (auto module : modules)
    {
        if (!module || module->IsDisabled()) continue;
        module->OnUpdate();
    }
}

std::vector<std::shared_ptr<Module>> ModuleManager::GetModulesByCategory(const std::string& category)
{
    std::vector<std::shared_ptr<Module>> result;
    
    
    for (auto& m : modules)
    {
        if (m && m->category == category) result.push_back(m);
    }
    return result;
}
