#include "pch.h"

#include "Archon.h"

#include "modules/impl/AntiAim.h"
#include "Core/Managers/ActorsFindManager.h"
#include "Core/Managers/ConfigManager.h"
#include "Core/Managers/DynamicIslandManager.h"
#include "Core/Managers/ModuleManager.h"
#include "Core/Managers/RotationManager.h"
#include "Core/Managers/SoundManager.h"
#include "Core/Managers/WorldManager.h"
#include "Utils/World/Events.h"
#include "Utils/World/FTickCallbackSystem.h"

// [BET] 角度归一化(反自瞄角色朝向恢复用)
static inline float NormalizeAngleDeg(float a) { while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f; return a; }

GWorldManager* WorldManager;
// [BET] 无文字聊天，MCChatSystem 移除
ArchonGUI* ArchonGui;
CConfigManager* ConfigManager;
RotationManager* RotateManager;
DynamicIslandManager* DynamicIslandManager;

void Archon::Initialize()
{
    VMProtectBeginUltra("Initializing All");
    // [版本标记] 每次编译改这里，注入后日志第一行就能确认版本，避免测错DLL
    Log::Info(xorstr_("[BUILD] BETArchon v2026-11-27-18:25 ime-diag+freecam-fix"));
    Log::WriteDiagFile("=== BUILD v2026-11-27-18:25 ime-diag+freecam-fix ===");
    SoundManager::Get().Init();
    SoundManager::Get().LoadAllSound();
    WorldManager = new GWorldManager();
    RotateManager = new RotationManager();
    ModuleManager::Get().Init();
    ConfigManager = new CConfigManager();
    ConfigManager->Load(xorstr_("Default"));
    DynamicIslandManager = new class DynamicIslandManager();
    ArchonGui = new ArchonGUI();

    // [BET 视角驱动] 已移到 OnUpdate 每帧执行（FTickCallbackSystem 是一次性的，不能注册在这）。
    VMProtectEnd();
}

void Archon::OnUpdate()
{
    VMProtectBeginMutation("Archon::OnUpdate");
    Instances::Update();
    if (RotateManager) RotateManager->OnUpdate();
    if (WorldManager) WorldManager->OnUpdate();
    ModuleManager::Get().OnUpdate();

    // [BET 视角每帧驱动] 直接写 PlayerCameraManager.CameraCachePrivate.POV(+0x1570)，
    //   同时驱动 RotationManager 更新 RealRotation → 方向/人称/自由视角全部恢复。
    //   ★ 必须放在 OnUpdate 每帧执行，不能用 FTickCallbackSystem（它执行一次就 clear）。
    {
        static int vd = 0;
        if (++vd % 120 == 1) Log::WriteDiagFile("DIAG: ViewDriver running in OnUpdate");
        auto PC = Instances::GetPlayerController();
        // [BET] 主菜单/加载页无角色：绝不碰菜单相机，否则背景被写坏(黄墙/地面花屏)
        if (PC && PC->PlayerCameraManager && Instances::GetPlayerCharacter())
        {
            auto PCM = PC->PlayerCameraManager;
            FMinimalViewInfo* pov = (FMinimalViewInfo*)((uint8_t*)PCM + 0x1570);
            auto LP = Instances::GetLocalPlayer();
            auto* rm = Archon::GetRotationManager();
            if (pov && rm)
            {
                rm->OnUpdateViewPoint(LP, pov);

                // [BET 反自瞄 分场景] ★ 绝不写本地 ActorRotation/ControlRotation/CMC标志（那必然干扰移动）。
                //   只写"对外复制的数据"：
                //   房主: ReplicatedMovement.Rotation(+0xD8+0x48).Yaw = 假yaw → 房员收到复制看到转
                //   房员: ServerMove.View 高16位 = 假yaw（见 hkProcessEvent）→ 房主看到转
                {
                    auto aaWorld0 = Instances::GetWorld();
                    bool isRemote = aaWorld0 && aaWorld0->NetDriver && aaWorld0->NetDriver->ServerConnection;
                    auto antiAim0 = ModuleManager::Get().GetModule<AntiAim>();
                    bool aaOn = antiAim0 && antiAim0->IsEnabled() && rm->IsRotating();
                    auto pawn0 = Instances::GetPlayerCharacter();
                    static int aalog = 0;
                    if (++aalog % 300 == 1)
                    {
                        char b[96]; _snprintf_s(b,96,_TRUNCATE,"DIAG: AA scene=%s aaOn=%d (repl-only)",isRemote?"remote":"host",(int)aaOn);
                        Log::WriteDiagFile(b);
                    }
                    if (!isRemote && pawn0 && aaOn)
                    {
                        FRotator fake = rm->GetFakeRotation();
                        // 房主: 写本地角色朝向(别人看到转) + 复制数据
                        pawn0->K2_SetActorRotation(FRotator(0.f, fake.Yaw, 0.f), false);
                        FRotator* repRot = (FRotator*)((uint8_t*)pawn0 + 0xD8 + 0x48);
                        if (repRot) repRot->Yaw = fake.Yaw;
                        // ★ 清 CMC 的 bOrientRotationToMovement(bit4)+bUseControllerDesiredRotation(bit3)
                        //   → 移动输入不再由假朝向决定；配合 ApplyMoveFix/AddMovementInput 修正
                        if (pawn0->CharacterMovement)
                        {
                            uint8_t* flags = (uint8_t*)pawn0->CharacterMovement + 0x2F8;
                            if (!rm->bSavedCMCRotFlags) { rm->savedCMCRotFlags = *flags; rm->bSavedCMCRotFlags = true; }
                            *flags = (uint8_t)(*flags & ~0x18);
                        }
                    }
                    else if (!isRemote && pawn0 && rm->bSavedCMCRotFlags)
                    {
                        // 关反自瞄: 恢复CMC标志+角色朝向回真
                        if (pawn0->CharacterMovement)
                            *(uint8_t*)((uint8_t*)pawn0->CharacterMovement + 0x2F8) = rm->savedCMCRotFlags;
                        rm->bSavedCMCRotFlags = false;
                        pawn0->K2_SetActorRotation(FRotator(0.f, rm->GetRealRotation().Yaw, 0.f), false);
                    }
                }
            }
        }
    }

    FTickCallbackSystem::ExecuteAllCallbacks();
    std::shared_ptr<ClickGUI> clickGUI = ModuleManager::Get().GetModule<ClickGUI>();
    if (clickGUI) clickGUI->OnUpdate();

    // [BET] 定时自动保存配置(每30秒)：防止强退游戏时丢失模块开关状态
    static ULONGLONG nextAutoSave = 0;
    ULONGLONG nowTicks = GetTickCount64();
    if (nowTicks >= nextAutoSave)
    {
        nextAutoSave = nowTicks + 30000;
        if (ConfigManager) ConfigManager->Save(xorstr_("Default"));
    }
    VMProtectEnd();
}


void Archon::OnFunctionEvent(FunctionEvent* event)
{
    VMProtectBeginMutation("Archon::OnFunctionEvent");
    if (WorldManager) WorldManager->OnFunctionEvent(event);
    ModuleManager::Get().OnFunctionEvent(event);
    if (RotateManager) RotateManager->OnFunctionEvent(event);
    VMProtectEnd();
}


void Archon::OnKeyEvent(KeyEvent* event)
{
    VMProtectBeginMutation("Archon::OnKeyEvent");
    ModuleManager::Get().OnKeyEvent(event);
    ModuleRenderer::OnKeyEvent(event);
    WidgetRenderer::OnKeyEvent(event);
    if (event->cancel)
    {
        VMProtectEnd();
        return;
    }
    
    // [BET] 文字聊天按键处理已移除
    
    // [BET] 文字聊天(回车打开)已移除

    if (event->type == Pressed && event->key == VK_ESCAPE)
    {
        if (ArchonGui->IsOpen())
        {
            ArchonGui->Toggle();
            event->cancel = true;
        }

        // [BET] 文字聊天ESC关闭已移除
    }
    VMProtectEnd();
}

void Archon::OnDraw(DX12DrawContext context)
{
    Instances::Update(false);
    ModuleManager::Get().OnRender2D(context);
    DynamicIslandManager->OnRender2D(context);
    ArchonGui->DrawMainGUI(context);
}

CurrentUI Archon::GetCurrentUI()
{
    if (ArchonGui && ArchonGui->IsOpen()) return ArchonUI;
    return None;
}


ArchonGUI* Archon::GetArchonGUI()
{
    return ArchonGui;
}

// [BET] 无文字聊天
MCChatSystem* Archon::GetMCChatSystem() { return nullptr; }

CConfigManager* Archon::GetConfigManager()
{
    return ConfigManager;
}

RotationManager* Archon::GetRotationManager()
{
    return RotateManager;
}

GWorldManager* Archon::GetWorldManager()
{
    return WorldManager;
}

class DynamicIslandManager* Archon::GetDynamicIslandManager()
{
    return DynamicIslandManager;
}

