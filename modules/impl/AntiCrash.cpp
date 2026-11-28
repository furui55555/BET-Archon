#include "pch.h"
#include "AntiCrash.h"

#include "../../Utils/Utils.h"
#include "../../Core/Managers/NotificationManager.h"

void AntiCrash::OnFunctionEvent(FunctionEvent* event)
{
    VMProtectBeginMutation("AntiCrash::OnFunctionEvent");
    if (!event) { VMProtectEnd(); return; }

    // [BET] 通用防崩溃：拦截 context/function 为空指针的 ProcessEvent
    //   （原版 AntiCrash 的 Dismembered/Ragdoll/RowBoat 分支依赖 ETB 专有类，BET 无对应，已删）
    if (nullFunction->value &&
        (!event->context || !Utils::ShouldUsePointer64(event->context) ||
         !event->function || !Utils::ShouldUsePointer64(event->function)))
    {
        Log::Error(xorstr_("Function is Null!"));
        event->cancel = true;
        VMProtectEnd();
        return;
    }

    VMProtectEnd();
}
