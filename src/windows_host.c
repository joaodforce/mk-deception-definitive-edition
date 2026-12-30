/* What only Windows needs. */
#ifdef _WIN32
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <d3dcompiler.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "windows_host.h"

/* Direct3D 12 takes shaders that are compiled already, and every Windows since 8.1 has the compiler. */
void* windows_compile(const char* text, size_t size, const char* name, const char* model, size_t* made) {
    HMODULE library = LoadLibraryA("d3dcompiler_47.dll");
    pD3DCompile compile = library ? (pD3DCompile)(void*)GetProcAddress(library, "D3DCompile") : 0;
    ID3DBlob *code = 0, *said = 0;
    void* out = 0;
    if (compile == 0) { fprintf(stderr, "d3dcompiler_47.dll is missing\n"); return 0; }
    if (FAILED(compile(text, size, name, 0, 0, "main", model, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &said))) fprintf(stderr, "%s: %s\n", name, said ? (char*)ID3D10Blob_GetBufferPointer(said) : "not compiled");
    else {
        *made = ID3D10Blob_GetBufferSize(code); out = malloc(*made);
        if (out) memcpy(out, ID3D10Blob_GetBufferPointer(code), *made);
    }
    if (code) ID3D10Blob_Release(code);
    if (said) ID3D10Blob_Release(said);
    return out;
}

void* windows_section(const char* name, size_t* size) {
    char* base = (char*)GetModuleHandleA(0);
    const IMAGE_NT_HEADERS* h = (const IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(h);
    for (int i = 0; i < h->FileHeader.NumberOfSections; i++) if (!strncmp((const char*)s[i].Name, name, 8)) { *size = s[i].Misc.VirtualSize & ~(size_t)7; return base + s[i].VirtualAddress; }
    *size = 0; return 0;
}

int windows_written(void* from, size_t size, void** pages, size_t* count) {
    ULONG_PTR n = *count; DWORD grain;
    if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, from, size, pages, &n, &grain) || grain != 4096) return 0;
    *count = n; return 1;
}

/* Says where the program stopped: addresses for addr2line, the last calls first. */
extern void renderer_stopped(void);      /* renderer.c */
static LONG WINAPI stopped(EXCEPTION_POINTERS* e) {
    const CONTEXT* c = e->ContextRecord;
    const DWORD64 *at = (const DWORD64*)c->Rsp, *end = (const DWORD64*)((NT_TIB*)NtCurrentTeb())->StackBase;
    fprintf(stderr, "stopped by %08lx at %llx (address %llx), called from", e->ExceptionRecord->ExceptionCode, c->Rip, e->ExceptionRecord->NumberParameters > 1 ? (unsigned long long)e->ExceptionRecord->ExceptionInformation[1] : 0ull);
    size_t length;
    const DWORD64 code = (DWORD64)windows_section(".text", &length);
    for (int n = 0; at < end && n < 24; at++) if (*at > code && *at < code + length) { fprintf(stderr, " %llx", *at); n++; }
    fprintf(stderr, ", loaded at %llx\n", (unsigned long long)GetModuleHandleA(0)); fflush(stderr);
    fflush(stdout);      /* what waits there would be lost, as the arenas' names */
    static int once; if (!once++) renderer_stopped();
    return EXCEPTION_EXECUTE_HANDLER;
}
/* The same for a fault in one of the game's processes, which have stacks of their own (proc.c). */
EXCEPTION_DISPOSITION windows_process_stopped(EXCEPTION_RECORD* record, void* frame, CONTEXT* context, void* dispatcher) {
    if (record->ExceptionFlags & (EXCEPTION_UNWINDING | EXCEPTION_EXIT_UNWIND)) return ExceptionContinueSearch;
    EXCEPTION_POINTERS e = {record, context}; stopped(&e);
    TerminateProcess(GetCurrentProcess(), record->ExceptionCode); return ExceptionContinueSearch;
}
static int logs;
const char* windows_log(void) { return logs ? "log.txt" : 0; }
__attribute__((constructor)) static void watch(void) {
    SetUnhandledExceptionFilter(stopped);
    /* there is no console window; started from one, the messages go there, and otherwise to a file next to the game */
    if (_fileno(stderr) < 0 || GetStdHandle(STD_ERROR_HANDLE) == 0) {
        const char* to = AttachConsole(ATTACH_PARENT_PROCESS) ? "CONOUT$" : "log.txt";
        logs = *to == 'l';
        if (logs) MoveFileExA("log.txt", "log-before.txt", MOVEFILE_REPLACE_EXISTING);      /* whoever starts the game again after a crash still has that one's */
        freopen(to, "w", stderr); freopen(to, "a", stdout); setvbuf(stderr, 0, _IONBF, 0);
    }
}

void windows_say(void) {
    typedef LONG (WINAPI *Tell)(OSVERSIONINFOW*); typedef HRESULT (WINAPI *Make)(REFIID, void**);
    HMODULE nt = GetModuleHandleA("ntdll.dll"), dxgi = LoadLibraryA("dxgi.dll");
    Tell tell = nt ? (Tell)(void*)GetProcAddress(nt, "RtlGetVersion") : 0; Make make = dxgi ? (Make)(void*)GetProcAddress(dxgi, "CreateDXGIFactory1") : 0;
    OSVERSIONINFOW v = {sizeof v}; IDXGIFactory1* all; IDXGIAdapter1* one;
    if (tell && tell(&v) == 0) fprintf(stderr, "Windows %lu.%lu.%lu\n", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
    if (make == 0 || FAILED(make(&IID_IDXGIFactory1, (void**)&all))) return;
    for (UINT i = 0; IDXGIFactory1_EnumAdapters1(all, i, &one) == S_OK; i++) {
        DXGI_ADAPTER_DESC1 d;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(one, &d))) { char name[400] = ""; WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, name, sizeof name, 0, 0); fprintf(stderr, "card %u: %s, %llu MB of its own\n", i, name, (unsigned long long)d.DedicatedVideoMemory >> 20); }
        IDXGIAdapter1_Release(one);
    }
    IDXGIFactory1_Release(all);
}
/* These cards work on 64 numbers at a time, and AMD's later ones also on 32, which is what Windows is asked here: a list of their names would
   never be complete, as many laptops have one inside the processor. The card is found as SDL does it. When Windows cannot tell, it counts as one. */
int windows_old_amd(void) {
    typedef HRESULT (WINAPI *Make)(REFIID, void**);
    HMODULE dxgi = LoadLibraryA("dxgi.dll"), library = LoadLibraryA("d3d12.dll"); IDXGIFactory1* all; IDXGIFactory6* sorted; IDXGIAdapter1* one = 0; ID3D12Device* device; int old = 0;
    Make make = dxgi ? (Make)(void*)GetProcAddress(dxgi, "CreateDXGIFactory1") : 0;
    PFN_D3D12_CREATE_DEVICE open = library ? (PFN_D3D12_CREATE_DEVICE)(void*)GetProcAddress(library, "D3D12CreateDevice") : 0;
    if (make == 0 || open == 0 || FAILED(make(&IID_IDXGIFactory1, (void**)&all))) return 0;
    if (SUCCEEDED(IDXGIFactory1_QueryInterface(all, &IID_IDXGIFactory6, (void**)&sorted))) {
        if (FAILED(IDXGIFactory6_EnumAdapterByGpuPreference(sorted, 0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, &IID_IDXGIAdapter1, (void**)&one))) one = 0;
        IDXGIFactory6_Release(sorted);
    } else if (FAILED(IDXGIFactory1_EnumAdapters1(all, 0, &one))) one = 0;
    DXGI_ADAPTER_DESC1 d;
    if (one && SUCCEEDED(IDXGIAdapter1_GetDesc1(one, &d)) && (d.VendorId == 0x1002 || d.VendorId == 0x1022)) {
        D3D12_FEATURE_DATA_D3D12_OPTIONS1 can = {0}; old = 1;
        if (SUCCEEDED(open((IUnknown*)one, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void**)&device))) {
            if (SUCCEEDED(ID3D12Device_CheckFeatureSupport(device, D3D12_FEATURE_D3D12_OPTIONS1, &can, sizeof can)) && can.WaveLaneCountMin && can.WaveLaneCountMin < 64) old = 0;
            ID3D12Device_Release(device);
        }
        fprintf(stderr, "AMD card %04x, %u at a time\n", d.DeviceId, can.WaveLaneCountMin);
    }
    if (one) IDXGIAdapter1_Release(one);
    IDXGIFactory1_Release(all);
    return old;
}
void windows_lose_card(void) {
    HMODULE library = LoadLibraryA("d3d12.dll");
    PFN_D3D12_CREATE_DEVICE make = library ? (PFN_D3D12_CREATE_DEVICE)(void*)GetProcAddress(library, "D3D12CreateDevice") : 0;
    ID3D12Device5* same;        /* Windows has only one device for each card in a program, so this is SDL's */
    if (make && SUCCEEDED(make(0, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device5, (void**)&same))) { fprintf(stderr, "test: the card goes away now\n"); ID3D12Device5_RemoveDevice(same); ID3D12Device5_Release(same); }
}

void* memmem(const void* in, size_t size, const void* what, size_t length) {
    for (const char *p = in, *end = p + size; (size_t)(end - p) >= length && (p = memchr(p, *(const char*)what, end - p - length + 1)); p++) if (memcmp(p, what, length) == 0) return (void*)p;
    return 0;
}

/* setjmp and longjmp without looking at the calls in between. */
__asm__(".text\n.p2align 4\n.globl native_setjmp\nnative_setjmp:\n"
        "movq (%rsp), %rax\nmovq %rax, (%rcx)\nleaq 8(%rsp), %rax\nmovq %rax, 8(%rcx)\n"
        "movq %rbx, 16(%rcx)\nmovq %rbp, 24(%rcx)\nmovq %rdi, 32(%rcx)\nmovq %rsi, 40(%rcx)\n"
        "movq %r12, 48(%rcx)\nmovq %r13, 56(%rcx)\nmovq %r14, 64(%rcx)\nmovq %r15, 72(%rcx)\n"
        "movups %xmm6, 80(%rcx)\nmovups %xmm7, 96(%rcx)\nmovups %xmm8, 112(%rcx)\nmovups %xmm9, 128(%rcx)\nmovups %xmm10, 144(%rcx)\n"
        "movups %xmm11, 160(%rcx)\nmovups %xmm12, 176(%rcx)\nmovups %xmm13, 192(%rcx)\nmovups %xmm14, 208(%rcx)\nmovups %xmm15, 224(%rcx)\n"
        "xorl %eax, %eax\nret\n"
        ".p2align 4\n.globl native_longjmp\nnative_longjmp:\n"
        "movq 16(%rcx), %rbx\nmovq 24(%rcx), %rbp\nmovq 32(%rcx), %rdi\nmovq 40(%rcx), %rsi\n"
        "movq 48(%rcx), %r12\nmovq 56(%rcx), %r13\nmovq 64(%rcx), %r14\nmovq 72(%rcx), %r15\n"
        "movups 80(%rcx), %xmm6\nmovups 96(%rcx), %xmm7\nmovups 112(%rcx), %xmm8\nmovups 128(%rcx), %xmm9\nmovups 144(%rcx), %xmm10\n"
        "movups 160(%rcx), %xmm11\nmovups 176(%rcx), %xmm12\nmovups 192(%rcx), %xmm13\nmovups 208(%rcx), %xmm14\nmovups 224(%rcx), %xmm15\n"
        "movl %edx, %eax\nmovq 8(%rcx), %rsp\njmpq *(%rcx)\n");
#endif
