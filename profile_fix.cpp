#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincrypt.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <atomic>
#include "MinHook.h"

namespace profilefix {
constexpr size_t kRetailLimit = 0x3fff;
constexpr size_t kMaxConfig = 1024 * 1024;
constexpr char kEngineHash[] = "58EB1A1B44B30275BDD21368DE264D856BC310D37D93A0F76F111F0026913487";
enum class PluginString : int { Name, LogName, Dependency };
enum class PluginField : int { Context, Color };
struct PluginData { HMODULE handle; uint64_t size; };
struct CSquirrelVM;
class Id { public: virtual const char* GetString(PluginString) = 0; virtual int64_t GetField(PluginField) = 0; };
class Callbacks { public:
    virtual void Init(HMODULE, const PluginData*, bool) = 0;
    virtual void Finalize() = 0;
    virtual bool Unload() = 0;
    virtual void OnSqvmCreated(CSquirrelVM*) = 0;
    virtual void OnSqvmDestroying(CSquirrelVM*) = 0;
    virtual void OnLibraryLoaded(HMODULE, const char*) = 0;
    virtual void RunFrame() = 0;
};
class Sys { public: virtual void Log(int64_t, int, char*) = 0; virtual void Unload(int64_t) = 0; virtual void Reload(int64_t) = 0; };
using ReadConfig = void (*)(int);
using ConfigPath = bool (*)(char*, size_t, int);
using ApplyConfig = void (*)(const char*, bool);
ReadConfig original = nullptr;
ConfigPath configPath = nullptr;
ApplyConfig applyConfig = nullptr;
void* hookTarget = nullptr;
Sys* sys = nullptr;
std::atomic<bool> attempted{false};
HANDLE processClaim = nullptr;

bool ClaimProcess() {
    wchar_t name[96]{};
    swprintf_s(name, L"Local\\Gaban.ProfileConfigFix.v1.%lu", GetCurrentProcessId());
    HANDLE claim = CreateMutexW(nullptr, FALSE, name);
    const DWORD error = GetLastError();
    if (!claim) return false;
    if (error == ERROR_ALREADY_EXISTS) { CloseHandle(claim); return false; }
    // The retained handle makes this claim atomic across DLL copies, package
    // paths and initialization threads. It is scoped to this game process.
    processClaim = claim;
    return true;
}

void ReleaseClaim() {
    if (processClaim) { CloseHandle(processClaim); processClaim = nullptr; }
}

void Log(const char* message) {
    if (sys) sys->Log(0, 0, const_cast<char*>(message));
    OutputDebugStringA(message);
}

bool HashMatches(HMODULE module) {
    wchar_t path[32768]{};
    if (!GetModuleFileNameW(module, path, 32768)) return false;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    bool result = false;
    if (CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
        CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        BYTE buffer[65536]{};
        DWORD count = 0;
        bool good = true;
        for (;;) {
            if (!ReadFile(file, buffer, sizeof(buffer), &count, nullptr)) { good = false; break; }
            if (!count) break;
            if (!CryptHashData(hash, buffer, count, 0)) { good = false; break; }
        }
        BYTE digest[32]{};
        DWORD length = sizeof(digest);
        if (good && CryptGetHashParam(hash, HP_HASHVAL, digest, &length, 0)) {
            char hex[65]{};
            for (size_t i = 0; i < sizeof(digest); ++i) sprintf_s(hex + i * 2, 3, "%02X", digest[i]);
            result = !strcmp(hex, kEngineHash);
        }
    }
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(file);
    return result;
}

bool ExtendedSize(int kind, size_t size) {
    return (kind == 0 || kind == 1) && size >= kRetailLimit && size <= kMaxConfig;
}

bool ReadLargeConfig(int kind, const char* path, std::string& text) {
    // Use the engine's own resolved local/profile path. This never searches
    // mod folders, rewrites user data, or changes the retail stack buffer.
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool good = GetFileSizeEx(file, &size) && size.QuadPart >= 0 &&
        ExtendedSize(kind, static_cast<size_t>(size.QuadPart));
    if (good) {
        text.resize(static_cast<size_t>(size.QuadPart));
        DWORD count = 0;
        good = ReadFile(file, text.data(), static_cast<DWORD>(text.size()), &count, nullptr) && count == text.size();
    }
    CloseHandle(file);
    return good && text.find('\0') == std::string::npos;
}

void ReadConfigHook(int kind) {
    if (kind == 0 || kind == 1) {
        char path[1024]{};
        std::string text;
        if (configPath(path, sizeof(path), kind) && ReadLargeConfig(kind, path, text)) {
            // This is the same immediate configuration parser and bool argument
            // called by retail at engine+0x154522; only storage size differs.
            applyConfig(text.c_str(), true);
            char message[160]{};
            sprintf_s(message, "[PROFILE_FIX] Restored %s (%zu bytes; retail skips files >=16383 bytes)",
                kind == 1 ? "profile.cfg" : "settings.cfg", text.size());
            Log(message);
            return;
        }
    }
    original(kind);
}

void Install(HMODULE engine) {
    if (attempted.exchange(true)) return;
    if (!ClaimProcess()) { Log("[PROFILE_FIX] Another bundled copy already owns the config fix; this copy is idle"); return; }
    if (!HashMatches(engine)) { ReleaseClaim(); Log("[PROFILE_FIX] Unsupported engine hash; no hook installed"); return; }
    auto* base = reinterpret_cast<unsigned char*>(engine);
    const unsigned char entry[] = {0xb8, 0x38, 0x44, 0x00, 0x00, 0xe8};
    const unsigned char limit[] = {0x48, 0x3d, 0xff, 0x3f, 0x00, 0x00};
    if (memcmp(base + 0x154430, entry, sizeof(entry)) || memcmp(base + 0x15449e, limit, sizeof(limit))) {
        ReleaseClaim(); Log("[PROFILE_FIX] Config reader signature mismatch; no hook installed"); return;
    }
    MH_STATUS result = MH_Initialize();
    if (result != MH_OK && result != MH_ERROR_ALREADY_INITIALIZED) { ReleaseClaim(); Log("[PROFILE_FIX] Hook initialization failed"); return; }
    configPath = reinterpret_cast<ConfigPath>(base + 0x152520);
    applyConfig = reinterpret_cast<ApplyConfig>(base + 0x121080);
    hookTarget = base + 0x154430;
    if (MH_CreateHook(hookTarget, reinterpret_cast<void*>(&ReadConfigHook), reinterpret_cast<void**>(&original)) != MH_OK) {
        hookTarget = nullptr; ReleaseClaim(); Log("[PROFILE_FIX] Config hook creation failed"); return;
    }
    if (MH_EnableHook(hookTarget) != MH_OK) {
        MH_RemoveHook(hookTarget); hookTarget = nullptr; ReleaseClaim(); Log("[PROFILE_FIX] Config hook activation failed"); return;
    }
    Log("[PROFILE_FIX] Config reader installed; large local profiles use retail parser with bounded heap storage");
}

class PluginId final : public Id {
    const char* GetString(PluginString p) override {
        switch (p) {
        case PluginString::Name: return "Large Profile Config Fix";
        case PluginString::LogName: return "PROFILE_FIX";
        case PluginString::Dependency: return "ProfileConfigFix";
        }
        return "";
    }
    int64_t GetField(PluginField p) override { return p == PluginField::Context ? 2 : 0; }
};
class PluginCallbacks final : public Callbacks {
    void Init(HMODULE northstar, const PluginData*, bool) override {
        using Factory = void* (*)(const char*, int*);
        auto factory = reinterpret_cast<Factory>(GetProcAddress(northstar, "CreateInterface"));
        if (factory) sys = static_cast<Sys*>(factory("NSSys001", nullptr));
        if (HMODULE engine = GetModuleHandleW(L"engine.dll")) Install(engine);
    }
    void Finalize() override {}
    // Keep the hook installed until process shutdown; live unload during config
    // parsing is unsupported. A normal restart safely disables this package.
    bool Unload() override { return false; }
    void OnSqvmCreated(CSquirrelVM*) override {}
    void OnSqvmDestroying(CSquirrelVM*) override {}
    void OnLibraryLoaded(HMODULE module, const char* name) override {
        if (name && !_stricmp(name, "engine.dll")) Install(module);
    }
    void RunFrame() override {}
};
PluginId id;
PluginCallbacks callbacks;
}

extern "C" __declspec(dllexport) void* CreateInterface(const char* name, int*) {
    if (!name) return nullptr;
    if (!strcmp(name, "PluginId001")) return &profilefix::id;
    if (!strcmp(name, "PluginCallbacks001")) return &profilefix::callbacks;
    return nullptr;
}

extern "C" __declspec(dllexport) int ProfileFixSelfTest(const char* largePath, const char* smallPath, const char* nulPath) {
    using namespace profilefix;
    int failed = 0;
    for (int kind : {0, 1}) {
        failed += ExtendedSize(kind, kRetailLimit - 1);
        failed += !ExtendedSize(kind, kRetailLimit);
        failed += !ExtendedSize(kind, kMaxConfig);
        failed += ExtendedSize(kind, kMaxConfig + 1);
    }
    failed += ExtendedSize(-1, kRetailLimit);
    failed += ExtendedSize(2, kRetailLimit);
    std::string text;
    failed += !ReadLargeConfig(1, largePath, text);
    failed += text.size() != 18190;
    failed += ReadLargeConfig(0, smallPath, text);
    failed += ReadLargeConfig(1, nulPath, text);
    failed += ReadLargeConfig(1, "__missing_profile_fixture__.cfg", text);
    return failed;
}

#ifdef PROFILE_FIX_TEST
// Test-only exports let isolated DLL copies exercise the real OS claim without
// loading Titanfall, patching engine code or touching the player's profile.
extern "C" __declspec(dllexport) int ProfileFixTestClaim() { return profilefix::ClaimProcess() ? 1 : 0; }
extern "C" __declspec(dllexport) void ProfileFixTestRelease() { profilefix::ReleaseClaim(); }
extern "C" __declspec(dllexport) void ProfileFixTestRejectEngine() { profilefix::Install(GetModuleHandleW(nullptr)); }
#endif
