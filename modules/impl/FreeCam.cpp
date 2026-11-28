#include "pch.h"
#include "FreeCam.h"

#include "../../Utils/InputUtils.h"

void FreeCam::OnUpdate()
{
    auto PC = Instances::GetPlayerController();
      
    if (!PC) return;
    
    if (!bIsInitialized)
    {
        VirtualLocation = PC->K2_GetActorLocation();
        VirtualRotation = PC->ControlRotation;
        lockedControlRot = PC->ControlRotation;   // [BET] 锁角色朝向用
        bIsInitialized = true;
    }

    FVector moveDirection = {0.f, 0.f, 0.f};
    auto* rm = Archon::GetRotationManager();
    if (!rm) return;   // [BET] 防崩溃：注入早期RM可能未就绪
    FRotator realRotation = rm->GetRealRotation();

    // [BET 自由视角修复] 相机朝向由 ImGui MouseDelta 独立驱动（不跟 RealRotation/角色朝向）：
    //   ★ 上一版把 RealRotation 增量累加到 VirtualRotation = 相机和角色同步转，等于没修。
    //   现在鼠标 delta 只驱动相机；同时每帧把 ControlRotation 锁回初始值(角色不动)。
    if (rotationLock->value)
    {
        ImVec2 md = ImGui::GetIO().MouseDelta;
        float sens = 0.15f;
        VirtualRotation.Yaw   += md.x * sens;
        VirtualRotation.Pitch -= md.y * sens;
        if (VirtualRotation.Pitch > 89.f) VirtualRotation.Pitch = 89.f;
        if (VirtualRotation.Pitch < -89.f) VirtualRotation.Pitch = -89.f;
        // 锁角色朝向：ControlRotation 强制写回初始化值（引擎每帧会改它，必须每帧覆盖）
        PC->ControlRotation = lockedControlRot;
    }

    // 锁真实角色朝向：每帧写回自由视角开启瞬间的朝向(用locomotion的Yaw)
    if (rotationLock->value)
    {
        auto pawn = Instances::GetPlayerCharacter();
        if (pawn && pawn->CharacterMovement)
        {
            // 引擎可能每帧把角色掰回 ControlRotation，这里写回当前角色朝向的初始值
            // 用 bUseControllerRotationYaw 关闭，让角色不再跟随 ControlRotation
            uint8_t* flags = (uint8_t*)pawn + 0x228;   // APawn::bUseControllerRotationYaw @ +0x228 bit1
            if (flags) *flags &= ~(1 << 1);
        }
    }

    FRotator horizontalRotation = FRotator(0.f, realRotation.Yaw, 0.f);

    FVector forward = rm->GetForwardVector(horizontalRotation);
    FVector right = rm->GetRightVector(horizontalRotation);

    if (InputUtils::IsKeyDown('W', true)) moveDirection += forward;
    if (InputUtils::IsKeyDown('S', true)) moveDirection -= forward;
    if (InputUtils::IsKeyDown('D', true)) moveDirection += right;
    if (InputUtils::IsKeyDown('A', true)) moveDirection -= right;
    if (InputUtils::IsKeyDown(VK_SPACE, true)) moveDirection.Z += 1.0f;
    if (InputUtils::IsKeyDown(VK_LSHIFT, true)) moveDirection.Z -= 1.0f;
        
    if (!moveDirection.IsZero())
    {
        moveDirection.Normalize();
            
        FVector delta = moveDirection;
        delta.X *= hSpeed->value;
        delta.Y *= hSpeed->value;
        delta.Z *= vSpeed->value;
            
        VirtualLocation += delta;
    }
}

void FreeCam::OnUpdateViewPoint(FMinimalViewInfo* viewInfo)
{
    
    if (IsEnabled())
    {
        auto cameraManager = ModuleManager::Get().GetModule<CameraManager>();
        
        viewInfo->Location = VirtualLocation;
        viewInfo->Location.Z += cameraManager ? cameraManager->GetEyeHeight() : 64.0f;
        // [BET 自由视角修复] 相机朝向用独立 VirtualRotation，不跟玩家 ControlRotation(角色朝向)走
        viewInfo->Rotation = VirtualRotation;
    }
}

void FreeCam::OnKeyEvent(KeyEvent* event)
{
    std::vector<int> keys = {'W', 'A', 'S', 'D', VK_SPACE, VK_LSHIFT, VK_LCONTROL};

    if (!event->mouse && event->type == Pressed && std::find(keys.begin(), keys.end(), event->key) != keys.end())
    {
        event->cancel = true;
    }
}

