#include "pch.h"
#include "Flight.h"

#include "FreeCam.h"
#include "../../Utils/InputUtils.h"

// ★ BET 本地飞行：恢复原来的实现（RotationManager 方向 + 关重力 + Flying + 写坐标）。
//   不抄 EUI。方向问题已在 RotationManager 根治（禁用 ETB 硬编码 PlayerInput 偏移）。
void Flight::OnUpdate()
{
    VMProtectBeginMutation("Flight::OnUpdate");

    auto freecam = ModuleManager::Get().GetModule<FreeCam>();
    auto PC = Instances::GetPlayerController();
    auto Pawn = Instances::GetPlayerCharacter();

    if (!PC || !Pawn)
    {
        VMProtectEnd();
        return;
    }

    auto MovementComponent = Pawn->CharacterMovement;
    auto CapsuleComponent = Pawn->CapsuleComponent;
    if (!MovementComponent || !CapsuleComponent)
    {
        VMProtectEnd();
        return;
    }

    if (!bIsInitialized)
    {
        VirtualLocation = Pawn->K2_GetActorLocation();
        bIsInitialized = true;
    }

    // 首次接管：保存原重力/模式
    if (!bNetTaken || ownedPawn != Pawn)
    {
        oldGravity = MovementComponent->GravityScale;
        oldMovementMode = (uint8)MovementComponent->MovementMode;
        ownedPawn = Pawn;
        bNetTaken = true;
    }

    // 本地：关重力 + Flying 模式（房主=服务端时权威飞行）
    if (MovementComponent->GravityScale != 0.f)
        MovementComponent->GravityScale = 0.f;
    if (MovementComponent->MovementMode != EMovementMode::MOVE_Flying)
        MovementComponent->SetMovementMode(EMovementMode::MOVE_Flying, 0);

    if (freecam && freecam->IsEnabled())
    {
        VMProtectEnd();
        return;
    }

    // ★ 方向用 RotationManager 的 RealRotation（已修复为真实 ControlRotation 增量）
    FVector moveDirection = {0.f, 0.f, 0.f};
    auto* rm = Archon::GetRotationManager();
    if (!rm) { VMProtectEnd(); return; }   // [BET] 防崩溃：注入早期RM可能未就绪
    FRotator realRotation = rm->GetRealRotation();
    FRotator horizontalRotation = FRotator(0.f, realRotation.Yaw, 0.f);
    FVector forward = rm->GetForwardVector(horizontalRotation);
    FVector right = rm->GetRightVector(horizontalRotation);

    if (InputUtils::IsKeyDown('W', true)) moveDirection += forward;
    if (InputUtils::IsKeyDown('S', true)) moveDirection -= forward;
    if (InputUtils::IsKeyDown('D', true)) moveDirection += right;
    if (InputUtils::IsKeyDown('A', true)) moveDirection -= right;
    if (InputUtils::IsKeyDown(VK_SPACE, true)) moveDirection.Z += 1.0f;
    if (InputUtils::IsKeyDown(VK_LSHIFT, true) || InputUtils::IsKeyDown(VK_LCONTROL, true)) moveDirection.Z -= 1.0f;

    if (!moveDirection.IsZero())
    {
        moveDirection.Normalize();
        FVector delta = moveDirection;
        delta.X *= hSpeed->value;
        delta.Y *= hSpeed->value;
        delta.Z *= vSpeed->value;
        VirtualLocation += delta;
    }

    if (noCollision->value && CapsuleComponent->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
        CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    MovementComponent->Velocity = {0, 0, 0};
    Pawn->K2_SetActorLocation(VirtualLocation, false, nullptr, true);   // bTeleport=true

    VMProtectEnd();
}
