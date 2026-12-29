// GTAV Enhanced cutscene pacing and minimap heading fixes. Story Mode only. GPL-3.0.
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <initializer_list>
#include "cutscene_clock.hpp"
#include "hook.hpp"
#include "minimap.hpp"

static char LogPath[MAX_PATH];
static void Log(const char* text) {
    FILE* f = fopen(LogPath, "a");
    if (!f) {
        char temp[MAX_PATH] = {};
        GetTempPathA(MAX_PATH, temp);
        strncat(temp, "GTAVEnhanced.CutsceneFix.log", MAX_PATH - strlen(temp) - 1);
        f = fopen(temp, "a");
    }
    if (f) { fprintf(f, "%s\n", text); fclose(f); }
}

// ms_abi: rcx = manager, xmm1 = audio
static float __attribute__((ms_abi)) Callback(uintptr_t manager, float audio) { return CutsceneClock::Update(manager, audio); }

// returns the only match of the pattern (-1 is a wildcard), or nullptr
static uint8_t* Find(const short* pattern, size_t len) {
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr));
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    uint8_t *end = base + nt->OptionalHeader.SizeOfImage, *found = nullptr;
    int count = 0;
    MEMORY_BASIC_INFORMATION mbi;
    uint8_t* run = nullptr;
    for (uint8_t* at = base; at < end && VirtualQuery(at, &mbi, sizeof(mbi)); ) {
        uint8_t* next = (uint8_t*)mbi.BaseAddress + mbi.RegionSize;
        bool readable = mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
        if (readable && !run) run = at;
        uint8_t* stop = readable ? (next < end ? next : end) : at;
        if (run && (!readable || next >= end)) {
            for (uint8_t* p = run; p + len <= stop; p++) {
                size_t i = 0;
                while (i < len && (pattern[i] < 0 || p[i] == pattern[i])) i++;
                if (i == len) { found = p; count++; }
            }
            run = nullptr;
        }
        at = next;
    }
    return count == 1 ? found : nullptr;
}

static uint8_t* AllocNear(uint8_t* target) {
    for (intptr_t d = 0x10000; d < 0x70000000; d += 0x10000)
        for (intptr_t s : {-d, d})
            if (void* m = VirtualAlloc(target + s - (reinterpret_cast<uintptr_t>(target) & 0xFFFF), 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))
                return static_cast<uint8_t*>(m);
    return nullptr;
}

// Writes all patches with the game's other threads paused, so none of them sees a half-changed set.
static bool Apply(const Minimap::Plan& plan) {
    DWORD old[SiteCount];
    for (int i = 0; i < plan.count; i++)
        if (!VirtualProtect(plan.patch[i].at, plan.patch[i].len, PAGE_EXECUTE_READWRITE, &old[i])) return false;
    static HANDLE threads[2048];
    int n = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 e = {}; e.dwSize = sizeof(e);
    for (BOOL ok = Thread32First(snapshot, &e); ok && n < 2048; ok = Thread32Next(snapshot, &e))
        if (e.th32OwnerProcessID == GetCurrentProcessId() && e.th32ThreadID != GetCurrentThreadId())
            if (HANDLE t = OpenThread(THREAD_SUSPEND_RESUME, FALSE, e.th32ThreadID)) threads[n++] = t;
    CloseHandle(snapshot);
    for (int i = 0; i < n; i++) SuspendThread(threads[i]);
    for (int i = 0; i < plan.count; i++) memcpy(plan.patch[i].at, plan.patch[i].bytes, plan.patch[i].len);
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    for (int i = 0; i < n; i++) { ResumeThread(threads[i]); CloseHandle(threads[i]); }
    for (int i = 0; i < plan.count; i++) VirtualProtect(plan.patch[i].at, plan.patch[i].len, old[i], &old[i]);
    return true;
}

// all of the minimap or none of it: a partly converted heading would draw wrongly
static void InstallMinimap() {
    uint8_t* found[SiteCount];
    bool all = true;
    for (int i = 0; i < SiteCount; i++) {
        const Sig& s = MinimapSigs[i];
        uint8_t* at = Find(s.bytes, s.len);
        if (!at) { char line[96]; snprintf(line, sizeof(line), "Minimap: code '%s' not found.", s.name); Log(line); all = false; }
        else found[i] = at + s.offset;
    }
    if (!all) { Log("Minimap fix not installed."); return; }
    uint8_t* cave = AllocNear(found[Chosen]);
    static Minimap::Plan plan;
    if (cave && Minimap::Prepare(found, cave, plan) && Apply(plan)) Log("Minimap fix installed.");
    else Log("Minimap fix not installed.");
}

static DWORD WINAPI Install(LPVOID) {
    static const short Compare[] = {0x89,0xC0,0x0F,0x57,0xF6,0xF3,0x48,0x0F,0x2A,0xF0,0xF3,0x0F,0x5E,0x35,-1,-1,-1,-1,
        0xF3,0x0F,0x10,0x86,0xF4,0x0B,0x00,0x00,0x0F,0x2E,0xC6,0x0F,0x93,0xC0,0x83,0xBE,0x30,0x0C,0x00,0x00,0x09};
    static const short Step[] = {0xF3,0x0F,0x10,0x05,-1,-1,-1,-1,0xF3,0x0F,0x58,0x86,0xF4,0x0B,0x00,0x00,0xF3,0x0F,0x11,0x86,0xF4,0x0B,0x00,0x00,
        0xF3,0x0F,0x10,0x8E,-1,-1,-1,-1,0xF3,0x0F,0x5F,0x8E};
    // the game unpacks its code after start, so keep looking for up to five minutes
    uint8_t *compare = nullptr, *step = nullptr;
    Log("Plugin loaded. Looking for the game code...");
    for (int i = 0; i < 300 && !(compare && step); i++) {
        Sleep(1000);
        compare = Find(Compare, sizeof(Compare)/sizeof(short));
        step = Find(Step, sizeof(Step)/sizeof(short));
        if (i == 14 && !(compare && step)) Log(!compare ? "Still looking: compare code not found." : "Still looking: frame step code not found.");
    }
    if (!compare || !step) { Log("Game code not found (different game version?). Nothing changed."); return 0; }

    CutsceneClock::pTimeStep = reinterpret_cast<float*>(step + 8 + *reinterpret_cast<int32_t*>(step + 4));
    uint8_t* target = compare + 18;
    uint8_t* stub = AllocNear(target);
    if (!stub) { Log("No memory near the game code. Nothing changed."); return 0; }
    BuildStub(stub, reinterpret_cast<void*>(&Callback), target + 8);

    uint8_t patch[8] = {0xE9,0,0,0,0,0x90,0x90,0x90};
    int32_t rel = int32_t(stub - (target + 5));
    memcpy(patch + 1, &rel, 4);
    DWORD old;
    if (!VirtualProtect(target, 8, PAGE_EXECUTE_READWRITE, &old)) { Log("Could not patch. Nothing changed."); return 0; }
    memcpy(target, patch, 8);
    VirtualProtect(target, 8, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, 8);
    Log("Cutscene clock installed.");
    InstallMinimap();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        GetModuleFileNameA(module, LogPath, MAX_PATH);
        if (char* dot = strrchr(LogPath, '.')) strcpy(dot, ".log");
        DeleteFileA(LogPath);
        if (HANDLE t = CreateThread(nullptr, 0, Install, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
