#pragma once
#include "../Module.h"

// ★ BET 房间人数设置模块
//   开启后每帧把房间创建 UI(UBETMultiplayerSettingsWidget) 的 SelectedMaxPlayers
//   强制写成目标人数（绕过 Increase/Decrease 的 Clamp 上限，直接写字段）。
//   这样之后所有开房间都会用目标人数。
class RoomSlots : public Module
{
public:
    // [BET] 全局目标人数：hkProcessEvent 拦截建房 RPC 时读它改写 Params
    static int TargetSlots;
    static bool FakeDisplayOn;
    static int FakeDisplayCurrent;
    static int FakeDisplayMax;
    NumberSetting* maxPlayers = New<>(NumberSetting(xorstr_("MaxPlayers"), 64.f, 1.f, 64.f, xorstr_("%.0f")));
    // [BET] 显示人数欺骗：只改本客户端 TryGetActiveSessionPopulation 的返回值(UI显示)，
    //   不影响 EOS 服务端真实人数、也不影响别人客户端看到的数字。
    BooleanSetting* fakeDisplay = New<>(BooleanSetting(xorstr_("FakeDisplay"), false));
    NumberSetting* fakeCurrent = New<>(NumberSetting(xorstr_("FakeCurrent"), 85.f, 0.f, 999.f, xorstr_("%.0f")));
    NumberSetting* fakeMax = New<>(NumberSetting(xorstr_("FakeMax"), 100.f, 1.f, 999.f, xorstr_("%.0f")));

    RoomSlots() : Module(xorstr_("RoomSlots")) {}

    // ★ 关闭模块必须清零全局目标，否则 hook 会继续强制改人数（用户要求：关了就失效）
    void OnDisable() override
    {
        TargetSlots = 0;
        FakeDisplayOn = false;
        Log::WriteDiagFile("DIAG: RoomSlots disabled, hooks cleared");
    }
    void OnShutdownModule() override { OnDisable(); }

    void OnUpdate() override
    {
        int want = (int)maxPlayers->value;
        if (want < 1) want = 1;
        if (want > 64) want = 64;

        // 找所有房间设置 UI 实例（GObjects 遍历，EOS 房间界面实例）
        TargetSlots = want;   // 供 ProcessEvent hook 读取
        FakeDisplayOn = fakeDisplay->value;
        FakeDisplayCurrent = (int)fakeCurrent->value;
        FakeDisplayMax = (int)fakeMax->value;
        auto widgets = Instances::GetAllInstancesOf<UBETMultiplayerSettingsWidget>();
        for (auto* w : widgets)
        {
            if (!w) continue;
            // ★ 必须同时改 MaxSelectablePlayers@0x340，否则 ClampMaxPlayers() 会把 64 夹回原上限
            int* maxSel = (int*)((uint8_t*)w + 0x340);
            if (*maxSel < want) *maxSel = want;
            // SelectedMaxPlayers @ 0x378，直接写（不走 ClampMaxPlayers）
            int* sel = (int*)((uint8_t*)w + 0x378);
            if (*sel != want)
            {
                *sel = want;
                static int rlog = 0;
                if (++rlog % 60 == 1)
                {
                    char b[128];
                    _snprintf_s(b, sizeof(b), _TRUNCATE, "DIAG: RoomSlots set SelectedMaxPlayers=%d", want);
                    Log::WriteDiagFile(b);
                }
            }
        }
    }
};

inline int RoomSlots::TargetSlots = 0;
inline bool RoomSlots::FakeDisplayOn = false;
inline int RoomSlots::FakeDisplayCurrent = 0;
inline int RoomSlots::FakeDisplayMax = 0;
