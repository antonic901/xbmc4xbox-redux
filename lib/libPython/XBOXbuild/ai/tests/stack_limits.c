/* Exercise the Xbox fallback even when Wine provides both Windows APIs. */
#define _WIN32_WINNT 0x0602
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

static int queries;

static FARPROC WINAPI missing_proc(HMODULE module, LPCSTR name)
{
    return NULL;
}

static SIZE_T WINAPI missing_stack(LPCVOID addr, PMEMORY_BASIC_INFORMATION info, SIZE_T size)
{
    info->AllocationBase = NULL;
    return ++queries == 1 ? 0 : sizeof(*info);
}

/* Substitute the imports in the same win32.c object used by python315.dll. */
__typeof__(&GetProcAddress) lookup __asm__("__imp__GetProcAddress@8") = missing_proc;
__typeof__(&VirtualQuery) query __asm__("__imp__VirtualQuery@12") = missing_stack;

int main(void)
{
    const NT_TIB *tib = (const NT_TIB *)NtCurrentTeb();
    for (int i = 1; i <= 2; i++) {
        ULONG_PTR low = 0, high = 0;
        GetCurrentThreadStackLimits(&low, &high);
        if (queries != i || low != (ULONG_PTR)tib->StackLimit ||
            high != (ULONG_PTR)tib->StackBase || low > (ULONG_PTR)&low || high <= (ULONG_PTR)&low)
            return i;
    }
    puts("PASS: thread stack limits without Windows stack queries");
    return 0;
}
