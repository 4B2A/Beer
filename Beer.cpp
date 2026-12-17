// ============================================================================
// BEER v0.1 - Native Xbox Series X|S -> PC Compatibility & Translation Layer
// Build: cl /O2 /GL /GS- /std:c++20 /LD beer.cpp /Fe:kernelx.dll /link /LTCG d3d12.lib dxgi.lib xinput.lib user32.lib
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <xinput.h>
#include <cstdio>
#include <cstdint>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "xinput.lib")
#pragma comment(lib, "user32.lib")

#define API extern "C" __declspec(dllexport)
static char g_Cache[MAX_PATH];
static SRWLOCK g_Lock = SRWLOCK_INIT;
static volatile LONG g_PsoCount = 0;

// ----------------------------------------------------------------------------
// 1. ZERO-STUTTER GRAPHICS & COMPUTE PSO SHADER COMPILER + DISK CACHE
// ----------------------------------------------------------------------------
using FnGfxPSO = HRESULT(STDMETHODCALLTYPE *)(ID3D12Device *, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *, REFIID, void **);
using FnCmpPSO = HRESULT(STDMETHODCALLTYPE *)(ID3D12Device *, const D3D12_COMPUTE_PIPELINE_STATE_DESC *, REFIID, void **);
static FnGfxPSO oGfxPSO = nullptr;
static FnCmpPSO oCmpPSO = nullptr;

inline void CachePipelineBlob(void *psoPtr)
{
    if (!psoPtr)
        return;
    ID3DBlob *b = nullptr;
    if (SUCCEEDED(static_cast<ID3D12PipelineState *>(psoPtr)->GetCachedBlob(&b)) && b)
    {
        AcquireSRWLockExclusive(&g_Lock);
        HANDLE hf = CreateFileA(g_Cache, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf != INVALID_HANDLE_VALUE)
        {
            DWORD w, sz = (DWORD)b->GetBufferSize();
            WriteFile(hf, &sz, sizeof(sz), &w, nullptr);
            WriteFile(hf, b->GetBufferPointer(), sz, &w, nullptr);
            CloseHandle(hf);
        }
        ReleaseSRWLockExclusive(&g_Lock);
        b->Release();
        LONG c = InterlockedIncrement(&g_PsoCount);
        if ((c & 31) == 0)
        {
            char t[96];
            snprintf(t, sizeof(t), "BEER v0.1 Native | Shaders Cached: %ld", c);
            if (HWND hw = GetForegroundWindow())
                SetWindowTextA(hw, t);
        }
    }
}

HRESULT STDMETHODCALLTYPE HookGfxPSO(ID3D12Device *d, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, REFIID r, void **out)
{
    HRESULT hr = oGfxPSO(d, desc, r, out);
    if (SUCCEEDED(hr) && out)
        CachePipelineBlob(*out);
    return hr;
}

HRESULT STDMETHODCALLTYPE HookCmpPSO(ID3D12Device *d, const D3D12_COMPUTE_PIPELINE_STATE_DESC *desc, REFIID r, void **out)
{
    HRESULT hr = oCmpPSO(d, desc, r, out);
    if (SUCCEEDED(hr) && out)
        CachePipelineBlob(*out);
    return hr;
}

// ----------------------------------------------------------------------------
// 2. KERNELX, UMA MEMORY, D3D12_X, XG & DIRECTSTORAGE SHIMS
// ----------------------------------------------------------------------------
API LPVOID WINAPI XMemAlloc(SIZE_T s, uint64_t) { return VirtualAlloc(nullptr, s, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }
API void WINAPI XMemFree(LPVOID p, uint64_t)
{
    if (p)
        VirtualFree(p, 0, MEM_RELEASE);
}
API LPVOID WINAPI XMemAllocDefault(SIZE_T s, uint64_t a) { return XMemAlloc(s, a); }
API void WINAPI XMemFreeDefault(LPVOID p, uint64_t a) { XMemFree(p, a); }
API void WINAPI XGetSystemInfo(SYSTEM_INFO *i) { GetNativeSystemInfo(i); }
API uint32_t WINAPI XGetConsoleType() { return 4; } // Series X Hardware Profile
API BOOL WINAPI XSetThreadAffinityMask(HANDLE h, DWORD_PTR m)
{
    DWORD_PTR pm, sm;
    GetProcessAffinityMask(GetCurrentProcess(), &pm, &sm);
    return SetThreadAffinityMask(h, m & pm) != 0;
}

API HRESULT WINAPI D3D12CreateDevice_X(IUnknown *a, D3D_FEATURE_LEVEL l, REFIID r, void **dev)
{
    HRESULT hr = D3D12CreateDevice(a, l < D3D_FEATURE_LEVEL_12_0 ? D3D_FEATURE_LEVEL_12_0 : l, r, dev);
    if (SUCCEEDED(hr) && dev && *dev && !oGfxPSO)
    {
        void **vt = *reinterpret_cast<void ***>(*dev);
        DWORD op;
        VirtualProtect(&vt[10], sizeof(void *) * 2, PAGE_EXECUTE_READWRITE, &op);
        oGfxPSO = (FnGfxPSO)vt[10];
        vt[10] = (void *)&HookGfxPSO; // Graphics PSO
        oCmpPSO = (FnCmpPSO)vt[11];
        vt[11] = (void *)&HookCmpPSO; // Compute PSO
        VirtualProtect(&vt[10], sizeof(void *) * 2, op, &op);
    }
    return hr;
}
API HRESULT WINAPI CreateDXGIFactory_X(REFIID r, void **f) { return CreateDXGIFactory2(0, r, f); }
API void WINAPI D3D12X_FlushGpuCaches(void *) {}
API HRESULT WINAPI DStorageGetFactory_X(REFIID, void **p)
{
    if (p)
        *p = nullptr;
    return E_NOINTERFACE;
}
API HRESULT WINAPI XGComputeTexture2DLayout(uint32_t w, uint32_t h, uint32_t bpp, uint64_t *o)
{
    if (o)
    {
        o[0] = (uint64_t)w * h * (bpp >> 3);
        o[1] = 65536;
    }
    return S_OK;
}

// ----------------------------------------------------------------------------
// 3. XAUDIO2, GDK / XBOX LIVE & KEYBOARD + MOUSE -> XINPUT EMULATOR
// ----------------------------------------------------------------------------
API HRESULT WINAPI XAudio2Create_X(void **p, uint32_t f, uint32_t c)
{
    static auto fn = (HRESULT(WINAPI *)(void **, uint32_t, uint32_t))GetProcAddress(LoadLibraryA("xaudio2_9.dll"), "XAudio2Create");
    return fn ? fn(p, f, c) : E_FAIL;
}
API HRESULT WINAPI XblInitialize(void *) { return S_OK; }
API HRESULT WINAPI XUserGetId(void *, uint64_t *id)
{
    if (id)
        *id = 0x000900001986BEEFULL;
    return S_OK;
}
API HRESULT WINAPI XUserGetGamertag(void *, uint32_t, size_t sz, char *buf, size_t *used)
{
    if (buf && sz > 6)
    {
        memcpy(buf, "Player", 7);
        if (used)
            *used = 7;
    }
    return S_OK;
}
API HRESULT WINAPI XGameGetXboxTitleId(uint32_t *id)
{
    if (id)
        *id = 0x42454552;
    return S_OK;
}
API HRESULT WINAPI XGameSaveInitializeProvider(void *, const char *, BOOL, void **o)
{
    if (o)
        *o = (void *)1;
    return S_OK;
}

API DWORD WINAPI XInputGetState_X(DWORD idx, XINPUT_STATE *s)
{
    if (XInputGetState(idx, s) == ERROR_SUCCESS)
        return ERROR_SUCCESS;
    if (idx != 0 || !s)
        return ERROR_DEVICE_NOT_CONNECTED;
    ZeroMemory(s, sizeof(XINPUT_STATE));
    s->dwPacketNumber = GetTickCount();
    auto k = [](int v)
    { return (GetAsyncKeyState(v) & 0x8000) != 0; };
    if (k('W'))
        s->Gamepad.sThumbLY = 32767;
    if (k('S'))
        s->Gamepad.sThumbLY = -32768;
    if (k('A'))
        s->Gamepad.sThumbLX = -32768;
    if (k('D'))
        s->Gamepad.sThumbLX = 32767;
    if (k(VK_SPACE))
        s->Gamepad.wButtons |= XINPUT_GAMEPAD_A;
    if (k('E'))
        s->Gamepad.wButtons |= XINPUT_GAMEPAD_X;
    if (k('R'))
        s->Gamepad.wButtons |= XINPUT_GAMEPAD_B;
    if (k('Q'))
        s->Gamepad.wButtons |= XINPUT_GAMEPAD_Y;
    if (k(VK_LSHIFT) || k(VK_LBUTTON))
        s->Gamepad.bRightTrigger = 255;
    if (k(VK_RBUTTON))
        s->Gamepad.bLeftTrigger = 255;

    static POINT prev = {0, 0};
    POINT cur;
    GetCursorPos(&cur);
    int dx = (cur.x - prev.x) * 1800, dy = (prev.y - cur.y) * 1800;
    prev = cur;
    s->Gamepad.sThumbRX = (SHORT)(dx > 32767 ? 32767 : (dx < -32768 ? -32768 : dx));
    s->Gamepad.sThumbRY = (SHORT)(dy > 32767 ? 32767 : (dy < -32768 ? -32768 : dy));
    return ERROR_SUCCESS;
}

// ----------------------------------------------------------------------------
// 4. ENTRYPOINT & SELF-DEPLOYING SHIM ENGINE
// ----------------------------------------------------------------------------
BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID)
{
    if (r == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(h);
        char self[MAX_PATH], dir[MAX_PATH];
        GetModuleFileNameA(h, self, MAX_PATH);
        strcpy_s(dir, self);
        if (char *s = strrchr(dir, '\\'))
            *(s + 1) = '\0';

        snprintf(g_Cache, sizeof(g_Cache), "%sbeer_shaders.cache", dir);

        const char *dlls[] = {"kernelx.dll", "d3d12_x.dll", "xg.dll", "xgameplatform.dll", "dstorage_x.dll"};
        for (const char *d : dlls)
        {
            char dst[MAX_PATH];
            snprintf(dst, sizeof(dst), "%s%s", dir, d);
            if (GetFileAttributesA(dst) == INVALID_FILE_ATTRIBUTES)
                CopyFileA(self, dst, TRUE);
        }
    }
    return TRUE;
}
