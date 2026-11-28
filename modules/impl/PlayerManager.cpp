#include "pch.h"
#include "PlayerManager.h"

// [BET] FGameplayAttributeData 布局：前 8 字节 pad, BaseValue@+0x8, CurrentValue@+0xC
static float ReadAttrCur(const uint8_t* attr, size_t off)
{
    return *(const float*)(attr + off + 0xC);
}
static void WriteAttrFull(uint8_t* attr, size_t off, float v)
{
    *(float*)(attr + off + 0x8) = v;  // BaseValue
    *(float*)(attr + off + 0xC) = v;  // CurrentValue
}

void PlayerManager::OnUpdate()
{
    auto PC = Instances::GetPlayerController();
    if (!PC || !PC->PlayerState) return;
    auto* PS = static_cast<ASurvivorPlayerState*>(PC->PlayerState);
    if (!PS || !PS->IsA(ASurvivorPlayerState::StaticClass())) return;
    auto* attr = PS->GetSurvivorAttributeSet();
    if (!attr) return;

    uint8_t* a = (uint8_t*)attr;
    const float maxStam = ReadAttrCur(a, 0x48);  // MaxStamina.CurrentValue
    const float maxSan  = ReadAttrCur(a, 0x78);  // MaxSanity.CurrentValue

    // 体力/理智满值：BaseValue 与 CurrentValue 一起写，避免被 GAS 回退
    if (infiniteStamina->value && maxStam > 0.f && maxStam < 100000.f)
        WriteAttrFull(a, 0x38, maxStam);  // Stamina = MaxStamina
    if (infiniteSanity->value && maxSan > 0.f && maxSan < 100000.f)
        WriteAttrFull(a, 0x68, maxSan);   // Sanity = MaxSanity

    static int pmLog = 0;
    if (++pmLog % 120 == 1)
    {
        char b[128];
        _snprintf_s(b, 128, _TRUNCATE, "DIAG: PM tick stam=%.0f/%.0f san=%.0f/%.0f",
            ReadAttrCur(a, 0x38), maxStam, ReadAttrCur(a, 0x68), maxSan);
        Log::WriteDiagFile(b);
    }
}
