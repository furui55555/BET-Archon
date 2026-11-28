#pragma once
#include "../Module.h"

// ★ BET 时间加速独立模块（用户要求：菜单里要能看见）
//   两个逻辑：
//   模式0 SelfOnly  ：写 Character->CustomTimeDilation（EUI 方式，仅自己加速，怪物不变）
//   模式1 RealGlobal：UGameplayStatics::SetGlobalTimeDilation（怪物/世界都加速）
class TimeSpeed : public Module
{
public:
    ModeSetting* timeMode = New<>(ModeSetting(xorstr_("TimeMode"), 0,
        std::vector<std::string>{xorstr_("SelfOnly"), xorstr_("RealGlobal")}));
    NumberSetting* timeDilation = New<>(NumberSetting(xorstr_("TimeDilation"), 2.0f, 0.1f, 10.f, xorstr_("%.1f")));

    ASurvivorCharacter* boundPawn = nullptr;

    TimeSpeed() : Module(xorstr_("TimeSpeed")) {}

    void OnShutdownModule() override { if (IsEnabled()) OnDisable(); }

    void OnDisable() override
    {
        auto P = Instances::GetPlayerCharacter();
        if (P) P->CustomTimeDilation = 1.f;
        auto W = Instances::GetWorld();
        if (W) UGameplayStatics::SetGlobalTimeDilation((UObject*)W, 1.f);
        boundPawn = nullptr;
    }

    void OnUpdate() override
    {
        auto Pawn = Instances::GetPlayerCharacter();
        if (!Pawn) return;
        boundPawn = Pawn;

        auto W = Instances::GetWorld();
        if (timeMode->index == 0)
        {
            // 仅自己：怪物/世界不变 —— ★ 必须把上次的全局加速还原，否则切模式后残留
            if (W) UGameplayStatics::SetGlobalTimeDilation((UObject*)W, 1.f);
            Pawn->CustomTimeDilation = timeDilation->value;
        }
        else
        {
            // 真全局：怪物/世界都加速 —— ★ 必须把自己加速还原
            Pawn->CustomTimeDilation = 1.f;
            if (W) UGameplayStatics::SetGlobalTimeDilation((UObject*)W, timeDilation->value);
        }
    }
};
