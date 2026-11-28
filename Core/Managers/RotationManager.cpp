#include "pch.h"
#include "RotationManager.h"

#include "../../modules/impl/FreeCam.h"
#include "../../modules/impl/AntiAim.h"
#include "../../Utils/InputUtils.h"

void RotationManager::OnStop()
{
    StopRotation();
    bIsStop = true;
    auto PC = Instances::GetPlayerController();
    if (!PC) return;
    PC->ControlRotation = RealRotation;
}

void RotationManager::SetRotation(
    FRotator NewTarget,
    float TimeMs,
    int Priority
)
{
    if (bIsRotating && Priority < CurrentPriority)
        return;
    
    CurrentPriority = Priority;

    float velocity = NormalizeAngle(NewTarget.Yaw - CurrentFakeRotation.Yaw);
    LastYawVelocity = velocity;

    TargetRotation = NewTarget;
    RotateDurationMs = TimeMs;
    StartRotation = CurrentFakeRotation;
    StartTime = std::chrono::steady_clock::now();

    bIsRotating = true;
}

    
void RotationManager::StopRotation()
{
    bIsRotating = false;
    CurrentFakeRotation = RealRotation;
    LastYawVelocity = 0;
    CurrentPriority = INT_MIN;
}

void RotationManager::OnUpdate()
{
    VMProtectBeginMutation("RotationManager::OnUpdate");

    auto PC = Instances::GetPlayerController();
    if (!PC || bIsStop)
    {
        VMProtectEnd();
        return;
    }

    EnsureInitialized(PC);

    auto cameraManager = ModuleManager::Get().GetModule<CameraManager>();

    float CurrentFPS = 60.0f;
    if (ImGui::GetCurrentContext())
        CurrentFPS = ImGui::GetIO().Framerate;
    if (CurrentFPS < 10.0f) CurrentFPS = 60.0f;

    float BaseFPS = 75.0f;
    float FPSFactor = BaseFPS / CurrentFPS;

    // [BET] 硬编码 PlayerInput+0x108/0x10C 是 ETB UE4.27 偏移，BET UE5.7 上读到错误值 →
    //   方向反转。无条件禁用这条路径，RealRotation 只由 OnUpdateViewPoint 的 ControlRotation 增量驱动。
    if (false && cameraManager && cameraManager->IsEnabled() && cameraManager->cameraInputFix->value && PC->PlayerInput)
    {
        float RawYawInput = *(float*)((uintptr_t)PC->PlayerInput + 0x108);
        float RawPitchInput = *(float*)((uintptr_t)PC->PlayerInput + 0x10C);

        float NormalizedYaw = RawYawInput * FPSFactor;
        float NormalizedPitch = RawPitchInput * FPSFactor;

        float ScaleYaw = cameraManager->scaleYaw->value;
        float ScalePitch = cameraManager->scalePitch->value;

        RealRotation.Yaw = NormalizeAngle(RealRotation.Yaw + NormalizedYaw * ScaleYaw);
        RealRotation.Pitch = ClampPitch(RealRotation.Pitch + NormalizedPitch * ScalePitch);
    }

    VMProtectEnd();
}




void RotationManager::OnUpdateViewPoint(ULocalPlayer* LocalPlayer, FMinimalViewInfo* OutViewInfo)
{
    VMProtectBeginMutation("RotationManager::OnUpdateViewPoint");

    auto PC = Instances::GetPlayerController();
    if (!PC || bIsStop || !OutViewInfo)
    {
        VMProtectEnd();
        return;
    }

    EnsureInitialized(PC);

    // [BET 反自瞄正解] 完全照 Archon Free 原版机制：
    //   - RealRotation 用【增量】累加（不能用=ControlRotation，否则写回假视角会污染真视角）
    //   - ControlRotation = CurrentFakeRotation → 角色朝向转（第三人称看到 + 别人看到）
    //   - OutViewInfo->Rotation = RealRotation → 自己的相机不转（第一人称稳定）
    FRotator CurrentControlRot = PC->ControlRotation;

    // [BET] 禁用 ETB 硬编码 PlayerInput 偏移（UE5.7 上读错导致方向乱）
    const bool bUsingInputFix = false;
    if (!bUsingInputFix)
    {
        float DeltaYaw = NormalizeAngle(CurrentControlRot.Yaw - LastAppliedControlRotation.Yaw);
        float DeltaPitch = NormalizeAngle(CurrentControlRot.Pitch - LastAppliedControlRotation.Pitch);
        RealRotation.Yaw   = NormalizeAngle(RealRotation.Yaw + DeltaYaw);
        RealRotation.Pitch = ClampPitch(RealRotation.Pitch + DeltaPitch);
    }

    if (bIsRotating)
        UpdateInterpolation();       // 更新 CurrentFakeRotation（假视角在转）
    else
        CurrentFakeRotation = RealRotation;

    // ★★ [BET 关键] ControlRotation 必须保持引擎真视角：
    //   ① 移动方向(W/A/S/D)由它算 → 写假视角会导致按W转圈；
    //   ② 自己的相机也由它算 → 写假视角会导致自己跟着转。
    //   角色朝向改由每帧 K2_SetActorRotation(CurrentFakeRotation) 单独实现（见 Archon::OnUpdate）。
    //   LastAppliedControlRotation 保持=真视角，确保增量计算不被假视角污染。
    LastAppliedControlRotation = CurrentControlRot;

    // ★ 自己的相机 = 真视角（不跟着转）
    FVector Local = Instances::GetPlayerLocation();
    float BackRoll = OutViewInfo->Rotation.Roll;
    if (!Local.IsZero())
        OutViewInfo->Rotation = RealRotation;

    auto cameraManager = ModuleManager::Get().GetModule<CameraManager>();
    auto freecam = ModuleManager::Get().GetModule<FreeCam>();
    if (cameraManager && cameraManager->IsEnabled())
        cameraManager->OnUpdateViewPoint(OutViewInfo);
    if (freecam && freecam->IsEnabled())
        freecam->OnUpdateViewPoint(OutViewInfo);

    if (!Local.IsZero() && (!cameraManager || !cameraManager->IsEnabled() ||
        !cameraManager->cameraFix->value || !cameraManager->ignoreRoll->value))
        OutViewInfo->Rotation.Roll = BackRoll;

    VMProtectEnd();
}


void RotationManager::OnFunctionEvent(FunctionEvent* event)
{
    VMProtectBeginMutation("RotationManager::OnFunctionEvent");
    auto freecam = ModuleManager::Get().GetModule<FreeCam>();
    auto antiAim = ModuleManager::Get().GetModule<AntiAim>();
    // [BET] 放宽门控：BET Enhanced Input 的 MoveForward/MoveRight 是 UFUNCTION 走 PE，
    //   只要 AntiAim 开着就修移动（不要求 bIsRotating，因为可能在旋转停止帧仍有残留）
    if (!antiAim || !antiAim->IsEnabled() || bIsStop || (freecam && freecam->IsEnabled()))
    {
        VMProtectEnd();
        return;
    }
    if (!bIsRotating) { VMProtectEnd(); return; }

    std::string funcName = event->functionName;
    
    if (funcName.find(xorstr_("MoveForward")) != std::string::npos)
        ApplyMoveFix((float*)event->parms, true);
    else if (funcName.find(xorstr_("MoveRight")) != std::string::npos)
        ApplyMoveFix((float*)event->parms, false);

    VMProtectEnd();
}

__declspec(noinline) void RotationManager::UpdateInterpolation()
{
    VMProtectBeginMutation("RotationManager::UpdateInterpolation");
    
    auto now = std::chrono::steady_clock::now();
       
    float elapsedMs = std::chrono::duration<float, std::milli>(now - StartTime).count();

    if (elapsedMs >= RotateDurationMs)
    {
        CurrentFakeRotation = RealRotation;
        LastYawVelocity = 0;
        bIsRotating = false;
        CurrentPriority = INT_MIN;
    }
    else
    {
        float deltaYaw = NormalizeAngle(TargetRotation.Yaw - StartRotation.Yaw);
        float deltaPitch = ClampPitch(TargetRotation.Pitch - StartRotation.Pitch);

        CurrentFakeRotation.Yaw = NormalizeAngle(StartRotation.Yaw + deltaYaw);
        CurrentFakeRotation.Pitch = ClampPitch(StartRotation.Pitch + deltaPitch);
    }
    VMProtectEnd();
}

void RotationManager::ApplyMoveFix(float* inputVal, bool bIsMoveForward)
{
    VMProtectBeginMutation("RotationManager::ApplyMoveFix");
    if (!inputVal)
    {
        VMProtectEnd();
        return;
    }
        
    float DeltaYaw = NormalizeAngle(RealRotation.Yaw - CurrentFakeRotation.Yaw);
    DeltaYaw += LastYawVelocity;
    if (std::abs(DeltaYaw) < 1.0f)
    {
        VMProtectEnd();
        return;
    }

    float DeltaRad = DegToRad(DeltaYaw);
    float Cos = cosf(DeltaRad);
    float Sin = sinf(DeltaRad);

    float Fwd = 0.f, Rgt = 0.f;
    if (InputUtils::IsKeyDown('W', true)) Fwd = 1.f;
    else if (InputUtils::IsKeyDown('S', true)) Fwd = -1.f;
    if (InputUtils::IsKeyDown('D', true)) Rgt = 1.f;
    else if (InputUtils::IsKeyDown('A', true)) Rgt = -1.f;

    if (Fwd == 0.f && Rgt == 0.f)
    {
        VMProtectEnd();
        return;
    }

    if (bIsMoveForward) *inputVal = Fwd * Cos - Rgt * Sin;
    else *inputVal = Fwd * Sin + Rgt * Cos;

    VMProtectEnd();
}
