#pragma once
#include "../Module.h"

// ★ BET 版 AntiCrash：原版针对 ETB 专有类(UCostume/ABP_Dismembered/BP_Ragdoll/RowBoat)，
//   BET SDK 全没有。只保留通用防护 NullFunction（拦截 context/function 为空指针的 ProcessEvent）。
class AntiCrash : public Module
{
public:
    BooleanSetting* nullFunction = New<>(BooleanSetting(xorstr_("NullFunction"), true));

    AntiCrash() : Module(xorstr_("AntiCrash")) {}

    void OnFunctionEvent(FunctionEvent* event) override;
};
