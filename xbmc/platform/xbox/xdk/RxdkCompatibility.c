#include <xtl.h>

// RXDK xapi calls the cdecl DDK entry point. The kernel exports fastcall.
void __cdecl IoCompleteRequest(PIRP irp, CCHAR priorityBoost)
{
  IofCompleteRequest(irp, priorityBoost);
}

// xonline imports the stdcall spelling while xapi implements cdecl.
extern NTSTATUS __cdecl XapiValidateDiskPartition(const ANSI_STRING* partition);

NTSTATUS __stdcall XonlineValidateDiskPartition(const ANSI_STRING* partition)
    __asm__("_XapiValidateDiskPartition@4");

NTSTATUS __stdcall XonlineValidateDiskPartition(const ANSI_STRING* partition)
{
  return XapiValidateDiskPartition(partition);
}
