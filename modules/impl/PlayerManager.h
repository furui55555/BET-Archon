#pragma once
#include "../Module.h"

// [BET] GAS 版 PlayerManager：BET 用 SurvivorAttributeSet(FGameplayAttributeData) 存体力/理智。
//   FGameplayAttributeData: 前 8 字节 pad, BaseValue@+0x8, CurrentValue@+0xC
//   USurvivorAttributeSet: Stamina@0x38, MaxStamina@0x48, Sanity@0x68, MaxSanity@0x78
class PlayerManager : public Module
{
public:
    BooleanSetting* infiniteSanity = New<>(BooleanSetting(xorstr_("Infinite Sanity"), true));
    BooleanSetting* infiniteStamina = New<>(BooleanSetting(xorstr_("Infinite Stamina"), true));

    void OnUpdate() override;

    PlayerManager() : Module(xorstr_("PlayerManager")) {}
};
