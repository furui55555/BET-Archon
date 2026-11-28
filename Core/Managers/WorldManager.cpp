#include "pch.h"
#include "WorldManager.h"

#include "../../Utils/Utils.h"
#include "../Instance/Instances.hpp"

void GWorldManager::OnFunctionEvent(FunctionEvent* event)
{
 
}


void GWorldManager::OnUpdate()
{
    VMProtectBeginMutation("GWorldManager::OnUpdate");
    
    UWorld* World = Instances::GetWorld();
    if (!World)
    {
        VMProtectEnd();
        return;
    }
    AWorldSettings* Settings = World->K2_GetWorldSettings();
    if (!Settings)
    {
        VMProtectEnd();
        return;
    }
    
    if (Settings->TimeDilation != TICK_TIMER)
    {
        Settings->TimeDilation = TICK_TIMER;
    }

    auto* Pawn = Instances::GetPlayerCharacter();
    auto* PC = Instances::GetPlayerController();
   
    
#if 0 // [BET] ETB推物/爬绳状态字段，BET无
    if (Pawn)
    {
        if (Pawn->IsPushing)
        {
            Pawn->IsPushing = false;
            Pawn->StopPushingActor_SERVER(nullptr);
        }
        if (Pawn->IsClimbing || Pawn->IsClimbingLadder)
        {
            Pawn->IsClimbing = false;
            Pawn->IsClimbingLadder = false;
        }

        if (Pawn->IsHoldingRope)
        {
            Pawn->IsHoldingRope = false;
        }
    }
    

#endif
    if (PC)
    {
        auto playerState = PC->PlayerState;

        if (playerState)
        {
            // [BET] UE5.7: APlayerState::Ping 改为 CompressedPing(uint8) @ 0x2C0，
            //   UE 内部存 pingMs/4 → 还原 ×4（同原版 ETB 的 playerState->Ping*4）
            uint8_t compressedPing = *(uint8_t*)((uint8_t*)playerState + 0x2C0);
            Ping = (int)compressedPing * 4;
            PlayerName = Utils::ReadWideStringFromAddress(playerState->PlayerNamePrivate, 128);
            VMProtectEnd();
            return;
        }
    }
    
    Ping = 0;
    if (PlayerName.empty()) PlayerName = xorstr_("User");
    VMProtectEnd();
}

void GWorldManager::SetSpeed(float NewSpeed)
{
    TICK_TIMER = NewSpeed;
    OnUpdate();
}

void GWorldManager::Reset()
{
    TICK_TIMER = 1.0f;

    UWorld* World = Instances::GetWorld(); 
    if (!World) return;
    
    AWorldSettings* Settings = World->K2_GetWorldSettings();
    if (!Settings) return;
    
    if (Settings->TimeDilation != TICK_TIMER)
    {
        Settings->TimeDilation = TICK_TIMER;
    }
}
