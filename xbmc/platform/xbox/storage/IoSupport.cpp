/*
* XBMC Media Center
* Copyright (c) 2002 d7o3g4q and RUNTiME
* Portions Copyright (c) by the authors of ffmpeg and xvid
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; either version 2 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
*/

// IoSupport.cpp: implementation of the CIoSupport class.
//
//////////////////////////////////////////////////////////////////////

#include "system.h"
#include "IoSupport.h"
#include "ServiceBroker.h"
#include "settings/AdvancedSettings.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "utils/log.h"
#ifdef HAS_UNDOCUMENTED
#ifdef _XBOX
#include "Undocumented.h"
#include "XKExports.h"
#else
#include "ntddcdrm.h"
#endif
#endif

#define NT_STATUS_OBJECT_NAME_NOT_FOUND long(0xC0000000 | 0x0034)
#define NT_STATUS_VOLUME_DISMOUNTED     long(0xC0000000 | 0x026E)

// Legacy detach
#ifndef IOCTL_VIRTUAL_CDROM_DETACH
#define IOCTL_VIRTUAL_CDROM_DETACH 0x1EE7CD02
#endif

// Cerbios detach
#ifndef IOCTL_VIRTUAL_DETACH
#define IOCTL_VIRTUAL_DETACH 0xCE52B02
#endif

#ifndef IOCTL_VIRTUAL_CDROM_ID
#define IOCTL_VIRTUAL_CDROM_ID 0x1EE7CD00
#endif

typedef struct
{
  char cDriveLetter;
  char* szDevice;
  int iPartition;
}
stDriveMapping;

#ifdef _XBOX
stDriveMapping driveMapping[] =
  {
    { 'C', "Harddisk0\\Partition2", 2},
    { 'D', "Cdrom0", -1},
    { 'E', "Harddisk0\\Partition1", 1},
    { 'X', "Harddisk0\\Partition3", 3},
    { 'Y', "Harddisk0\\Partition4", 4},
    { 'Z', "Harddisk0\\Partition5", 5},
  };
char extendPartitionMapping[] =
  {
      'F','G','R','S','V','W','A','B'
  };
#else
stDriveMapping driveMapping[] =
  {
    { 'C', "C:", 2},
    { 'D', "D:", -1},
    { 'E', "E:", 1},
    { 'X', "X:", 3},
    { 'Y', "Y:", 4},
    { 'Z', "Z:", 5},
  };

#include "../../Tools/Win32/XBMC_PC.h"

#endif

#define NUM_OF_DRIVES ( sizeof( driveMapping) / sizeof( driveMapping[0] ) )


PVOID CIoSupport::m_rawXferBuffer;
PARTITION_TABLE CIoSupport::m_partitionTable;
bool CIoSupport::m_fPartitionTableIsValid;


// drive e.g. "D" or "HDD1-1"
// szDevice e.g. "Cdrom0" or "Harddisk0\Partition6"
HRESULT CIoSupport::MapDriveLetter(const char* drive, const char* szDevice)
{
#ifdef _XBOX
  char szSourceDevice[MAX_PATH+32];
  char szDestinationDrive[16];
  NTSTATUS status;

  sprintf(szSourceDevice, "\\Device\\%s", szDevice);
  sprintf(szDestinationDrive, "\\??\\%s:", drive);

  ANSI_STRING DeviceName, LinkName;

  RtlInitAnsiString(&DeviceName, szSourceDevice);
  RtlInitAnsiString(&LinkName, szDestinationDrive);

  status = IoCreateSymbolicLink(&LinkName, &DeviceName);

  if (!NT_SUCCESS(status))
    CLog::Log(LOGERROR, "Failed to create symbolic link!  (status=0x%08x)", status);
  else
    CLog::Log(LOGINFO, "Mapping drive %s to %s", drive, szDevice);

  return status;
#else
  if ((strnicmp(szDevice, "Harddisk0", 9) == 0) ||
      (strnicmp(szDevice, "Cdrom", 5) == 0))
    return S_OK;
  return E_FAIL;
#endif
}

// drive e.g. "D" or "HDD1-1"
HRESULT CIoSupport::UnmapDriveLetter(const char* drive)
{
#ifdef _XBOX
  char szDestinationDrive[16];
  ANSI_STRING LinkName;
  NTSTATUS status;

  sprintf(szDestinationDrive, "\\??\\%s:", drive);
  RtlInitAnsiString(&LinkName, szDestinationDrive);

  status =  IoDeleteSymbolicLink(&LinkName);

  if (NT_SUCCESS(status))
    CLog::Log(LOGINFO, "Unmapped drive %s", drive);
  else if(status != NT_STATUS_OBJECT_NAME_NOT_FOUND)
    CLog::Log(LOGERROR, "Failed to delete symbolic link!  (status=0x%08x)", status);

  return status;
#else
  return S_OK;
#endif
}

HRESULT CIoSupport::RemapDriveLetter(const char* drive, const char* szDevice)
{
  UnmapDriveLetter(drive);

  return MapDriveLetter(drive, szDevice);
}
// to be used with CdRom devices.
HRESULT CIoSupport::Dismount(const char* szDevice)
{
#ifdef _XBOX
  char szSourceDevice[MAX_PATH+32];
  ANSI_STRING DeviceName;
  NTSTATUS status;

  sprintf(szSourceDevice, "\\Device\\%s", szDevice);

  RtlInitAnsiString(&DeviceName, szSourceDevice);

  status = IoDismountVolumeByName(&DeviceName);

  if (NT_SUCCESS(status))
    CLog::Log(LOGINFO, "Dismounted %s", szDevice);
  else if(status != NT_STATUS_VOLUME_DISMOUNTED)
    CLog::Log(LOGERROR, "Failed to dismount volume!  (status=0x%08x)", status);

  return status;
#else
  return S_OK;
#endif
}

void CIoSupport::GetPartition(char cDriveLetter, char* szPartition)
{
  char upperLetter = toupper(cDriveLetter);
  if (ExtendedPartitionMappingExists(upperLetter))
  {
    sprintf(szPartition, "Harddisk0\\Partition%u", EXTEND_PARTITION_BEGIN+GetExtendedPartitionPosition(upperLetter));
    return;
  }
  for (unsigned int i=0; i < NUM_OF_DRIVES; i++)
    if (driveMapping[i].cDriveLetter == upperLetter)
    {
      strcpy(szPartition, driveMapping[i].szDevice);
      return;
    }
  *szPartition = 0;
}

void CIoSupport::GetDrive(const char* szPartition, char* cDriveLetter)
{
  int part_str_len = strlen(szPartition);
  int part_num;

  if (part_str_len < 19)
  {
    *cDriveLetter = 0;
    return;
  }

  part_num = atoi(szPartition + 19);
#ifdef _XBOX
  if (part_num >= EXTEND_PARTITION_BEGIN)
  {
    *cDriveLetter = extendPartitionMapping[part_num-EXTEND_PARTITION_BEGIN];
    return;
  }
#endif
  for (unsigned int i=0; i < NUM_OF_DRIVES; i++)
    if (strnicmp(driveMapping[i].szDevice, szPartition, strlen(driveMapping[i].szDevice)) == 0)
    {
      *cDriveLetter = driveMapping[i].cDriveLetter;
      return;
    }
  *cDriveLetter = 0;
}

HRESULT CIoSupport::EjectTray()
{
#ifdef _WIN32PC
  BOOL bRet= FALSE;
  char cDL = cDriveLetter;
  if( !cDL )
  {
    char* dvdDevice = CLibcdio::GetInstance()->GetDeviceFileName();
    cDL = dvdDevice[4];
  }

  std::string strVolFormat = StringUtils::Format( _T("\\\\.\\%c:" ), cDL);
  HANDLE hDrive= CreateFile( strVolFormat, GENERIC_READ, FILE_SHARE_READ,
                             NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  std::string strRootFormat = StringUtils::Format( _T("%c:\\"), cDL);
  if( ( hDrive != INVALID_HANDLE_VALUE || GetLastError() == NO_ERROR) &&
      ( GetDriveType( strRootFormat ) == DRIVE_CDROM ) )
  {
    DWORD dwDummy;
    bRet= DeviceIoControl( hDrive, ( bEject ? IOCTL_STORAGE_EJECT_MEDIA : IOCTL_STORAGE_LOAD_MEDIA),
                                    NULL, 0, NULL, 0, &dwDummy, NULL);
    CloseHandle( hDrive );
  }
  return bRet? S_OK : S_FALSE;
#endif
#ifdef _XBOX
  HalWriteSMBusValue(0x20, 0x0C, FALSE, 0);  // eject tray
#endif
  return S_OK;
}

HRESULT CIoSupport::CloseTray()
{
#ifdef _XBOX
  HalWriteSMBusValue(0x20, 0x0C, FALSE, 1);  // close tray
#endif
  return S_OK;
}

DWORD CIoSupport::GetTrayState()
{
#ifdef _XBOX
  DWORD dwTrayState, dwTrayCount;
  HalReadSMCTrayState(&dwTrayState, &dwTrayCount);

  return dwTrayState;
#endif
  return DRIVE_NOT_READY;
}

HRESULT CIoSupport::ToggleTray()
{
  if (GetTrayState() == TRAY_OPEN || GetTrayState() == DRIVE_OPEN)
    return CloseTray();
  else
    return EjectTray();
}

HRESULT CIoSupport::DetachVirtualCDROM()
{
#ifdef _XBOX
  HANDLE hDevice;
  IO_STATUS_BLOCK status;
  ANSI_STRING filename;
  OBJECT_ATTRIBUTES attributes;
  RtlInitAnsiString(&filename, "\\Device\\CdRom1");
  InitializeObjectAttributes(&attributes, &filename, OBJ_CASE_INSENSITIVE, NULL);
  if (!NT_SUCCESS(NtOpenFile(&hDevice,
                             GENERIC_READ | SYNCHRONIZE,
                             &attributes,
                             &status,
                             FILE_SHARE_READ,
                             FILE_SYNCHRONOUS_IO_NONALERT)))
  {
    CLog::Log(LOGDEBUG, "%s - no virtual CD-ROM device found", __FUNCTION__);
    return E_FAIL;
  }

  BYTE idBuf[64]{};
  IO_STATUS_BLOCK idStatus{};
  LONG idResult = NtDeviceIoControlFile(hDevice, NULL, NULL, NULL, &idStatus,
                                        IOCTL_VIRTUAL_CDROM_ID,
                                        NULL, 0, idBuf, sizeof(idBuf));
  if (!NT_SUCCESS(idResult))
  {
    NtClose(hDevice);
    CLog::Log(LOGDEBUG, "%s - not a virtual CD-ROM (0x%08X)", __FUNCTION__, idResult);
    return E_FAIL;
  }

  LONG result = NtDeviceIoControlFile(hDevice, NULL, NULL, NULL, &status,
                                      IOCTL_VIRTUAL_CDROM_DETACH,
                                      NULL, 0, NULL, 0);
  NtClose(hDevice);

  if (!NT_SUCCESS(result))
  {
    CLog::Log(LOGERROR, "%s - detach failed (0x%08X)", __FUNCTION__, result);
    return E_FAIL;
  }

  HalReturnToFirmware(2);
  
  return S_OK;
#else
  return E_NOTIMPL;
#endif
}

HRESULT CIoSupport::Shutdown()
{
#ifdef _XBOX
  // fails assertion on debug bios (symptom lockup unless running dr watson)
  // so you can continue past the failed assertion).
  if (IsDebug())
    return E_FAIL;
  KeRaiseIrqlToDpcLevel();
  HalInitiateShutdown();
#endif
  return S_OK;
}

HANDLE CIoSupport::OpenCDROM()
{
  HANDLE hDevice;

#ifdef _XBOX
  IO_STATUS_BLOCK status;
  ANSI_STRING filename;
  OBJECT_ATTRIBUTES attributes;
  RtlInitAnsiString(&filename, "\\Device\\Cdrom0");
  InitializeObjectAttributes(&attributes, &filename, OBJ_CASE_INSENSITIVE, NULL);
  if (!NT_SUCCESS(NtOpenFile(&hDevice,
                             GENERIC_READ | SYNCHRONIZE | FILE_READ_ATTRIBUTES,
                             &attributes,
                             &status,
                             FILE_SHARE_READ,
                             FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT)))
  {
    return NULL;
  }
#else

  hDevice = CreateFile("\\\\.\\Cdrom0", GENERIC_READ, FILE_SHARE_READ,
                       NULL, OPEN_EXISTING,
                       FILE_FLAG_RANDOM_ACCESS, NULL );

#endif
  return hDevice;
}

void CIoSupport::AllocReadBuffer()
{
  m_rawXferBuffer = GlobalAlloc(GPTR, RAW_SECTOR_SIZE);
}

void CIoSupport::FreeReadBuffer()
{
  GlobalFree(m_rawXferBuffer);
}

INT CIoSupport::ReadSector(HANDLE hDevice, DWORD dwSector, LPSTR lpczBuffer)

{
  DWORD dwRead;
  DWORD dwSectorSize = 2048;
  LARGE_INTEGER Displacement;
  Displacement.QuadPart = ((INT64)dwSector) * dwSectorSize;

  for (int i = 0; i < 5; i++)
  {
    SetFilePointer(hDevice, Displacement.LowPart, &Displacement.HighPart, FILE_BEGIN);

    if (ReadFile(hDevice, m_rawXferBuffer, dwSectorSize, &dwRead, NULL))
    {
      memcpy(lpczBuffer, m_rawXferBuffer, dwSectorSize);
      return dwRead;
    }
  }

  OutputDebugString("CD Read error\n");
  return -1;
}


INT CIoSupport::ReadSectorMode2(HANDLE hDevice, DWORD dwSector, LPSTR lpczBuffer)
{
#ifdef HAS_OPTICAL_DRIVE
  DWORD dwBytesReturned;
  RAW_READ_INFO rawRead = {0};

  // Oddly enough, DiskOffset uses the Red Book sector size
  rawRead.DiskOffset.QuadPart = 2048 * dwSector;
  rawRead.SectorCount = 1;
  rawRead.TrackMode = XAForm2;

  for (int i = 0; i < 5; i++)
  {
    if ( DeviceIoControl( hDevice,
                          IOCTL_CDROM_RAW_READ,
                          &rawRead,
                          sizeof(RAW_READ_INFO),
                          m_rawXferBuffer,
                          RAW_SECTOR_SIZE,
                          &dwBytesReturned,
                          NULL ) != 0 )
    {
      memcpy(lpczBuffer, (char*)m_rawXferBuffer+MODE2_DATA_START, MODE2_DATA_SIZE);
      return MODE2_DATA_SIZE;
    }
    else
    {
      int iErr = GetLastError();
      //   printf("%i\n", iErr);
    }
  }
#endif
  return -1;
}

INT CIoSupport::ReadSectorCDDA(HANDLE hDevice, DWORD dwSector, LPSTR lpczBuffer)
{
#ifdef HAS_OPTICAL_DRIVE
  DWORD dwBytesReturned;
  RAW_READ_INFO rawRead;

  // Oddly enough, DiskOffset uses the Red Book sector size
  rawRead.DiskOffset.QuadPart = 2048 * dwSector;
  rawRead.SectorCount = 1;
  rawRead.TrackMode = CDDA;

  for (int i = 0; i < 5; i++)
  {
    if ( DeviceIoControl( hDevice,
                          IOCTL_CDROM_RAW_READ,
                          &rawRead,
                          sizeof(RAW_READ_INFO),
                          m_rawXferBuffer,
                          sizeof(RAW_SECTOR_SIZE),
                          &dwBytesReturned,
                          NULL ) != 0 )
    {
      memcpy(lpczBuffer, m_rawXferBuffer, RAW_SECTOR_SIZE);
      return RAW_SECTOR_SIZE;
    }
  }
#endif
  return -1;
}

VOID CIoSupport::CloseCDROM(HANDLE hDevice)
{
  CloseHandle(hDevice);
}

// returns true if this is a debug machine
BOOL CIoSupport::IsDebug()
{
#ifdef _XBOX
  return (XboxKrnlVersion->Qfe & 0x8000) || ((DWORD)XboxHardwareInfo & 0x10);
#else
  return FALSE;
#endif
}


void CIoSupport::GetXbePath(char* szDest)
{
  if (strnicmp(XeImageFileName->Buffer, "\\Device\\Cdrom0\\", 15) == 0)
  {
    sprintf(szDest, "D:\\%s", XeImageFileName->Buffer + 15);
  }
  else
  {
    char cDriveLetter = 0;
    GetDrive(XeImageFileName->Buffer + 8, &cDriveLetter);

    char* szPath = strchr(XeImageFileName->Buffer + 18, '\\');
    sprintf(szDest, "%c:%s", cDriveLetter, szPath);
  }
}

bool CIoSupport::DriveExists(const char* drive)
{
  const char cDriveLetter = toupper(static_cast<unsigned char>(drive[0]));
#ifdef _XBOX
  // new kernel detection method
  if (m_fPartitionTableIsValid)
  {
    char szDrive[32];
    ANSI_STRING drive_string;
    NTSTATUS status;
    HANDLE hTemp;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK iosb;

    sprintf(szDrive, "\\??\\%s:", drive);
    RtlInitAnsiString(&drive_string, szDrive);

    oa.Attributes = OBJ_CASE_INSENSITIVE;
    oa.ObjectName = &drive_string;
    oa.RootDirectory = 0;

    status = NtOpenFile(&hTemp, GENERIC_READ | GENERIC_WRITE, &oa, &iosb, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_SYNCHRONOUS_IO_ALERT);

    if (NT_SUCCESS(status))
    {
      CloseHandle(hTemp);
      return true;
    }

    return false;
  }
  else if (drive[1] == '\0') // allow only single letter at this point
  {
    LARGE_INTEGER drive_size = GetDriveSize();
    // old kernel detection method
    if (cDriveLetter == 'F')
    {
      // if the drive is bigger than the old 8gb drive (plus a bit of room for error),
      // the F drive can exist
      if (drive_size.QuadPart >= 9000000000)
        return true;
    }

    if (cDriveLetter == 'G')
    {
      // if the kernel is set to use partitions 6 and 7 by default
      // the g drive can exist
      if(((XboxKrnlVersion->Qfe & 67) == 67))
        return true;
      // not all kernel versions return 67, if the drive is bigger than
      // 137 gb drive (plus a bit of room for error), the G drive can exist
      else if ( drive_size.QuadPart >= 150000000000 )
        return true;
    }

    return false;
  }

  return false;
#else
  if (cDriveLetter < 'A' || cDriveLetter > 'Z')
    return false;

  DWORD drivelist;
  DWORD bitposition = cDriveLetter - 'A';

  drivelist = GetLogicalDrives();

  if (!drivelist)
    return false;

  return (drivelist >> bitposition) & 1;
#endif
}

bool CIoSupport::PartitionExists(int nPartition, int nDrive /* = 0 */)
{
#ifdef _XBOX
  char szPartition[64];
  ANSI_STRING part_string;
  NTSTATUS status;
  HANDLE hTemp;
  OBJECT_ATTRIBUTES oa;
  IO_STATUS_BLOCK iosb;

  sprintf(szPartition, "\\Device\\Harddisk%i\\Partition%i", nDrive, nPartition);
  RtlInitAnsiString(&part_string, szPartition);

  oa.Attributes = OBJ_CASE_INSENSITIVE;
  oa.ObjectName = &part_string;
  oa.RootDirectory = 0;

  status = NtOpenFile(&hTemp, GENERIC_READ | GENERIC_WRITE, &oa, &iosb, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_SYNCHRONOUS_IO_ALERT);

  if (NT_SUCCESS(status))
  {
    CloseHandle(hTemp);
    return true;
  }

  return false;
#else
  return false;
#endif
}

LARGE_INTEGER CIoSupport::GetDriveSize()
{
  LARGE_INTEGER drive_size;
#ifdef _XBOX
  HANDLE hDevice;
  char szHardDrive[32] = "\\Device\\Harddisk0\\Partition0";
  ANSI_STRING hd_string;
  OBJECT_ATTRIBUTES oa;
  IO_STATUS_BLOCK iosb;
  DISK_GEOMETRY disk_geometry;
  NTSTATUS status;

  RtlInitAnsiString(&hd_string, szHardDrive);
  drive_size.QuadPart = 0;

  oa.Attributes = OBJ_CASE_INSENSITIVE;
  oa.ObjectName = &hd_string;
  oa.RootDirectory = 0;

  status = NtOpenFile(&hDevice, GENERIC_READ | GENERIC_WRITE, &oa, &iosb, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_SYNCHRONOUS_IO_ALERT);
  if (!NT_SUCCESS(status))
    return drive_size;

  status = NtDeviceIoControlFile(hDevice, NULL, NULL, NULL, &iosb,
        IOCTL_DISK_GET_DRIVE_GEOMETRY, NULL, 0, &disk_geometry, sizeof(disk_geometry));

  CloseHandle(hDevice);

  if (!NT_SUCCESS(status))
    return drive_size;

  drive_size.QuadPart = disk_geometry.BytesPerSector *
                        disk_geometry.SectorsPerTrack *
                        disk_geometry.TracksPerCylinder *
                        disk_geometry.Cylinders.QuadPart;

  return drive_size;
#endif
  drive_size.QuadPart = 0;
  return drive_size;
}

bool CIoSupport::ReadPartitionTable()
{
#ifdef _XBOX
  unsigned int retval;

  retval = ReadPartitionTable(&m_partitionTable);
  if (retval == STATUS_SUCCESS)
  {
    m_fPartitionTableIsValid = true;
    return true;
  }
  else
  {
    m_fPartitionTableIsValid = false;
    return false;
  }
#else
  return false;
#endif
}

bool CIoSupport::ExtendedPartitionMappingExists(char mapLetter)
{
#ifdef _XBOX
  int i;
  for (i=0;i<EXTEND_PARTITIONS_LIMIT;i++)
  {
    if (mapLetter == extendPartitionMapping[i])
      return true;
  }
#endif
  return false;
}

bool CIoSupport::HasSecondHarddisk()
{
  for (int partition = 1; partition < MAX_PARTITIONS; ++partition)
    if (PartitionExists(partition, 1))
      return true;

  return false;
}

void CIoSupport::MountSecondHarddisk()
{
  if (HasSecondHarddisk())
  {
    if (CreateDirectoryA("Z:\\Mounts", NULL) || GetLastError() == ERROR_ALREADY_EXISTS)
    {
      for (int partition = 1; partition < MAX_PARTITIONS; ++partition)
      {
        if (PartitionExists(partition, 1))
        {
          char path[48];
          sprintf(path, "Z:\\Mounts\\Partition%i", partition);
          if (CreateDirectoryA(path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS)
          {
            char szDevice[22];
            sprintf(szDevice, "Harddisk1\\Partition%i", partition);
            char cLetter[8];
            sprintf(cLetter, "HDD1-%i", partition);
            if (FAILED(RemapDriveLetter(cLetter, szDevice)))
            {
              CLog::Log(LOGERROR, "Failed to mount Harddisk1 partition %d at %s", partition, path);
            }
            else
              CLog::Log(LOGINFO, "Mounted Harddisk1 partition %d at %s", partition, path);
          }
          else
            CLog::Log(LOGERROR, "Failed to create mounting point %s (error=%lu)", path, GetLastError());
        }
      }
    }
    else
      CLog::Log(LOGERROR, "Unable to create Z:\\Mounts (error=%lu)", GetLastError());
  }
}

bool CIoSupport::IsMountRoot(const std::string& path)
{
  // Collapse separators and dot components before checking the target.
  std::string canonical;
  size_t start = 0;
  while (start < path.size())
  {
    size_t end = path.find_first_of("/\\", start);
    if (end == std::string::npos)
      end = path.size();
    const size_t length = end - start;
    if (length == 2 && path.compare(start, length, "..") == 0)
    {
      const size_t separator = canonical.rfind('\\');
      if (separator != std::string::npos)
        canonical.erase(separator);
    }
    else if (length != 0 && !(length == 1 && path[start] == '.'))
    {
      if (!canonical.empty())
        canonical += '\\';
      canonical.append(path, start, length);
    }
    start = end + 1;
  }

  if (StringUtils::EqualsNoCase(canonical, "Z:\\Mounts"))
    return true;

  // Recognize both the visible mount points and translated drive roots.
  const char* mountPrefix = "Z:\\Mounts\\Partition";
  const char* drivePrefix = "HDD1-";
  size_t number;
  size_t end = canonical.size();
  if (StringUtils::StartsWithNoCase(canonical, mountPrefix))
    number = strlen(mountPrefix);
  else if (StringUtils::StartsWithNoCase(canonical, drivePrefix) &&
           !canonical.empty() && canonical[canonical.size() - 1] == ':')
  {
    number = strlen(drivePrefix);
    --end;
  }
  else
    return false;

  if (number == end)
    return false;
  for (size_t i = number; i < end; ++i)
    if (canonical[i] < '0' || canonical[i] > '9')
      return false;
  return true;
}

std::string CIoSupport::TranslateMountPath(const std::string& path)
{
  const char* prefix = "Z:\\Mounts\\Partition";
  const size_t prefixLength = strlen(prefix);
  if (path.size() < prefixLength)
    return path;
  for (size_t i = 0; i < prefixLength; ++i)
  {
    const char ch = path[i] == '/' ? '\\' : path[i];
    if (tolower(static_cast<unsigned char>(ch)) !=
        tolower(static_cast<unsigned char>(prefix[i])))
      return path;
  }

  size_t end = prefixLength;
  unsigned int partition = 0;
  while (end < path.size() && path[end] >= '0' && path[end] <= '9')
  {
    partition = partition * 10 + (path[end] - '0');
    if (partition > MAX_PARTITIONS)
      return path;
    ++end;
  }
  if (partition == 0 || (end < path.size() && path[end] != '\\' && path[end] != '/'))
    return path;

  char drive[16];
  sprintf(drive, "HDD1-%u:", partition);
  std::string result(drive);
  if (end == path.size())
    result += '\\';
  else
    for (; end < path.size(); ++end)
      result += path[end] == '/' ? '\\' : path[end];
  return result;
}

INT CIoSupport::GetExtendedPartitionPosition(char mapLetter)
{
#ifdef _XBOX
  int i;
  for (i=0;i<EXTEND_PARTITIONS_LIMIT;i++)
  {
    if (mapLetter == extendPartitionMapping[i])
      return i;
  }
#endif
  return 0;
}


char CIoSupport::GetExtendedPartitionDriveLetter(int pos)
{
#ifdef _XBOX
  return extendPartitionMapping[pos];
#else
  return 0;
#endif
}


bool CIoSupport::HasPartitionTable()
{
  return m_fPartitionTableIsValid;
}

void CIoSupport::MapExtendedPartitions()
{
#ifdef _XBOX
  if (!m_fPartitionTableIsValid)
    return;
  char szDevice[32] = "\\Harddisk0\\Partition0";
  // we start at 5 - the first 5 partitions are the mandatory standard Xbox partitions
  // we don't deal with those here.
  for (int i = EXTEND_PARTITION_BEGIN; i <= (EXTEND_PARTITION_BEGIN+EXTEND_PARTITIONS_LIMIT); i++)
  {
    if (m_partitionTable.pt_entries[i - 1].pe_flags & PE_PARTFLAGS_IN_USE)
    {
      char driveletter = 'A' + i - 1;
      const char extenddriveletter[] = {extendPartitionMapping[driveletter-EXTEND_DRIVE_BEGIN], '\0'};
      CLog::Log(LOGINFO, "  map drive %c:", driveletter);
      CLog::Log(LOGINFO, "  map extended drive %s:", extenddriveletter);
      szDevice[20] = '1' + i - 1;
      MapDriveLetter(extenddriveletter, szDevice);
    }
  }
#endif
}

unsigned int CIoSupport::ReadPartitionTable(PARTITION_TABLE *p_table)
{
#ifdef _XBOX
  ANSI_STRING a_file;
  OBJECT_ATTRIBUTES obj_attr;
  IO_STATUS_BLOCK io_stat_block;
  HANDLE handle;
  unsigned int stat;
  unsigned int ioctl_cmd_in_buf[100];
  unsigned int ioctl_cmd_out_buf[100];
  unsigned int partition_table_addr;

  memset(p_table, 0, sizeof(PARTITION_TABLE));

  RtlInitAnsiString(&a_file, "\\Device\\Harddisk0\\partition0");
  obj_attr.RootDirectory = 0;
  obj_attr.ObjectName = &a_file;
  obj_attr.Attributes = OBJ_CASE_INSENSITIVE;

  stat = NtOpenFile(&handle, (GENERIC_READ | 0x00100000), &obj_attr, &io_stat_block, (FILE_SHARE_READ | FILE_SHARE_WRITE), 0x10);

  if (stat != STATUS_SUCCESS)
  {
    return stat;
  }

  memset(ioctl_cmd_out_buf, 0, sizeof(ioctl_cmd_out_buf));
  memset(ioctl_cmd_in_buf, 0, sizeof(ioctl_cmd_in_buf));
  ioctl_cmd_in_buf[0] = IOCTL_SUBCMD_GET_INFO;


  stat = NtDeviceIoControlFile(handle, 0, 0, 0, &io_stat_block,
                               IOCTL_CMD_LBA48_ACCESS,
                               ioctl_cmd_in_buf, sizeof(ioctl_cmd_in_buf),
                               ioctl_cmd_out_buf, sizeof(ioctl_cmd_out_buf));

  NtClose(handle);
  if (stat != STATUS_SUCCESS)
  {
    return stat;
  }

  if ((ioctl_cmd_out_buf[LBA48_GET_INFO_MAGIC1_IDX] != LBA48_GET_INFO_MAGIC1_VAL) ||
      (ioctl_cmd_out_buf[LBA48_GET_INFO_MAGIC2_IDX] != LBA48_GET_INFO_MAGIC2_VAL))
  {

    return STATUS_UNSUCCESSFUL;
  }

  partition_table_addr = ioctl_cmd_out_buf[LBA48_GET_INFO_LOWCODE_BASE_IDX];
  partition_table_addr += ioctl_cmd_out_buf[LBA48_GET_INFO_PART_TABLE_OFS_IDX];

  memcpy(p_table, (void *)partition_table_addr, sizeof(PARTITION_TABLE));

  return STATUS_SUCCESS;
#else
  return (unsigned int) -1;
#endif
}
