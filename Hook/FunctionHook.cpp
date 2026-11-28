#include "pch.h"
#include <unordered_set>
#include "FunctionHook.h"

#include <algorithm>
#include <psapi.h>
#include "../Archon.h"
#include "../Core/Memory.h"
#include "../Core/Instance/Instances.hpp"
#include "../Core/Module/features.h"
#include "../modules/impl/AntiAim.h"
#include "../modules/impl/RoomSlots.h"
#include "../modules/impl/FreeCam.h"
#include "../Utils/World/FTickCallbackSystem.h"
#include "../Utils/Minhook/MinHook.h"
#include "../Utils/World/EventInterval.h"
#include "../Utils/World/Events.h"
#include "DX12Hook.h"
#include "../Core/Managers/ModuleManager.h"
#include "../Core/Managers/RotationManager.h"

static ProcessEvent_t oProcessEvent = nullptr;
static OGetViewPoint oGetViewPoint = nullptr;
static GetPlayerViewPoint oGetPlayerViewPoint = nullptr;
static GetProjectionData_t oGetProjectionData = nullptr;

// [BET] GetViewPoint 静态RVA（UE5.7 / BETGameSteam 11-16, 213MB）
//   反汇编确认序言: sub rsp,0x698; movaps [rax-0x58],xmm6; movaps [rax-0x68],xmm7;
//   mov rsi,r9; mov ebx,r8d(StereoPass); mov r15,rdx(FMinimalViewInfo*); mov r14,rcx(this)
//   4参数签名与 ULocalPlayer::GetViewPoint(this,OutViewInfo,EStereoscopicPass) 完全吻合。
//   这是唯一同时保存 xmm6+xmm7 且 r8d 作枚举的大栈帧函数。
#define BET_GETVIEWPOINT_RVA 0x8882400

bool FunctionHook::Initialize()
{
    VMProtectBeginUltra("Initializing FunctionHook");

    UWorld* world = UWorld::GetWorld();
    if (world && world->OwningGameInstance)
    {
        uintptr_t** VTable = *(uintptr_t***)world->OwningGameInstance;

        void* pProcessEventAddr = VTable[Offsets::ProcessEventIdx];

        if (MH_CreateHook(pProcessEventAddr, &hkProcessEvent, reinterpret_cast<LPVOID*>(&oProcessEvent)) != MH_OK)
        {
            Log::Error(xorstr_("CreateHook (ProcessEvent) failed!"));
            VMProtectEnd();
            return false;
        }

        // [BET] GetViewPoint 静态 RVA 0x8882400 实测不被调用（日志 VP hook 零命中）→ 废弃。
        //   改用运行时从 ULocalPlayer 实例 vtable dump 槽地址到 log.txt，
        //   离线确定真正 GetViewPoint 槽位后再 hook（vtable 布局跨重启稳定）。
        //   Instances::Update(false) 由 Archon::OnUpdate 驱动，不依赖此 hook。
        // [BET] GetViewPoint hook：静态 RVA 不再使用（日志零命中=不被调用）。
        //   vtable dump 已移到 Archon ViewTick（进关后运行时dump到log.txt）。
        //   Instances::Update 由 Archon::OnUpdate 驱动，不依赖此 hook。

        // [BET] GetProjectionData 的 ETB 特征码 14 命中不唯一，hook 错地址会崩 → 保持禁用。
        //   仅影响宽高比(aspectRatio)，非核心。恢复需抓 BET 唯一特征码。

        Log::Success(xorstr_("ProcessEvent hook created successfully!"));
        VMProtectEnd();
        return true;
    }

    Log::Error(xorstr_("Failed to get UGameInstance to hook ProcessEvent."));
    return false;
}



void FunctionHook::hkGetPlayerViewPoint(APlayerController* this_Player, FVector* Location, FRotator* Rotation)
{
    if (oGetPlayerViewPoint)
        oGetPlayerViewPoint(this_Player, Location, Rotation);

    // if (Archon::GetRotationManager()) Archon::GetRotationManager()->OnUpdatePlayerViewPoint(this_Player, Location, Rotation);
}

void FunctionHook::hkGetViewPoint(ULocalPlayer* this_Player, FMinimalViewInfo* OutViewInfo,
                                  EStereoscopicPass StereoPass)
{
    // [BET 诊断] 每120帧记一次，确认hook在跑+参数有效+模块状态（写log.txt）
    static int diagCnt = 0;
    if (++diagCnt % 120 == 1)
    {
        auto cm = ModuleManager::Get().GetModule<CameraManager>();
        auto fc = ModuleManager::Get().GetModule<FreeCam>();
        char buf[160];
        _snprintf_s(buf, sizeof(buf), _TRUNCATE,
            "VP hook: lp=%p pov=%p pass=%d camMgr=%s(%d) freecam=%s mode=%s",
            this_Player, OutViewInfo, (int)StereoPass,
            cm ? "Y" : "N", cm && cm->IsEnabled() ? 1 : 0,
            fc && fc->IsEnabled() ? "Y" : "N",
            cm ? cm->viewMode->GetCurrent().c_str() : "?");
        Log::Info(buf);
    }
    Instances::Update(false);
    if (oGetViewPoint) oGetViewPoint(this_Player, OutViewInfo, StereoPass);
    if (Archon::GetRotationManager()) Archon::GetRotationManager()->OnUpdateViewPoint(this_Player, OutViewInfo);
}

bool __fastcall FunctionHook::hkGetProjectionData(__int64 a1, __int64 a2, int a3, __int64 a4)
{
    auto cameraManager = ModuleManager::Get().GetModule<CameraManager>();

    if (!cameraManager || !cameraManager->IsEnabled() || !cameraManager->aspectRatio->value)
        return oGetProjectionData(a1, a2, a3, a4);

    bool Result = oGetProjectionData(a1, a2, a3, a4);

    if (Result && a4 != 0)
    {
        float* Matrix = (float*)(a4 + 0x50);

        float CurrentYScale = Matrix[5];

        float TargetRatio = cameraManager->ratio->value;

        if (CurrentYScale != 0.0f)
        {
            Matrix[0] = CurrentYScale / TargetRatio;
        }
    }

    return Result;
}


void FunctionHook::hkProcessEvent(UObject* Context, UFunction* Function, void* Parms)
{
    bool cancel = true;

    std::string functionName = xorstr_("Unknown");

    if (Context && Function)
    {
        functionName = Function->GetFullName();

        FunctionEvent event = {Context, Function, Parms, functionName, oProcessEvent, false};

        Archon::OnFunctionEvent(&event);

        cancel = event.cancel;
    }

    // [BET 反自瞄正解] 拦 ServerMove，把 View 高16位(yaw)改成假视角 →
    //   服务端按假 yaw 复制给所有人 → 别人看到转；本地朝向/移动完全不碰 → 移动/动画/碰撞正常。
    //   View = (Yaw16<<16) | Pitch16；Yaw16 = (yaw*65536/360) & 0xFFFF
    if (Function && Parms && functionName.find("ServerMove") != std::string::npos &&
        Archon::GetRotationManager())
    {
        auto* rm = Archon::GetRotationManager();
        auto aa = ModuleManager::Get().GetModule<AntiAim>();
        if (aa && aa->IsEnabled() && rm->IsRotating())
        {
            uint32_t* view = (uint32_t*)((uint8_t*)Parms + 0x3C);
            float fakeYaw = rm->GetFakeRotation().Yaw;
            uint32_t yaw16 = (uint32_t)(fakeYaw * 65536.f / 360.f) & 0xFFFF;
            *view = (*view & 0x0000FFFF) | (yaw16 << 16);
            static int vlog = 0;
            if (++vlog % 300 == 1) { char b[96]; _snprintf_s(b,96,_TRUNCATE,"DIAG: ServerMove.View faked yaw=%.0f",fakeYaw); Log::WriteDiagFile(b); }
        }
    }

    // [BET 反自瞄移动] Prefix：引擎移动输入方向基于角色假朝向 → 旋转到真视角方向。
    //   这样完全复用引擎原生移动(动画/碰撞/走跑/网络正常)，只把方向掰正，不自写瞬移。
    // [BET 移动hook诊断] 记录经过ProcessEvent的移动相关函数名（去重，最多40个）
    if (Function && functionName.find("Move") != std::string::npos)
    {
        static std::unordered_set<std::string> seenMoves;
        if (seenMoves.size() < 40 && seenMoves.insert(functionName).second)
        {
            char b[200];
            _snprintf_s(b, sizeof(b), _TRUNCATE, "DIAG: MoveFunc via PE: %s", functionName.c_str());
            Log::WriteDiagFile(b);
        }
    }

    if (Function && Parms && functionName.find("AddMovementInput") != std::string::npos &&
        Archon::GetRotationManager())
    {
        auto* rm = Archon::GetRotationManager();
        auto aa = ModuleManager::Get().GetModule<AntiAim>();
        if (aa && aa->IsEnabled() && rm->IsRotating())
        {
            float realYaw = rm->GetRealRotation().Yaw;
            float fakeYaw = rm->GetFakeRotation().Yaw;
            float delta = (realYaw - fakeYaw) * 3.14159265f / 180.f;
            FVector* dir = (FVector*)Parms;   // WorldDirection @ +0x0
            float c = cosf(delta), sn = sinf(delta);
            float x = dir->X * c - dir->Y * sn;
            float y = dir->X * sn + dir->Y * c;
            dir->X = x; dir->Y = y;
        }
    }

    // [BET 房间人数] Prefix：拦截建房/更新会话 RPC，强制改人数（真实生效，全房可见）
    if (Function && Parms && RoomSlots::TargetSlots > 0)
    {
        int want = RoomSlots::TargetSlots;
        if (want > 64) want = 64;
        if (functionName.find("CreateAdvancedSession") != std::string::npos)
        {
            // PublicConnections @ Params+0x18, PrivateConnections @ +0x1C
            *(int*)((uint8_t*)Parms + 0x18) = want;
            *(int*)((uint8_t*)Parms + 0x1C) = 0;
            Log::WriteDiagFile("DIAG: CreateAdvancedSession PublicConnections forced");
        }
        else if (functionName.find("UpdateSession") != std::string::npos && functionName.find("CallbackProxy") != std::string::npos)
        {
            // PublicConnections @ Params+0x10
            *(int*)((uint8_t*)Parms + 0x10) = want;
            Log::WriteDiagFile("DIAG: UpdateSession PublicConnections forced");
        }
        else if (functionName.find("HostSession") != std::string::npos)
        {
            // Request @ Params+0x8 → MaxPlayerCount @ Request+0xA0
            void* req = *(void**)((uint8_t*)Parms + 0x8);
            if (req) *(int*)((uint8_t*)req + 0xA0) = want;
            Log::WriteDiagFile("DIAG: HostSession MaxPlayerCount forced");
        }
        else if (functionName.find("InitializeSelection") != std::string::npos)
        {
            // InMaxPlayers @ Params+0x0
            *(int*)((uint8_t*)Parms + 0x0) = want;
        }
    }

    if (!cancel)
    {
        if (oProcessEvent)
        {
            oProcessEvent(Context, Function, Parms);
        }
    }

    // [BET 视角正解] BlueprintUpdateCamera 是引擎每帧算完相机后调用的官方覆盖点，
    //   ProcessEvent 可靠拦得住。Postfix 改 NewCameraLocation/Rotation/FOV 不被引擎覆盖。
    //   同时驱动 RotationManager::OnUpdateViewPoint 更新 RealRotation → 修复方向 fixed。
    if (Function && Parms && functionName.find("BlueprintUpdateCamera") != std::string::npos)
    {
        static int bucLog = 0;
        if (++bucLog % 60 == 1) Log::WriteDiagFile("DIAG: BlueprintUpdateCamera CALLED");

        struct BUCParams {
            AActor* CameraTarget;        // 0x00
            FVector NewCameraLocation;   // 0x08
            FRotator NewCameraRotation;  // 0x20
            float NewCameraFOV;          // 0x38
        };
        auto* p = (BUCParams*)Parms;
        // 组装临时 FMinimalViewInfo：Location/Rotation/FOV 在 FMinimalViewInfo 的偏移
        // FMinimalViewInfo: Location@0, Rotation@0x18, FOV@0x30
        FMinimalViewInfo pov{};
        pov.Location = p->NewCameraLocation;
        pov.Rotation = p->NewCameraRotation;
        pov.FOV = p->NewCameraFOV;

        auto LP = Instances::GetLocalPlayer();
        if (Archon::GetRotationManager())
            Archon::GetRotationManager()->OnUpdateViewPoint(LP, &pov);

        // 写回引擎 (CameraManager/FreeCam 的覆盖已包含在 pov 里)
        p->NewCameraLocation = pov.Location;
        p->NewCameraRotation = pov.Rotation;
        p->NewCameraFOV = pov.FOV;
    }

    // [BET 外显人数] Postfix：ETB 付费版 Archon 同款——改 GetSessionSettings 输出的 NumConnections，
    //   让本客户端房间列表/UI 显示假人数（真人数不变、EOS 服务端不变、别人看到的也不变）。
    if (Function && Parms && RoomSlots::FakeDisplayOn)
    {
        if (functionName.find("GetSessionSettings") != std::string::npos)
        {
            // NumConnections @ Params+0x8 (int32 out)
            *(int*)((uint8_t*)Parms + 0x8) = RoomSlots::FakeDisplayMax;
            static int fLog = 0;
            if (++fLog % 120 == 1) Log::WriteDiagFile("DIAG: GetSessionSettings NumConnections faked");
        }
        else if (functionName.find("TryGetActiveSessionPopulation") != std::string::npos)
        {
            // OutCurrentPlayers @ +0x0, OutMaxPlayers @ +0x4
            *(int*)((uint8_t*)Parms + 0x0) = RoomSlots::FakeDisplayCurrent;
            *(int*)((uint8_t*)Parms + 0x4) = RoomSlots::FakeDisplayMax;
        }
    }
}
