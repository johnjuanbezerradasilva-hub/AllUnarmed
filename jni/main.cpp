#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdint.h>

MYMOD(net.johnjuan.allunarmed, AllUnarmed, 1.0, JohnJuan)

struct CPool { uint8_t* objects; uint8_t* flags; int size; int firstFree; };

static void* g_lib = nullptr;
static CPool** pPedPool = nullptr;
static uint32_t* pTimeMs = nullptr;

static void* (*FindPlayerPed)(int) = nullptr;
static bool  (*IsAlive)(void*) = nullptr;
static void  (*ClearWeapons)(void*) = nullptr;
static void  (*SetCurrentWeapon)(void*, int) = nullptr;

static uint32_t g_lastSweepMs = 0;

static bool HasAnyWeapon(void* ped) {
    uint8_t* weapons = (uint8_t*)ped + 0x5A4;
    for(int s = 1; s < 13; ++s) {
        if(*(int*)(weapons + s * 0x1C) != 0) return true;
    }
    return false;
}

DECL_HOOK(int, GiveWeaponHook, void* ped, int weaponType, uint32_t ammo, bool unused) {
    void* player = FindPlayerPed ? FindPlayerPed(0) : nullptr;
    if(ped && ped != player && weaponType != 0) return 0;
    return GiveWeaponHook(ped, weaponType, ammo, unused);
}

DECL_HOOKv(GiveFightWepHook, void* ped) {
    void* player = FindPlayerPed ? FindPlayerPed(0) : nullptr;
    if(ped && ped != player) return;
    GiveFightWepHook(ped);
}

DECL_HOOKv(GiveGangWepHook, void* ped) {
    void* player = FindPlayerPed ? FindPlayerPed(0) : nullptr;
    if(ped && ped != player) return;
    GiveGangWepHook(ped);
}

DECL_HOOKv(PlayerControlHook, void* player) {
    PlayerControlHook(player);
    if(!pPedPool || !*pPedPool || !pTimeMs || !ClearWeapons) return;

    uint32_t now = *pTimeMs;
    if(now - g_lastSweepMs < 400) return;
    g_lastSweepMs = now;

    CPool* pool = *pPedPool;
    for(int i = 0; i < pool->size; ++i) {
        if(pool->flags[i] & 0x80) continue;
        void* ped = pool->objects + i * 0x7CC;
        if(ped == player || !IsAlive(ped)) continue;
        if(HasAnyWeapon(ped)) {
            ClearWeapons(ped);
            if(SetCurrentWeapon) SetCurrentWeapon(ped, 0);
        }
    }
}

#define SYM(var, name) *(uintptr_t*)(&var) = aml->GetSym(g_lib, name)

extern "C" void OnModLoad() {
    g_lib = aml->GetLibHandle("libGTASA.so");
    if(!g_lib) return;

    SYM(pPedPool, "_ZN6CPools11ms_pPedPoolE");
    SYM(pTimeMs, "_ZN6CTimer22m_snTimeInMillisecondsE");
    SYM(FindPlayerPed, "_Z13FindPlayerPedi");
    SYM(IsAlive, "_ZNK4CPed7IsAliveEv");
    SYM(ClearWeapons, "_ZN4CPed12ClearWeaponsEv");
    SYM(SetCurrentWeapon, "_ZN4CPed16SetCurrentWeaponEi");

    HOOKSYM(GiveWeaponHook, g_lib, "_ZN4CPed10GiveWeaponE11eWeaponTypejb");
    HOOKSYM(GiveFightWepHook, g_lib, "_ZN4CPed24GiveWeaponAtStartOfFightEv");
    HOOKSYM(GiveGangWepHook, g_lib, "_ZN4CPed25GiveWeaponWhenJoiningGangEv");
    HOOKSYM(PlayerControlHook, g_lib, "_ZN10CPlayerPed14ProcessControlEv");
}
