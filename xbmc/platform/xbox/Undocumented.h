// Thanks and credit to everlame, Team Evox, and Woodoo.
// Added functions and corrections by Kreet.
//
// This file contains declarations for accessing the internal NT API.
// Some calls have changed from NT, so be careful!
//
// For the most part, all NT calls use ANSI instead of Unicode strings now.
//
// It is not known which flags work.  You will have to experiment.

#pragma once

#include "PlatformDefs.h"

#define FILE_OPEN                       0x00000001
#define FILE_OPEN_IF                    0x00000003

// Device types
#define FILE_DEVICE_CD_ROM              0x00000002
#define FILE_DEVICE_DISK                0x00000007
#define FILE_DEVICE_FILE_SYSTEM         0x00000009

// Access types
#define FILE_ANY_ACCESS                 0
#define FILE_READ_ACCESS          ( 0x0001 )    // file & pipe
#define FILE_WRITE_ACCESS         ( 0x0002 )    // file & pipe

// Method types
#define METHOD_BUFFERED                 0
#define METHOD_OUT_DIRECT               2

typedef struct _PARTITION_INFORMATION {
    LARGE_INTEGER StartingOffset;
    LARGE_INTEGER PartitionLength;
    ULONG HiddenSectors;
    ULONG PartitionNumber;
    UCHAR PartitionType;
    BOOLEAN BootIndicator;
    BOOLEAN RecognizedPartition;
    BOOLEAN RewritePartition;
} PARTITION_INFORMATION, *PPARTITION_INFORMATION;

typedef struct _DISK_GEOMETRY {
    LARGE_INTEGER Cylinders;
    DWORD MediaType;
    DWORD TracksPerCylinder;
    DWORD SectorsPerTrack;
    DWORD BytesPerSector;
} DISK_GEOMETRY, *PDISK_GEOMETRY;

// The all-important CTL_CODE
#define CTL_CODE( DeviceType, Function, Method, Access ) (                 \
    ((DeviceType) << 16) | ((Access) << 14) | ((Function) << 2) | (Method) \
)

#define IOCTL_IDE_PASS_THROUGH          CTL_CODE(IOCTL_SCSI_BASE, 0x040a, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)

#define IOCTL_CDROM_BASE                FILE_DEVICE_CD_ROM

#define IOCTL_CDROM_RAW_READ            CTL_CODE(IOCTL_CDROM_BASE, 0x000F, METHOD_OUT_DIRECT, FILE_READ_ACCESS)
#define IOCTL_CDROM_CHECK_VERIFY        CTL_CODE(IOCTL_CDROM_BASE, 0x0200, METHOD_BUFFERED, FILE_READ_ACCESS)

#define IOCTL_DISK_BASE                 FILE_DEVICE_DISK
#define IOCTL_DISK_GET_DRIVE_GEOMETRY   CTL_CODE(IOCTL_DISK_BASE, 0x0000, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_DISK_GET_PARTITION_INFO   CTL_CODE(IOCTL_DISK_BASE, 0x0001, METHOD_BUFFERED, FILE_READ_ACCESS)

typedef enum _TRACK_MODE_TYPE {
  YellowMode2,
  XAForm2,
  CDDA
} TRACK_MODE_TYPE, *PTRACK_MODE_TYPE;

typedef struct __RAW_READ_INFO
{
  LARGE_INTEGER DiskOffset;
  ULONG SectorCount;
  TRACK_MODE_TYPE TrackMode;
}
RAW_READ_INFO, *PRAW_READ_INFO;

// XBE header information
typedef struct _XBE_HEADER
{
  // 000 "XBEH"
  CHAR Magic[4];
  // 004 RSA digital signature of the entire header area
  UCHAR HeaderSignature[256];
  // 104 Base address of XBE image (must be 0x00010000?)
  PVOID BaseAddress;
  // 108 Size of all headers combined - other headers must be within this
  ULONG HeaderSize;
  // 10C Size of entire image
  ULONG ImageSize;
  // 110 Size of this header (always 0x178?)
  ULONG XbeHeaderSize;
  // 114 Image timestamp - unknown format
  ULONG Timestamp;
  // 118 Pointer to certificate data (must be within HeaderSize)
  struct _XBE_CERTIFICATE *Certificate;
  // 11C Number of sections
  DWORD NumSections;
  // 120 Pointer to section headers (must be within HeaderSize)
  struct _XBE_SECTION *Sections;
  // 124 Initialization flags
  ULONG InitFlags;
  // 128 Entry point (XOR'd; see xboxhacker.net)
  PVOID EntryPoint;
  // 12C Pointer to TLS directory
  struct _XBE_TLS_DIRECTORY *TlsDirectory;
  // 130 Stack commit size
  ULONG StackCommit;
  // 134 Heap reserve size
  ULONG HeapReserve;
  // 138 Heap commit size
  ULONG HeapCommit;
  // 13C PE base address (?)
  PVOID PeBaseAddress;
  // 140 PE image size (?)
  ULONG PeImageSize;
  // 144 PE checksum (?)
  ULONG PeChecksum;
  // 148 PE timestamp (?)
  ULONG PeTimestamp;
  // 14C PC path and filename to EXE file from which XBE is derived
  PCSZ PcExePath;
  // 150 PC filename (last part of PcExePath) from which XBE is derived
  PCSZ PcExeFilename;
  // 154 PC filename (Unicode version of PcExeFilename)
  PWSTR PcExeFilenameUnicode;
  // 158 Pointer to kernel thunk table (XOR'd; EFB1F152 debug)
  ULONG_PTR *KernelThunkTable;
  // 15C Non-kernel import table (debug only)
  PVOID DebugImportTable;
  // 160 Number of library headers
  ULONG NumLibraries;
  // 164 Pointer to library headers
  struct _XBE_LIBRARY *Libraries;
  // 168 Pointer to kernel library header
  struct _XBE_LIBRARY *KernelLibrary;
  // 16C Pointer to XAPI library
  struct _XBE_LIBRARY *XapiLibrary;
  // 170 Pointer to logo bitmap (NULL = use default of Microsoft)
  PVOID LogoBitmap;
  // 174 Size of logo bitmap
  ULONG LogoBitmapSize;
  // 178
}
XBE_HEADER, *PXBE_HEADER;

// Certificate structure
typedef struct _XBE_CERTIFICATE
{
  // 000 Size of certificate
  ULONG Size;
  // 004 Certificate timestamp (unknown format)
  ULONG Timestamp;
  // 008 Title ID
  ULONG TitleId;
  // 00C Name of the game (Unicode)
  WCHAR TitleName[40];
  // 05C Alternate title ID's (0-terminated)
  ULONG AlternateTitleIds[16];
  // 09C Allowed media types - 1 bit match between XBE and media = boots
  ULONG MediaTypes;
  // 0A0 Allowed game regions - 1 bit match between this and XBOX = boots
  ULONG GameRegion;
  // 0A4 Allowed game ratings - 1 bit match between this and XBOX = boots
  ULONG GameRating;
  // 0A8 Disk number (?)
  ULONG DiskNumber;
  // 0AC Version (?)
  ULONG Version;
  // 0B0 LAN key for this game
  UCHAR LanKey[16];
  // 0C0 Signature key for this game
  UCHAR SignatureKey[16];
  // 0D0 Signature keys for the alternate title ID's
  UCHAR AlternateSignatureKeys[16][16];
  // 1D0
}
XBE_CERTIFICATE, *PXBE_CERTIFICATE;

// x86 page size
#define PAGE_SIZE 0x1000

// Thanks and credit go to Team Evox
typedef struct
{
  DWORD Data_00;            // Check Block Start
  DWORD Data_04;
  DWORD Data_08;
  DWORD Data_0c;
  DWORD Data_10;            // Check Block End

  IN_ADDR V1_IP;              // 0x14
  IN_ADDR V1_Subnetmask;      // 0x18
  IN_ADDR V1_Defaultgateway;  // 0x1c
  IN_ADDR V1_DNS1;            // 0x20
  IN_ADDR V1_DNS2;            // 0x24

  DWORD Data_28;            // Check Block Start
  DWORD Data_2c;
  DWORD Data_30;
  DWORD Data_34;
  DWORD Data_38;            // Check Block End

  DWORD V2_Tag;             // V2 Tag "XBV2"

  DWORD Flag;    // 0x40
  DWORD Data_44;

  IN_ADDR V2_IP;              // 0x48
  IN_ADDR V2_Subnetmask;      // 0x4c
  IN_ADDR V2_Defaultgateway;  // 0x50
  IN_ADDR V2_DNS1;            // 0x54
  IN_ADDR V2_DNS2;            // 0x58

  unsigned char Data_5c[0x160 - 0x5c];

  IN_ADDR DHCP_IP;            // 0x160
  IN_ADDR DHCP_Subnetmask;    // 0x164
  IN_ADDR DHCP_Defaultgateway;// 0x168
  IN_ADDR DHCP_Server;        // 0x16C

  DWORD Data_170;           // not sure what this is
  DWORD Data_174;
  DWORD Data_178;

  IN_ADDR DHCP_DNS1;          // 0x17C
  IN_ADDR DHCP_DNS2;          // 0x180

  unsigned char Data_184[0x200 - 0x184];
}
TXNetConfigParams, *PTXNetConfigParams;

/* by the looks of the data returned for this */
/* structure, we don't actually get the additional */
/* dhcp info, like leasetime and dhcp server */
/* they are available in the config params */
/* after a reboot if we really need them*/
typedef struct XNetConfigStatus
{
  DWORD data_00;

  IN_ADDR ip;       // 0x04
  IN_ADDR subnet;   // 0x08
  IN_ADDR gateway;  // 0x0c

  DWORD data_10;    /* probably additional gateway */
  DWORD data_14;
  DWORD data_18;

  IN_ADDR dns1;     // 0x1c
  IN_ADDR dns2;     // 0x20

  DWORD data_24;
  DWORD data_28;
  DWORD data_2c;
  DWORD data_30;

  BYTE dhcp;        // 0x34
  BYTE data_35;
  DWORD data_36;
}
TXNetConfigStatus, *PTXNetConfigStatus;

extern "C"
{
  extern INT WINAPI XWriteTitleInfoAndRebootA(LPVOID,LPVOID,DWORD,DWORD,LPVOID);

  extern INT WINAPI XNetLoadConfigParams(PTXNetConfigParams params);
  extern INT WINAPI XNetSaveConfigParams(const PTXNetConfigParams params);
  extern INT WINAPI XNetConfig(const PTXNetConfigParams params, DWORD data);

  extern INT WINAPI XNetGetConfigStatus(PTXNetConfigStatus status);
}

#ifndef REG_BINARY
#define REG_BINARY 3
#endif

#ifndef REG_DWORD
#define REG_DWORD 4
#endif
