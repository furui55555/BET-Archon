#pragma once
#include "../Module.h"
#include "../../Utils/Utils.h"
#include "../../Utils/World/TimerHandler.h"
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

// ============================================================================
// BET 刷物品（重写）
//   1. 保留 Module 继承 + 原有英文设置项（C:\BETArchon\Configs\lang_zh.txt 映射中文）
//   2. 移植 EUI-NEO 实测可用的 GObjects ResolveItemClass：
//      扫描 GObjects 找 UBETInventoryItemDefinition 子类实例
//      （UObject::Class @0x10 → UClass，沿 SuperStruct @0x40 链判断继承），
//      拿到真实类名（如 BP_Coffee_Definition）传给 SpawnItem / ServerSpawnItem。
//      扫不到类名时 Fallback 用 GameplayTag 原文。
//   3. 移植 EUI 的「spawn 前快照 + 50ms 后把新 pickup 移到脚前地面」落地逻辑
//      （简化版：不做向下 trace，直接放到玩家 Z-80），解决物品抱在手上 / 进背包的问题
//   4. autoDisabled（CloseAfterSpawn）默认改为 false（保留设置项但不自动关闭），
//      避免 auto-close 导致模块被 Disable 后落地逻辑无法执行
//   5. 成功 / 失败 / 关闭均写 Log::Info → C:\BETArchon\log.txt
// ============================================================================
class ItemSpawner : public Module
{
public:
    struct GameItemInfo { const wchar_t* tag; const wchar_t* name_cn; };

    static const std::vector<GameItemInfo>& GetItemDatabase()
    {
static std::vector<GameItemInfo> items = {
        {L"Item.Pickup.AlmondWater", L"杏仁水"},
        {L"Item.Pickup.ApplePie", L"苹果派"},
        {L"Item.Pickup.Apple", L"苹果"},
        {L"Item.Pickup.Bandages", L"绷带"},
        {L"Item.Pickup.BoltCutters", L"断线钳"},
        {L"Item.Pickup.Cabbage", L"卷心菜"},
        {L"Item.Pickup.Cake", L"蛋糕"},
        {L"Item.Pickup.Camcorder", L"摄像机"},
        {L"Item.Pickup.CandyCane", L"糖果手杖"},
        {L"Item.Pickup.Canned.SlowCooked", L"罐头晚餐"},
        {L"Item.Pickup.Canned.Sardines", L"沙丁鱼罐头"},
        {L"Item.Pickup.CannedSoup", L"罐头汤"},
        {L"Item.Pickup.Canned.Tomatoes", L"番茄罐头"},
        {L"Item.Pickup.Canned.Tuna", L"金枪鱼罐头"},
        {L"Item.Pickup.Canned.Turkey", L"火鸡罐头"},
        {L"Item.Pickup.Canned.Vegetarian", L"素食罐头汤"},
        {L"Item.Pickup.CheeseWheel", L"奶酪轮"},
        {L"Item.Pickup.ChewingGum", L"口香糖"},
        {L"Item.Pickup.IceCream.Chocolate", L"巧克力冰淇淋"},
        {L"Item.Pickup.Milk.Chocolate", L"巧克力牛奶"},
        {L"Item.Pickup.Coffee", L"咖啡"},
        {L"Item.Pickup.Coin", L"硬币"},
        {L"Item.Pickup.Cookie", L"曲奇"},
        {L"Item.Pickup.Coupon", L"普通优惠券"},
        {L"Item.Pickup.Cupcake", L"纸杯蛋糕"},
        {L"Item.Pickup.ElectricalTape", L"绝缘胶带"},
        {L"Item.Pickup.EnergyDrink", L"能量饮料"},
        {L"Item.Pickup.FlourBag", L"面粉袋"},
        {L"Item.Pickup.FrozenCauliflower", L"冷冻花椰菜"},
        {L"Item.Pickup.Fuse", L"保险丝"},
        {L"Item.Pickup.Gasoline", L"汽油"},
        {L"Item.Pickup.GingerBreadMan", L"姜饼人"},
        {L"Item.Pickup.GoldenFlakes", L"金色麦片"},
        {L"Item.Pickup.GranolaSquare", L"格兰诺拉燕麦棒"},
        {L"Item.Pickup.Valve.Green", L"绿色阀门"},
        {L"Item.Pickup.HardHat", L"安全帽"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.0", L"0层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.1", L"1层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.2", L"2层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.37", L"37层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.3", L"3层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.4", L"4层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.6", L"6层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.FUN", L"FUN层小礼物"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.Neg1", L"-1层小礼物"},
        {L"Item.Pickup.KeyCard", L"逃亡钥匙卡"},
        {L"Item.Pickup.Seasonal.Winter.Present.Level.Run", L"逃亡小礼物"},
        {L"Item.Pickup.LiquidPain", L"液体疼痛剂"},
        {L"Item.Pickup.Milk.Carton", L"牛奶盒"},
        {L"Item.Pickup.Milk.Gallon", L"加仑牛奶"},
        {L"Item.Pickup.MoldyBanana", L"发霉香蕉"},
        {L"Item.Pickup.MovieTape", L"电影录像带"},
        {L"Item.Pickup.OliveOil", L"橄榄油"},
        {L"Item.Pickup.OrangeJuice", L"橙汁"},
        {L"Item.Pickup.Orange", L"橙子"},
        {L"Item.Pickup.PartyHat", L"派对帽"},
        {L"Item.Pickup.Pizza", L"披萨"},
        {L"Item.Pickup.PotatoChips", L"薯片"},
        {L"Item.Pickup.Mod.PriceScanner", L"价格扫描器"},
        {L"Item.Pickup.PunchCard", L"打孔卡片"},
        {L"Item.Pickup.RubberDuck", L"橡皮鸭"},
        {L"Item.Pickup.RustyCanister", L"生锈罐"},
        {L"Item.Pickup.Seasonal.Winter.Present.SantaHat", L"圣诞帽礼物"},
        {L"Item.Pickup.SmallKey", L"小钥匙"},
        {L"Item.Pickup.IceCream.Strawberry", L"草莓冰淇淋"},
        {L"Item.Pickup.ThreeKingsCake", L"国王蛋糕"},
        {L"Item.Pickup.Watermelon", L"西瓜"},
        {L"Item.Pickup.WhiteChocolateCake", L"白巧克力蛋糕"},
        {L"Item.Pickup.WireBundle", L"线束"},
        {L"Item.Pickup.Camcorder", L"摄像朁装备)"},
        {L"Item.Pickup.LiDAR", L"LiDAR扫描仁装备)"},
        {L"Item.Pickup.RubberDuck", L"橡皮鸁装备)"},
        {L"Item.Pickup.SantaHat", L"圣诞帽"},
        {L"Item.Pickup.24vBattery", L"24V电池"},
        {L"Item.Pickup.Cabbage", L"卷心菁可抓)"},
        {L"Item.Pickup.Canned.Sardines", L"沙丁鱼罐夁可抓)"},
        {L"Item.Pickup.Canned.Tuna", L"金枪鱼罐夁可抓)"},
        {L"Item.Pickup.FlourBag", L"面粉袁可抓)"},
        };

        return items;
    }

    // 原有英文设置项（名字保持英文，语言包负责映射中文）
    ModeSetting* item = New<>(ModeSetting(xorstr_("Item"), 0, [this] {
        std::vector<std::string> t;
        for (const auto& i : GetItemDatabase()) t.push_back(Utils::WstringToUtf8(i.name_cn));
        return t;
    }()));
    NumberSetting* spawnCount = New<>(NumberSetting(xorstr_("SpawnCount"), 1, 1, 20, xorstr_("%.0f")));
    BindSetting* spawnBind = New<>(BindSetting(xorstr_("SpawnBind"), Bind(-1)));
    // 保留原设置项，但默认 false：不再刷一次就自动关闭（否则落地逻辑无法执行）
    BooleanSetting* autoDisabled = New<>(BooleanSetting(xorstr_("CloseAfterSpawn"), false));
    BooleanSetting* autoSpawn = New<>(BooleanSetting(xorstr_("AutoSpawn"), false));
    NumberSetting* delay = New<>(NumberSetting(xorstr_("SpawnDelay"), 300, 0, 5000, xorstr_("%.0f")));

    TimerHandler timer;
    bool bSpawnedOnEnable = false;   // 保险：一次 enable 只刷一次

    // 落地：spawn 前记录附近 Actor 快照，spawn 成功后 50ms 把新出现的 pickup 移到脚前地面
    ULONGLONG pendingAt_ = 0;
    std::vector<void*> pendingSnap_;

    ItemSpawner() : Module(xorstr_("ItemSpawner")) {}

    void OnEnable() override
    {
        bSpawnedOnEnable = false;
        Log::Info(xorstr_("ItemSpawner: enabled, pending one-shot spawn")); Log::WriteDiagFile("DIAG: ItemSpawner ENABLED");
    }

    void OnDisable() override
    {
        Log::Info(xorstr_("ItemSpawner: module disabled (spawn cycle complete)"));
    }

    void OnKeyEvent(KeyEvent* event) override
    {
        if (!IsEnabled()) return;
        if (event->type == Pressed &&
            event->mouse == spawnBind->bind.mouse && event->key == spawnBind->bind.key)
        {
            SpawnCurrent();
            if (autoDisabled->value) this->Disable();
        }
    }

    void OnUpdate() override
    {
        // 落地：spawn 成功后 50ms 执行（只对房主有效，客户端位置由服务器同步）
        if (pendingAt_ && GetTickCount64() >= pendingAt_)
        {
            pendingAt_ = 0;
            int landed = LandNewPickups(pendingSnap_);
            pendingSnap_.clear();
            char lb[96];
            _snprintf_s(lb, sizeof(lb), _TRUNCATE, "DIAG: landed %d pickups", landed);
            Log::WriteDiagFile(lb);
            char ib[160];
            _snprintf_s(ib, sizeof(ib), _TRUNCATE,
                "ItemSpawner: landed %d pickups at feet", landed);
            Log::Info(ib);
        }

        if (!IsEnabled()) return;
        if (autoDisabled->value)
        {
            if (bSpawnedOnEnable) return;
            bSpawnedOnEnable = true;
            SpawnCurrent();
            Log::Info(xorstr_("ItemSpawner: auto-close after spawn")); Log::WriteDiagFile("DIAG: ItemSpawner auto-close after spawn");
            this->Disable();
            return;
        }
        // autoDisabled=false：保留原定时连续刷（AutoSpawn + SpawnDelay）
        if (!autoSpawn->value) return;
        if (!timer.passedMs((int)delay->value)) return;
        timer.reset();
        SpawnCurrent();
    }

    // ------------------------------------------------------------------------
    // EUI-NEO 实测可用：GObjects 扫描建「物品定义类」索引
    // ------------------------------------------------------------------------
    struct DefEntry { char norm[96]; char name[128]; };

    static std::vector<DefEntry>& Defs()
    {
        static std::vector<DefEntry> v;
        return v;
    }
    static bool& DefsBuilt()
    {
        static bool b = false;
        return b;
    }

    static void NormName(const char* in, char* out, int cap)
    {
        if (cap <= 0) return;
        out[0] = 0;
        if (!in) return;
        int o = 0;
        for (const char* q = in; *q && o < cap - 1; ++q)
        {
            char c = *q;
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out[o++] = c;
        }
        out[o] = 0;
    }

    // 无 __try 的实际扫描体（内部有 std::string，不能放进 SEH 帧）
    static void BuildItemClassIndexRaw()
    {
        Defs().clear();
        UClass* defClass = UBETInventoryItemDefinition::StaticClass();
        if (!defClass) return;

        int n = UObject::GObjects->Num();
        if (n > 400000) n = 400000;
        for (int i = 0; i < n && (int)Defs().size() < 600; ++i)
        {
            UObject* O = UObject::GObjects->GetByIndex(i);
            if (!O || !O->Class) continue;

            // EUI: UObject::ClassPrivate @0x10 → UClass；沿 SuperStruct @0x40 链判断是否继承自定义类
            bool isDef = false;
            for (UStruct* s = O->Class; s; s = s->SuperStruct)
            {
                if ((UClass*)s == defClass) { isDef = true; break; }
            }
            if (!isDef) continue;

            std::string nm = O->Class->GetName();
            if (nm.empty()) continue;
            char norm[96];
            NormName(nm.c_str(), norm, sizeof(norm));
            if (!norm[0]) continue;

            bool dup = false;
            for (const auto& e : Defs())
                if (strcmp(e.norm, norm) == 0) { dup = true; break; }
            if (dup) continue;

            DefEntry e;
            _snprintf_s(e.norm, sizeof(e.norm), _TRUNCATE, "%s", norm);
            _snprintf_s(e.name, sizeof(e.name), _TRUNCATE, "%s", nm.c_str());
            Defs().push_back(e);
        }

        char lg[160];
        _snprintf_s(lg, sizeof(lg), _TRUNCATE,
            "ItemSpawner: item class index built, %d definitions", (int)Defs().size());
        Log::Info(lg);
        // 诊断：打印前 12 个真实类名，便于核对 tag→类名映射
        for (int i = 0; i < (int)Defs().size() && i < 12; ++i)
        {
            char s[160];
            _snprintf_s(s, sizeof(s), _TRUNCATE,
                "ItemSpawner: def[%d]=%s", i, Defs()[i].name);
            Log::Info(s);
        }
    }

    // 索引绑定的世界；关卡切换后物品定义会重新加载，必须重建索引
    static UWorld*& IndexWorld()
    {
        static UWorld* w = nullptr;
        return w;
    }

    // 只含 POD 的 SEH 包装帧
    static void BuildItemClassIndex()
    {
        // [问题1修复] 不再永久缓存：换关卡后 GObjects 里的物品定义集合会变化
        // （实测首次只扫到 13 个定义，后续关卡加载的 85 个物品永远进不了索引）。
        UWorld* w = Instances::GetWorld();
        if (DefsBuilt() && IndexWorld() == w) return;
        IndexWorld() = w;
        DefsBuilt() = false;
        __try { BuildItemClassIndexRaw(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { Defs().clear(); }
        DefsBuilt() = true;
    }

    // tag 尾段匹配类名：Item.Pickup.Coffee → BP_Coffee_Definition_C → BP_Coffee_Definition
    static bool ResolveItemClass(const char* tag, char* outName, int cap)
    {
        if (outName && cap > 0) outName[0] = 0;
        if (!tag || !tag[0]) return false;
        BuildItemClassIndex();

        const char* tail = tag;
        for (const char* q = tag; *q; ++q) if (*q == '.') tail = q + 1;
        char key[96];
        NormName(tail, key, sizeof(key));
        if (!key[0]) return false;

        for (const auto& e : Defs())
        {
            if (strstr(e.norm, key))
            {
                char nm[128];
                _snprintf_s(nm, sizeof(nm), _TRUNCATE, "%s", e.name);
                size_t L = strlen(nm);
                if (L >= 2 && nm[L - 2] == '_' && nm[L - 1] == 'C') nm[L - 2] = 0; // 去 _C
                _snprintf_s(outName, cap, _TRUNCATE, "%s", nm);
                return true;
            }
        }
        return false;
    }

    static std::wstring ToWide(const char* s)
    {
        return Utils::Utf8ToWstring(std::string(s ? s : ""));
    }

    // [问题1修复] 与 EUI 的 MakeCandidates 完全一致：
    //   tag 尾段 → BP_X_Definition / X / X_Definition（服务端查表的三种写法）
    static int MakeCandidates(const char* tag, char out[3][128])
    {
        const char* tail = tag ? tag : "";
        for (const char* q = tail; *q; ++q) if (*q == '.') tail = q + 1;
        char clean[64];
        int o = 0;
        for (const char* q = tail; *q && o < 63; ++q)
            if ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9'))
                clean[o++] = *q;
        clean[o] = 0;
        if (!clean[0]) return 0;
        _snprintf_s(out[0], 128, _TRUNCATE, "BP_%s_Definition", clean);
        _snprintf_s(out[1], 128, _TRUNCATE, "%s", clean);
        _snprintf_s(out[2], 128, _TRUNCATE, "%s_Definition", clean);
        return 3;
    }

    // EUI 同款：判断 UObject 是否还在 GObjects 槽位中（落地 50ms 内可能被回收）
    static bool AliveObj(UObject* O)
    {
        if (!O) return false;
        __try
        {
            int idx = O->Index;
            if (idx < 0) return false;
            return UObject::GObjects->GetByIndex(idx) == O;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    // ------------------------------------------------------------------------
    // SEH 辅助：只含 POD 指针，FString 由调用方构造（避免 C2712）
    // ------------------------------------------------------------------------
    static bool HasAuthoritySafe(APlayerController* pc)
    {
        bool r = false;
        __try { r = pc->HasAuthority(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { r = false; }
        return r;
    }

    static void EnableCheatsSafe(APlayerController* pc)
    {
        __try { pc->EnableCheats(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { }
    }

    struct SpawnCtx
    {
        UObject* cm;
        UObject* comp;
        bool bHost;
        const FString* name;
        int count;
    };

    static bool DoSpawnSEH(const SpawnCtx* c)
    {
        bool ok = false;
        __try
        {
            if (c->bHost && c->cm && c->cm->IsA(UBETCheatManager::StaticClass()))
            {
                ((UBETCheatManager*)c->cm)->SpawnItem(*c->name, c->count);
                ok = true;
            }
            else if (c->comp && c->comp->IsA(UBETServerCheatComponent::StaticClass()))
            {
                ((UBETServerCheatComponent*)c->comp)->ServerSpawnItem(*c->name, c->count);
                ok = true;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { ok = false; }
        return ok;
    }

    // 房主侧验证：以 Pickup 数量变化判断物品是否真的刷出来（同 EUI）
    // [BET 卡顿优化] 去掉每对象 GetName() 字符串构造(56000次堆分配=卡顿主因)，
    //   只做 IsA 指针判断；预缓存所有名字含 Pickup 的 UClass 指针，避免重复 GetName。
    static int CountPickupsRaw()
    {
        static std::vector<UClass*> pickupClasses;
        static bool classesBuilt = false;
        if (!classesBuilt)
        {
            classesBuilt = true;
            UClass* pk = ABETPickup::StaticClass();
            int n0 = UObject::GObjects->Num();
            for (int i = 0; i < n0; ++i)
            {
                UObject* C = UObject::GObjects->GetByIndex(i);
                if (C && C->IsA(UClass::StaticClass()))
                {
                    UClass* uc = (UClass*)C;
                    if (uc->IsA(pk)) pickupClasses.push_back(uc);
                    else { std::string cn = uc->GetName(); if (cn.find("Pickup") != std::string::npos) pickupClasses.push_back(uc); }
                }
            }
        }
        int cnt = 0;
        int n = UObject::GObjects->Num();
        for (int i = 0; i < n; ++i)
        {
            UObject* O = UObject::GObjects->GetByIndex(i);
            if (!O) continue;
            UClass* oc = O->Class;
            if (!oc) continue;
            for (UClass* pc : pickupClasses) if (oc == pc || oc->IsA(pc)) { ++cnt; break; }
        }
        return cnt;
    }

    static int CountPickups()
    {
        int cnt = 0;
        __try { cnt = CountPickupsRaw(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { cnt = 0; }
        return cnt;
    }

    // ------------------------------------------------------------------------
    // 落地（简化版，无 trace）：spawn 前快照附近 pickup，50ms 后 diff 出新 pickup，
    // 直接 K2_SetActorLocation 到玩家脚前地面（玩家 Z-80）。
    // 只含 POD / 引用的 SEH 包装，避免 C2712。
    // ------------------------------------------------------------------------
    static void CollectNearbyActorsRaw(std::vector<void*>& out, double radius)
    {
        out.clear();
        UWorld* world = Instances::GetWorld();
        if (!world) return;
        APlayerController* pc = Instances::GetPlayerController();
        if (!pc) return;
        APawn* pawn = pc->Pawn;
        if (!pawn) return;
        FVector ploc = pawn->K2_GetActorLocation();

        int n = UObject::GObjects->Num();
        if (n > 400000) n = 400000;
        for (int i = 0; i < n && (int)out.size() < 3000; ++i)
        {
            UObject* O = UObject::GObjects->GetByIndex(i);
            if (!O || !O->Class) continue;
            if (!O->IsA(AActor::StaticClass())) continue;
            // [问题2修复] 对齐 EUI：收集附近所有 AActor，不再按类名含 "Pickup" 过滤。
            // "抱手上"物品是 ABETGrabbableObject 子类（如 BP_Cabbage_Grabbable_C），
            // 类名不含 Pickup，旧过滤会让它们完全进不了快照/差分 → 落地逻辑不执行。
            // 同时去掉每对象 std::string 构造，减少一次全量扫描的开销。
            if ((void*)O == (void*)pawn) continue;
            FVector l = ((AActor*)O)->K2_GetActorLocation();
            double dx = l.X - ploc.X;
            double dy = l.Y - ploc.Y;
            if (dx * dx + dy * dy > radius * radius) continue;
            out.push_back((void*)O);
        }
    }

    static void CollectNearbyActors(std::vector<void*>& out, double radius)
    {
        __try { CollectNearbyActorsRaw(out, radius); }
        __except (EXCEPTION_EXECUTE_HANDLER) { out.clear(); }
    }

    static int LandNewPickupsRaw(std::vector<void*>& snap)
    {
        int moved = 0, added = 0;
        UWorld* world = Instances::GetWorld();
        if (!world) return 0;
        APlayerController* pc = Instances::GetPlayerController();
        if (!pc) return 0;
        APawn* pawn = pc->Pawn;
        if (!pawn) return 0;

        FVector ploc = pawn->K2_GetActorLocation();

        std::vector<void*> now;
        CollectNearbyActors(now, 300.0);

        // 视角参考：优先用 PlayerCameraManager，否则用 Pawn 的 Forward
        FVector viewLoc = ploc;
        FVector fwd{ 1.0, 0.0, 0.0 };
        APlayerCameraManager* pcm = pc->PlayerCameraManager;
        if (pcm)
        {
            viewLoc = ((AActor*)pcm)->K2_GetActorLocation();
            fwd = ((AActor*)pcm)->GetActorForwardVector();
            if (fwd.X == 0.0 && fwd.Y == 0.0) fwd.X = 1.0;
        }
        else
        {
            fwd = pawn->GetActorForwardVector();
            if (fwd.X == 0.0 && fwd.Y == 0.0) fwd.X = 1.0;
        }

        for (size_t k = 0; k < now.size(); ++k)
        {
            void* p = now[k];
            bool oldOne = false;
            for (size_t j = 0; j < snap.size(); ++j)
                if (snap[j] == p) { oldOne = true; break; }
            if (oldOne) continue;
            ++added;

            AActor* a = (AActor*)p;
            // [问题2修复] EUI 同款有效性检查：50ms 内 Actor 可能已被背包拾取并销毁
            if (!AliveObj((UObject*)a)) continue;
            FVector loc = a->K2_GetActorLocation();

            // 脚前 110cm，Z 直接取玩家脚下地面（简化方案，不做 trace）
            FVector dest{};
            dest.X = viewLoc.X + fwd.X * 110.0;
            dest.Y = viewLoc.Y + fwd.Y * 110.0;
            dest.Z = ploc.Z - 80.0;

            std::string cn = a->Class ? a->Class->GetName() : std::string("?");
            char lg[192];
            _snprintf_s(lg, sizeof(lg), _TRUNCATE,
                "ItemSpawner: land cls=%s from=(%.0f,%.0f,%.0f) dest=(%.0f,%.0f,%.1f)",
                cn.c_str(), loc.X, loc.Y, loc.Z, dest.X, dest.Y, dest.Z);
            Log::Info(lg);

            a->K2_SetActorLocation(dest, false, nullptr, true);
            ++moved;
        }

        char lg2[160];
        _snprintf_s(lg2, sizeof(lg2), _TRUNCATE,
            "ItemSpawner: land snap=%d now=%d added=%d moved=%d",
            (int)snap.size(), (int)now.size(), added, moved);
        Log::Info(lg2);
        return moved;
    }

    static int LandNewPickups(std::vector<void*>& snap)
    {
        int r = 0;
        __try { r = LandNewPickupsRaw(snap); }
        __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; }
        return r;
    }

    void SpawnCurrent()
    {
        APlayerController* PC = Instances::GetPlayerController();
        if (!PC)
        {
            Log::Info(xorstr_("ItemSpawner: spawn FAILED - no PlayerController"));
            return;
        }

        const auto& db = GetItemDatabase();
        int idx = item->index;
        if (idx < 0 || idx >= (int)db.size())
        {
            Log::Info(xorstr_("ItemSpawner: spawn FAILED - invalid item index"));
            return;
        }
        int Count = (int)spawnCount->value;
        if (Count < 1) Count = 1;
        if (Count > 20) Count = 20;

        bool bHost = HasAuthoritySafe(PC);

        UObject* cm = (UObject*)PC->CheatManager;
        if (bHost && !cm)
        {
            EnableCheatsSafe(PC);
            cm = (UObject*)PC->CheatManager;
        }
        UObject* comp = nullptr;
        ASurvivorPlayerController* betPC = static_cast<ASurvivorPlayerController*>(PC);
        if (betPC && betPC->IsA(ASurvivorPlayerController::StaticClass()))
            comp = (UObject*)betPC->ServerCheatComponent;

        if (!bHost && !comp)
        {
            Log::Info(xorstr_("ItemSpawner: spawn FAILED - client has no ServerCheatComponent"));
            return;
        }

        // 核心：GObjects 解析真实类名；扫不到则 Fallback 用 GameplayTag 原文
        std::string tagUtf8 = Utils::WstringToUtf8(db[idx].tag);
        char clsName[128];
        bool resolved = ResolveItemClass(tagUtf8.c_str(), clsName, sizeof(clsName));
        const char* spawnName = resolved ? clsName : tagUtf8.c_str();

        char lg[320];
        _snprintf_s(lg, sizeof(lg), _TRUNCATE,
            "ItemSpawner: spawn tag=%s resolved=%d name=%s realm=%s count=%d",
            tagUtf8.c_str(), (int)resolved, spawnName, bHost ? "host" : "client", Count);
        Log::Info(lg);
        if (!resolved)
            Log::Info(xorstr_("ItemSpawner: class not found in GObjects, fallback to GameplayTag raw name"));

        // 落地：spawn 前记录附近 Actor 快照，50ms 后与扫描结果 diff 找新 pickup
        CollectNearbyActors(pendingSnap_, 300.0);
        int before = bHost ? CountPickups() : 0;   // [BET] 恢复成功判定（CountPickups已优化为无字符串分配）

        FString fs(ToWide(spawnName).c_str());
        SpawnCtx ctx = { cm, comp, bHost, &fs, Count };
        bool ok = DoSpawnSEH(&ctx);

        if (bHost && ok)
        {
            // 数量 > 1：原版逐个调用
            for (int k = 1; k < Count; ++k) DoSpawnSEH(&ctx);
            ok = (CountPickups() > before);
        }

        // [问题1修复] fallback 候选对齐 EUI 的 MakeCandidates：
        //   resolved 时先试 clsName_C，再试 BP_X_Definition / X / X_Definition。
        //   旧代码把原始 GameplayTag（Item.Pickup.X）当首选，服务端根本不认；
        //   且漏掉 X 和 X_Definition 两个候选，导致部分物品永远刷不出来。
        if (bHost && !ok)
        {
            char cand[4][160];
            int nc = 0;
            if (resolved) _snprintf_s(cand[nc++], 160, _TRUNCATE, "%s_C", clsName);
            char euiCand[3][128];
            int ne = MakeCandidates(tagUtf8.c_str(), euiCand);
            for (int e = 0; e < ne && nc < 4; ++e)
                _snprintf_s(cand[nc++], 160, _TRUNCATE, "%s", euiCand[e]);

            for (int i = 0; i < nc; ++i)
            {
                FString fs2(ToWide(cand[i]).c_str());
                SpawnCtx c2 = { cm, comp, bHost, &fs2, Count };
                DoSpawnSEH(&c2);
                if (CountPickups() > before)
                {
                    ok = true;
                    spawnName = cand[i];
                    _snprintf_s(lg, sizeof(lg), _TRUNCATE,
                        "ItemSpawner: fallback name hit: %s", spawnName);
                    Log::Info(lg);
                    break;
                }
            }
        }

        // [问题2修复] 对齐 EUI：房主只要实际发起过 spawn 就安排落地差分，
        // 不再依赖 ok（ok 依赖 CountPickups 增长）。
        // "抱手上"物品是 ABETGrabbableObject 子类，不增加 pickup 计数 →
        // 旧代码 ok=false → pendingAt_ 不设置 → 落地逻辑从不执行 → 物品被塞进背包。
        if (bHost)
        {
            pendingAt_ = GetTickCount64() + 50;
            Log::WriteDiagFile("DIAG: ItemSpawner pending land in 50ms");
        }

        if (ok || !bHost)
        {
            _snprintf_s(lg, sizeof(lg), _TRUNCATE,
                "ItemSpawner: spawn SUCCESS name=%s count=%d realm=%s",
                spawnName, Count, bHost ? "host" : "client(RPC sent)");
            Log::Info(lg);
        }
        else
        {
            _snprintf_s(lg, sizeof(lg), _TRUNCATE,
                "ItemSpawner: spawn FAILED - no new pickup after calling SpawnItem name=%s", spawnName);
            Log::Info(lg);
        }
    }
};
