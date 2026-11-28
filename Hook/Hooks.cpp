#include "pch.h"
#include "Hooks.h"

#include "DX12Hook.h"
#include "FunctionHook.h"
#include "GameRenderHook.h"
#include "../Archon.h"
#include "../Core/Memory.h"
#include "../Core/Managers/ActorsFindManager.h"
#include "../Core/Managers/SoundManager.h"
#include "../Core/Module/features.h"
#include "../Utils/Auth/Auth.h"
#include "../Utils/World/FTickCallbackSystem.h"
#pragma comment(lib, "Winmm.lib")

bool Hooks::onInitSDK()
{
	VMProtectBeginUltra("Initialize SDK");
	
	Log::Info(xorstr_("Injected! Initializing SDK..."));
	
	// [BET] GObjects：改回特征码扫描（用户要求）。
	//   ETB 特征码 `48 8B 05 ? ? ? ? 48 8B 0C C8 48 8B 04 D1` 在 BET 0 命中
	//   （BET 是 48 8D 04 D1 = lea 而非 mov）。BET 专属特征码命中 158 处，但全部解析出
	//   同一个 GObjects 地址(0xC1A8F60) → 扫第一条 + rip相对偏移即可，跨版本自适应。
	//   fallback：特征码失败则用 SDK 静态 RVA。
	uintptr_t GObjectsAddress = Memory::FindPattern(xorstr_("48 8B 05 ? ? ? ? 48 8B 0C C8 48 8D 04 D1"));
	if (!GObjectsAddress)
	{
		Log::Info(xorstr_("GObjects pattern not found, fallback to SDK RVA"));
		GObjectsAddress = InSDKUtils::GetImageBase() + Offsets::GObjects;
	}
	else
	{
		GObjectsAddress = GObjectsAddress + *reinterpret_cast<int32_t*>(GObjectsAddress + 3) + 7;
	}
	UObject::GObjects.InitManually(reinterpret_cast<void*>(GObjectsAddress));

	if (!UObject::GObjects.GetTypedPtr()) {
		Log::Error(xorstr_("GObjects pointer is null after manual initialization!"));
		VMProtectEnd();
		return false;
	}
	
	Log::Success(xorstr_("SDK Initialized! Found ") + std::to_string(UObject::GObjects->Num()) + xorstr_(" objects."));
	VMProtectEnd();
	return true;
}

bool Hooks::Initialize()
{
	VMProtectBeginUltra("Initialize Hooks");

	if (!Auth::PerformAuth())
	{
		MessageBoxA(NULL, xorstr_("客户端不可用!"), xorstr_("Error"), MB_OK | MB_ICONERROR);
		VMProtectEnd();
		return false;
	}
	
	
	if (!onInitSDK())
	{
		VMProtectEnd();
		return false;
	}

	Instances::Initialize();
	
	if (MH_Initialize() != MH_OK){
		Log::Error(xorstr_("Failed to initialize MinHook!"));
		VMProtectEnd();
		return false;
	}
	
	FunctionHook::Initialize();
	GameRenderHook::Initialize();
	
	if (!DX12Hook::Initialize())
	{
		VMProtectEnd();
		return false;
	}

	if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK)
	{
		Log::Error(xorstr_("EnableHook failed!"));
		VMProtectEnd();
		return false;
	}
	
	Log::Success(xorstr_("Hooks initialized successfully!"));
	
	VMProtectEnd();
	return true;
}

void Hooks::Shutdown()
{
	VMProtectBeginVirtualization("Shutdown All");
	
	ModuleManager::Get().Shutdown();
	// [BET] 无文字聊天，ResetChat 移除
	Archon::GetWorldManager()->Reset();
	Archon::GetRotationManager()->OnStop();
	Archon::GetConfigManager()->Save(xorstr_("Default"));
	std::this_thread::sleep_for(std::chrono::milliseconds(500));
	GameRenderHook::Shutdown();
	DX12Hook::Shutdown();
	SoundManager::Get().Shutdown();
	
	VMProtectEnd();
}



