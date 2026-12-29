/*
 *      Copyright (C) 2005-2013 Team XBMC
 *      http://xbmc.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with XBMC; see the file COPYING.  If not, see
 *  <http://www.gnu.org/licenses/>.
 *
 */

#include "system.h"
#include "utils/log.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <io.h>
#include <direct.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/timeb.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>
#include "ServiceBroker.h"
#include "Util.h"
#include "filesystem/IDirectory.h"
#include "filesystem/DirectoryFactory.h"
#include "filesystem/SpecialProtocol.h"
#include "URL.h"
#include "filesystem/File.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "FileItem.h"
#include "utils/URIUtils.h"
#include "utils/XTimeUtils.h"

#include "emu_msvcrt.h"
#include "emu_dummy.h"
#include "emu_kernel32.h"
#include "util/EmuFileWrapper.h"
#include "threads/SingleLock.h"

using namespace std;
using namespace XFILE;

#if defined(_MSC_VER) && _MSC_VER < 1500
extern "C" {
  __int64 __cdecl _ftelli64(FILE *);
  int __cdecl _fseeki64(FILE *, __int64, int);
}
#endif

struct SDirData
{
  XFILE::IDirectory* Directory;
  CFileItemList items;
  SDirData()
  {
    Directory = NULL;
  }
};

#define MAX_OPEN_DIRS 10
static SDirData vecDirsOpen[MAX_OPEN_DIRS];
bool bVecDirsInited = false;

struct _env
{
  const char* name;
  char* value;
};

#define EMU_MAX_ENVIRONMENT_ITEMS 50
char *dll__environ[EMU_MAX_ENVIRONMENT_ITEMS + 1];
CCriticalSection dll_cs_environ;

#define dll_environ    (*dll___p__environ())   /* pointer to environment table */

extern "C" void __stdcall init_emu_environ()
{
  memset(dll__environ, 0, EMU_MAX_ENVIRONMENT_ITEMS + 1);

  // libdvdnav
  dll_putenv("DVDREAD_NOKEYS=1");
  //dll_putenv("DVDREAD_VERBOSE=1");
  //dll_putenv("DVDREAD_USE_DIRECT=1");

  // libdvdcss
  dll_putenv("DVDCSS_METHOD=key");
  dll_putenv("DVDCSS_VERBOSE=3");
  dll_putenv("DVDCSS_CACHE=T:\\cache");

  // python
#ifdef _XBOX
  dll_putenv("OS=xbox");
#elif defined(_WIN32)
  dll_putenv("OS=win32");
#elif defined(_LINUX)
  dll_putenv("OS=linux");
#elif defined(_APPLE)
  dll_putenv("OS=osx");
#else
  dll_putenv("OS=unknown");
#endif
  dll_putenv("PYTHONPATH=Q:\\system\\python\\python315.zlib;Q:\\system\\python\\DLLs;Q:\\system\\python\\Lib");
  dll_putenv("PYTHONHOME=Q:\\system\\python");
  dll_putenv("PYTHONTZPATH=Q:\\system\\python\\zoneinfo");
  dll_putenv("SSL_CERT_FILE=Q:\\system\\certs\\cacert.pem");
  dll_putenv("PATH=.;Q:\\;Q:\\system\\python");
  //dll_putenv("PYTHONCASEOK=1");
  //dll_putenv("PYTHONDEBUG=1");
  //dll_putenv("PYTHONVERBOSE=2"); // "1" for normal verbose, "2" for more verbose ?
  dll_putenv("PYTHONOPTIMIZE=1");
  //dll_putenv("PYTHONDUMPREFS=1");
  //dll_putenv("THREADDEBUG=1");
  //dll_putenv("PYTHONMALLOCSTATS=1");
  //dll_putenv("PYTHONY2K=1");
  dll_putenv("TEMP=Z:\\temp"); // for python tempdir
}

extern "C" void __stdcall update_emu_environ()
{
  // Use a proxy, if the GUI was configured as such
  if (CServiceBroker::GetSettingsComponent()->GetSettings()->GetBool("network.usehttpproxy")
      && !CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxyserver").empty()
      && !CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxyport").empty()
      && CServiceBroker::GetSettingsComponent()->GetSettings()->GetInt("network.httpproxytype") == 0)
  {
    std::string strProxy;
    if (!CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxyusername").empty() &&
        !CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxypassword").empty())
    {
      strProxy = StringUtils::Format("%s:%s@", CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxyusername").c_str(),
                                CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxypassword").c_str());
    }

    strProxy += CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxyserver");
    strProxy += ":" + CServiceBroker::GetSettingsComponent()->GetSettings()->GetString("network.httpproxyport");

    dll_putenv(("HTTP_PROXY=http://" +strProxy).c_str());
    dll_putenv(("HTTPS_PROXY=http://" +strProxy).c_str());
  }
  else
  {
    // is there a better way to delete an environment variable?
    // this works but leaves the variable
    dll_putenv( "HTTP_PROXY=" );
    dll_putenv( "HTTPS_PROXY=" );
  }
}

extern "C" void __stdcall cleanup_emu_environ()
{
  for (int i = 0; i < EMU_MAX_ENVIRONMENT_ITEMS; i++)
  {
    free(dll__environ[i]);
    dll__environ[i] = NULL;
  }
}

bool emu_is_hd(const char* path)
{
  if (path[0] != 0 && path[1] == ':')
  {
    if (path[0] == 'C' ||
        path[0] == 'E' ||
        path[0] == 'F' ||
        path[0] == 'Q' ||
        path[0] == 'S' ||
        path[0] == 'T' ||
        path[0] == 'U' ||
        path[0] == 'V' ||
        path[0] == 'Y' ||
        path[0] == 'Z')
    {
      return true;
    }
  }
  return false;
}

bool emu_is_root_drive(const char* path)
{
  int pathlen = strlen(path);
  if (pathlen == 2 || pathlen == 3)
  {
    return emu_is_hd(path);
  }
  return false;
}

extern "C"
{
  void dll_sleep(unsigned long imSec)
  {
    KODI::TIME::Sleep(imSec);
  }

  // FIXME, XXX, !!!!!!
  void dllReleaseAll( )
  {
    // close all open dirs...
    if (bVecDirsInited)
    {
      for (int i=0;i < MAX_OPEN_DIRS; ++i)
      {
        if (vecDirsOpen[i].Directory)
        {
          delete vecDirsOpen[i].Directory;
          vecDirsOpen[i].items.Clear();
          vecDirsOpen[i].Directory = NULL;
        }
      }
      bVecDirsInited = false;
    }
  }

  void* dllmalloc(size_t size)
  {
    void* pBlock = malloc(size);
    if (!pBlock)
    {
      CLog::Log(LOGFATAL, "malloc %"PRIdS" bytes failed, crash imminent", size);
    }
    return pBlock;
  }

  void dllfree( void* pPtr )
  {
    free(pPtr);
  }

  void* dllcalloc(size_t num, size_t size)
  {
    void* pBlock = calloc(num, size);
    if (!pBlock)
    {
      CLog::Log(LOGFATAL, "calloc %"PRIdS" bytes failed, crash imminent", size);
    }
    return pBlock;
  }

  void* dllrealloc( void *memblock, size_t size )
  {
    void* pBlock =  realloc(memblock, size);
    if (!pBlock)
    {
      CLog::Log(LOGFATAL, "realloc %"PRIdS" bytes failed, crash imminent", size);
    }
    return pBlock;
  }

  void dllexit(int iCode)
  {
    not_implement("msvcrt.dll fake function exit() called\n");      //warning
  }

  void dllabort()
  {
    not_implement("msvcrt.dll fake function abort() called\n");     //warning
  }

  void* dll__dllonexit(PFV input, PFV ** start, PFV ** end)
  {
    //ported from WINE code
    PFV *tmp;
    int len;

    if (!start || !*start || !end || !*end)
    {
      //FIXME("bad table\n");
      return NULL;
    }

    len = (*end - *start);

    if (++len <= 0)
      return NULL;

    tmp = (PFV*) realloc (*start, len * sizeof(tmp) );
    if (!tmp)
      return NULL;
    *start = tmp;
    *end = tmp + len;
    tmp[len - 1] = input;
    return (void *)input;

    //wrong handling, this function is used for register functions
    //that called before exit use _initterm functions.

    //dllReleaseAll( );
    //return TRUE;
  }

  _onexit_t dll_onexit(_onexit_t func)
  {
    not_implement("msvcrt.dll fake function dll_onexit() called\n");

    // register to dll unload list
    // return func if succsesfully added to the dll unload list
    return NULL;
  }

  int dllputs(const char* szLine)
  {
    if (!szLine[0]) return EOF;
    if (szLine[strlen(szLine) - 1] != '\n')
      CLog::Log(LOGDEBUG,"  msg: %s", szLine);
    else
      CLog::Log(LOGDEBUG,"  msg: %s\n", szLine);

    // return a non negative value
    return 0;
  }

  int dllprintf(const char *format, ...)
  {
    va_list va;
    static char tmp[2048];
    va_start(va, format);
    _vsnprintf(tmp, 2048, format, va);
    va_end(va);
    tmp[2048 - 1] = 0;
    CLog::Log(LOGDEBUG, "  msg: %s", tmp);

    return strlen(tmp);
  }

  char *_fullpath(char *absPath, const char *relPath, size_t maxLength)
  {
    unsigned int len = strlen(relPath);
    if (len > maxLength && absPath != NULL) return NULL;

    // dll has to make sure it uses the correct path for now
    if (len > 1 && relPath[1] == ':')
    {
      if (absPath == NULL) absPath = dll_strdup(relPath);
      else
      {
        strncpy(absPath, relPath, maxLength);
        if (maxLength != 0)
          absPath[maxLength-1] = '\0';
      }
      return absPath;
    }
    if (!strncmp(relPath, "\\Device\\Cdrom0", 14))
    {
      // needed?
      if (absPath == NULL) absPath = strdup(relPath);
      else
      {
        strncpy(absPath, relPath, maxLength);
        if (maxLength != 0)
          absPath[maxLength-1] = '\0';
      }
      return absPath;
    }

    not_implement("msvcrt.dll incomplete function _fullpath(...) called\n");      //warning
    return NULL;
  }

  FILE* dll_popen(const char *command, const char *mode)
  {
    not_implement("msvcrt.dll fake function _popen(...) called\n"); //warning
    return NULL;
  }

  int dll_pclose(FILE *stream)
  {
    not_implement("msvcrt.dll fake function _pclose(...) called\n");        //warning
    return 0;
  }

  FILE* dll_acrt_iob_func(unsigned index)
  {
    return &_iob[index];
  }

  FILE* dll_fdopen(int fd, const char* mode)
  {
    if (g_emuFileWrapper.DescriptorIsEmulatedFile(fd))
    {
      not_implement("msvcrt.dll incomplete function _fdopen(...) called\n");
      // file is probably already open here ???
      // the only correct thing todo is to close and reopn the file ???
      // for now, just return its stream
      FILE* stream = g_emuFileWrapper.GetStreamByDescriptor(fd);
      return stream;
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return _fdopen(fd, mode);
    }

    not_implement("msvcrt.dll incomplete function _fdopen(...) called\n");
    return NULL;
  }

  int dll_open(const char* szFileName, int iMode)
  {
    char str[XBMC_MAX_PATH];
    int size = sizeof(str);
    // move to CFile classes
    if (strncmp(szFileName, "\\Device\\Cdrom0", 14) == 0)
    {
      // replace "\\Device\\Cdrom0" with "D:"
      strncpy(str, "D:", size);
      if (size)
      {
        str[size-1] = '\0';
        strncat(str, szFileName + 14, size - strlen(str));
      }
    }
    else
    {
      strncpy(str, szFileName, size);
      if (size)
        str[size-1] = '\0';
    }

    CFile* pFile = new CFile();
    bool bWrite = false;
    if ((iMode & O_RDWR) || (iMode & O_WRONLY))
      bWrite = true;
    bool bOverwrite=false;
    if ((iMode & _O_TRUNC) || (iMode & O_CREAT))
      bOverwrite = true;
    // currently always overwrites
    bool bResult;

    // We need to validate the path here as some calls from ie. libdvdnav
    // or the python DLLs have malformed slashes on Win32 & Xbox
    // (-> E:\test\VIDEO_TS/VIDEO_TS.BUP))
    if (bWrite)
      bResult = pFile->OpenForWrite(CUtil::ValidatePath(str, true), bOverwrite);
    else
      bResult = pFile->Open(CUtil::ValidatePath(str, true));

    if (bResult)
    {
      EmuFileObject* object = g_emuFileWrapper.RegisterFileObject(pFile);
      if (object == NULL)
      {
        pFile->Close();
        delete pFile;
        errno = EMFILE;
        return -1;
      }
      return g_emuFileWrapper.GetDescriptorByStream(&object->file_emu);
    }
    delete pFile;
    errno = bWrite ? EIO : ENOENT;
    return -1;
  }

  int dll_wopen(const wchar_t* szFileName, int iMode)
  {
    if (!szFileName)
      return -1;

    char name[XBMC_MAX_PATH];
    if (!WideCharToMultiByte(CP_UTF8, 0, szFileName, -1, name, sizeof(name), NULL, NULL))
      return -1;

    return dll_open(name, iMode);
  }

  int dll_get_osfhandle(int fd)
  {
    if (fd >= 0 && fd < FILE_WRAPPER_OFFSET)
      return _get_osfhandle(fd);

    errno = fd >= 0 && g_emuFileWrapper.GetFileXbmcByDescriptor(fd) ? ENOSYS : EBADF;
    return -1;
  }

  int dll_open_osfhandle(int handle, int flags)
  {
    if (handle == -1 || IS_STD_DESCRIPTOR(handle))
    {
      errno = EBADF;
      return -1;
    }

    return _open_osfhandle(handle, flags);
  }

  int dll_dup(int fd)
  {
    if (fd >= 0 && fd < FILE_WRAPPER_OFFSET)
      return _dup(fd);

    errno = fd >= 0 && g_emuFileWrapper.GetFileXbmcByDescriptor(fd) ? ENOSYS : EBADF;
    return -1;
  }

  int dll_dup2(int fd, int fd2)
  {
    if (fd < 0 || fd2 < 0)
    {
      errno = EBADF;
      return -1;
    }

    if (fd >= FILE_WRAPPER_OFFSET && !g_emuFileWrapper.GetFileXbmcByDescriptor(fd))
    {
      errno = EBADF;
      return -1;
    }

    if (fd2 >= FILE_WRAPPER_OFFSET && !g_emuFileWrapper.GetFileXbmcByDescriptor(fd2))
    {
      errno = EBADF;
      return -1;
    }

    // _dup2 unlocks both descriptors even when they are identical.
    if (fd == fd2)
    {
      if (IS_STD_DESCRIPTOR(fd) || fd >= FILE_WRAPPER_OFFSET)
        return 0;

      return _get_osfhandle(fd) == -1 ? -1 : 0;
    }

    // Xodi handles standard streams and virtual files outside the CRT.
    if (IS_STD_DESCRIPTOR(fd) || IS_STD_DESCRIPTOR(fd2) ||
        fd >= FILE_WRAPPER_OFFSET || fd2 >= FILE_WRAPPER_OFFSET)
    {
      errno = ENOSYS;
      return -1;
    }

    return _dup2(fd, fd2);
  }

  FILE* dll_freopen(const char *path, const char *mode, FILE *stream)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
    {
      dll_fclose(stream);
      return dll_fopen(path, mode);
    }
    else if (!IS_STD_STREAM(stream))
    {
      // Translate the path
      return freopen(CSpecialProtocol::TranslatePath(path).c_str(), mode, stream);
    }

    // error
    // close stream and return NULL
    dll_fclose(stream);
    return NULL;
  }


  int dll_read(int fd, void* buffer, unsigned int uiSize)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
       return pFile->Read(buffer, uiSize);
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return read(fd, buffer, uiSize);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dll_write(int fd, const void* buffer, unsigned int uiSize)
  {
    if (IS_STDOUT_DESCRIPTOR(fd) || IS_STDERR_DESCRIPTOR(fd))
    {
      if (uiSize == 0)
        return 0;

      if (!buffer || uiSize > INT_MAX)
      {
        errno = EINVAL;
        return -1;
      }

      FILE* stream = IS_STDOUT_DESCRIPTOR(fd) ? stdout : stderr;
      return static_cast<int>(dll_fwrite(buffer, 1, uiSize, stream));
    }

    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
       return pFile->Write(buffer, uiSize);
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return write(fd, buffer, uiSize);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dll_close(int fd)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
      g_emuFileWrapper.UnRegisterFileObjectByDescriptor(fd);

      pFile->Close();
      delete pFile;
      return 0;
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return close(fd);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dll_chsize(int fd, long size)
  {
    if (fd < 0 || IS_STD_DESCRIPTOR(fd))
    {
      errno = EBADF;
      return -1;
    }

    if (size < 0)
    {
      errno = EINVAL;
      return -1;
    }

    if (!g_emuFileWrapper.DescriptorIsEmulatedFile(fd))
      return _chsize(fd, size);

    // A closed slot in the emulated range must never reach the native CRT.
    CFile* file = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (!file)
    {
      errno = EBADF;
      return -1;
    }

    errno = 0;
    int result = file->Truncate(size);
    if (result < 0 && !errno)
      errno = EIO;
    return result;
  }

  int dll_chsize_s(int fd, __int64 size)
  {
    if (size < 0 || size > LONG_MAX)
    {
      errno = size < 0 ? EINVAL : EFBIG;
      return errno;
    }

    errno = 0;
    if (dll_chsize(fd, (long)size) == 0)
      return 0;
    if (!errno)
      errno = EIO;
    return errno;
  }

  __int64 dll_lseeki64(int fd, __int64 lPos, int iWhence)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
      lPos = pFile->Seek(lPos, iWhence);
      return lPos;
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      // not supported: return lseeki64(fd, lPos, iWhence);
      CLog::Log(LOGWARNING, "msvcrt.dll: dll_lseeki64 called, TODO: add 'int64 -> long' type checking");      //warning
      return (__int64)lseek(fd, (long)lPos, iWhence);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return (__int64)-1;
  }

  long dll_lseek(int fd, long lPos, int iWhence)
  {
    if (g_emuFileWrapper.DescriptorIsEmulatedFile(fd))
    {
      return (long)dll_lseeki64(fd, (__int64)lPos, iWhence);
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return lseek(fd, lPos, iWhence);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  void dll_rewind(FILE* stream)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
    {
      dll_fseek(stream, 0, SEEK_SET);
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, let the operating system handle it
      rewind(stream);
    }
    else
    {
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    }
  }

  //---------------------------------------------------------------------------------------------------------
  int dll_fclose(FILE * stream)
  {
    int fd = g_emuFileWrapper.GetDescriptorByStream(stream);
    if (fd >= 0)
    {
      return dll_close(fd);
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, let the operating system handle it
      return fclose(stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EOF;
  }

  // should be moved to CFile classes
  intptr_t dll_findfirst(const char *file, struct _finddata_t *data)
  {
    char str[XBMC_MAX_PATH];
    int size = sizeof(str);
    CURL url(CSpecialProtocol::TranslatePath(file));
    if (url.IsLocal())
    {
      // move to CFile classes
      if (strncmp(file, "\\Device\\Cdrom0", 14) == 0)
      {
        // replace "\\Device\\Cdrom0" with "D:"
        strncpy(str, "D:", size);
        if (size)
        {
          str[size - 1] = '\0';
          strncat(str, file + 14, size - strlen(str));
        }
      }
      else
      {
        strncpy(str, file, size);
        if (size)
          str[size - 1] = '\0';
      }

      // Make sure the slashes are correct & translate the path
      return _findfirst(CUtil::ValidatePath(CSpecialProtocol::TranslatePath(str), true).c_str(), data);
    }
    // non-local files. handle through IDirectory-class - only supports '*.bah' or '*.*'
    std::string strMask;
    if (url.GetFileName().find("*.*") != string::npos)
    {
      std::string strReplaced = url.GetFileName();
      StringUtils::Replace(strReplaced, "*.*","");
      url.SetFileName(strReplaced);
    }
    else if (url.GetFileName().find("*.") != string::npos)
    {
      strMask = URIUtils::GetExtension(url.GetFileName());
      url.SetFileName(url.GetFileName().substr(0, url.GetFileName().find("*.")));
    }
    int iDirSlot=0; // locate next free directory
    while ((vecDirsOpen[iDirSlot].Directory) && (iDirSlot<MAX_OPEN_DIRS)) iDirSlot++;
    if (iDirSlot > MAX_OPEN_DIRS)
      return 0xFFFF; // no free slots
    if (url.IsProtocol("filereader"))
    {
      CURL url2(url.GetFileName());
      url = url2;
    }
    std::string fName = url.GetFileName();
    url.SetFileName("");
    std::string strURL = url.Get();
    bVecDirsInited = true;
    vecDirsOpen[iDirSlot].items.Clear();
    vecDirsOpen[iDirSlot].Directory = CDirectoryFactory::Create(url);
    vecDirsOpen[iDirSlot].Directory->SetMask(strMask);
    vecDirsOpen[iDirSlot].Directory->GetDirectory(CURL(strURL+fName),vecDirsOpen[iDirSlot].items);
    if (vecDirsOpen[iDirSlot].items.Size())
    {
      int size = sizeof(data->name);
      strncpy(data->name,vecDirsOpen[iDirSlot].items[0]->GetLabel().c_str(), size);
      if (size)
        data->name[size - 1] = '\0';
      data->size = static_cast<_fsize_t>(vecDirsOpen[iDirSlot].items[0]->m_dwSize);
      data->time_write = iDirSlot; // save for later lookups
      data->time_access = 0;
      delete vecDirsOpen[iDirSlot].Directory;
      vecDirsOpen[iDirSlot].Directory = NULL;
      return NULL;
    }
    delete vecDirsOpen[iDirSlot].Directory;
    vecDirsOpen[iDirSlot].Directory = NULL;
    return 0xFFFF; // whatever != NULL
  }

  // should be moved to CFile classes
  int dll_findnext(intptr_t f, _finddata_t* data)
  {
    if ((data->time_write < 0) || (data->time_write > MAX_OPEN_DIRS)) // assume not one of our's
      return _findnext(f, data); // local dir

    // we have a valid data struture. get next item!
    int iItem=data->time_access;
    if (iItem+1 < vecDirsOpen[data->time_write].items.Size()) // we have a winner!
    {
      int size = sizeof(data->name);
      strncpy(data->name,vecDirsOpen[data->time_write].items[iItem+1]->GetLabel().c_str(), size);
      if (size)
        data->name[size - 1] = '\0';
      data->size = static_cast<_fsize_t>(vecDirsOpen[data->time_write].items[iItem+1]->m_dwSize);
      data->time_access++;
      return 0;
    }

    vecDirsOpen[data->time_write].items.Clear();
    return -1;
  }

  int dll_findclose(intptr_t handle)
  {
    not_implement("msvcrt.dll fake function dll_findclose() called\n");
    return 0;
  }

  char* dll_fgets(char* pszString, int num ,FILE * stream)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
    {
      if (!pszString || num <= 0)
        return NULL;

      if (file->pushbackCount || num == 1)
      {
        int i = 0;
        while (i < num - 1)
        {
          int c = dll_fgetc(stream);
          if (c == EOF)
            break;
          pszString[i++] = static_cast<char>(c);
          if (c == '\n')
            break;
        }
        pszString[i] = '\0';
        return pszString;
      }

      CFile* pFile = file->file_xbmc;
      if (pFile->GetPosition() >= pFile->GetLength())
        return NULL;
      if (pFile->ReadString(pszString, num))
        return pszString;
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return fgets(pszString, num, stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return NULL;
  }

  int dll_feof(FILE * stream)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
    {
      CFile* pFile = file->file_xbmc;
      return !file->pushbackCount && pFile->GetPosition() >= pFile->GetLength();
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return feof(stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return 1; // eof by default
  }

  int dll_fread(void * buffer, size_t size, size_t count, FILE * stream)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
    {
      if (!buffer || !size || !count || count > INT_MAX / size)
        return 0;

      unsigned char* dest = static_cast<unsigned char*>(buffer);
      const size_t bytes = size * count;
      size_t done = 0;
      while (done < bytes && file->pushbackCount)
        dest[done++] = file->pushback[--file->pushbackCount];
      if (done < bytes)
      {
        const ssize_t n = file->file_xbmc->Read(dest + done, bytes - done);
        if (n > 0)
          done += n;
      }
      return static_cast<int>(done / size);
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, let the operating system handle it
      return fread(buffer, size, count, stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dll_fgetc(FILE* stream)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
    {
      // it is a emulated file
      unsigned char buf;

      if (dll_fread(&buf, 1, 1, stream) <= 0)
        return EOF;

      return (int)buf;
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return getc(stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EOF;
  }

  int dll_getc(FILE* stream)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
    {
      // This routine is normally implemented as a macro with the same result as fgetc().
      return dll_fgetc(stream);
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return getc(stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EOF;
  }

  FILE* dll_fopen(const char* filename, const char* mode)
  {
    FILE* file = NULL;

    int iMode = O_BINARY;
    if (strstr(mode, "r+"))
      iMode |= O_RDWR;
    else if (strchr(mode, 'r'))
      iMode |= _O_RDONLY;
    if (strstr(mode, "w+"))
      iMode |= O_RDWR | _O_TRUNC;
    else if (strchr(mode, 'w'))
      iMode |= _O_WRONLY  | O_CREAT;

    int fd = dll_open(filename, iMode);
    if (fd >= 0)
    {
      file = g_emuFileWrapper.GetStreamByDescriptor(fd);;
    }

    return file;
  }

  FILE* dll_wfopen(const wchar_t* filename, const wchar_t* mode)
  {
    if (!filename || !mode || !*mode)
      return NULL;

    char cmode[10];
    if (!WideCharToMultiByte(CP_UTF8, 0, mode, -1, cmode, sizeof(cmode), NULL, NULL))
      return NULL;

    char name[XBMC_MAX_PATH];
    if (!WideCharToMultiByte(CP_UTF8, 0, filename, -1, name, sizeof(name), NULL, NULL))
      return NULL;

    return dll_fopen(name, cmode);
  }

  int dll_putc(int c, FILE *stream)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream) || IS_STD_STREAM(stream))
    {
      return dll_fputc(c, stream);
    }
    else
    {
      return putc(c, stream);
    }
    return EOF;
  }

  int dll_putchar(int c)
  {
    return dll_putc(c, stdout);
  }

  int dll_fputc(int character, FILE* stream)
  {
    if (IS_STDOUT_STREAM(stream) || IS_STDERR_STREAM(stream))
    {
      char tmp[2] = { (char)character, 0 };
      dllputs(tmp);
      return character;
    }
    else
    {
      if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
      {
        int fd = g_emuFileWrapper.GetDescriptorByStream(stream);
        if (fd >= 0)
        {
          int iItemsWritten = dll_write(fd, (char* )&character, 1);
          if (iItemsWritten == 1)
            return character;
        }
      }
      else if (!IS_STD_STREAM(stream))
      {
        // it might be something else than a file, or the file is not emulated
        // let the operating system handle it
        return fputc(character, stream);
      }
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EOF;
  }

  int dll_fputs(const char * szLine, FILE* stream)
  {
    if (IS_STDOUT_STREAM(stream) || IS_STDERR_STREAM(stream))
    {
      dllputs(szLine);
      return 0;
    }
    else
    {
      if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
      {
        int fd = g_emuFileWrapper.GetDescriptorByStream(stream);
        if (fd >= 0)
        {
          int iItemsWritten = dll_write(fd, &szLine, strlen(szLine));
          if (iItemsWritten != -1 )
            return 1;
        }
      }
      else if (!IS_STD_STREAM(stream))
      {
        // it might be something else than a file, or the file is not emulated
        // let the operating system handle it
        return fputs(szLine, stream);
      }
    }

    OutputDebugString(szLine);
    OutputDebugString("\n");
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EOF;
  }

  // The descriptor stays ahead of the stream until the pushed bytes are read
  // or a successful seek discards them.
  static int SeekStream(EmuFileObject* file, __int64 offset, int origin)
  {
    if (origin == SEEK_CUR)
      offset -= file->pushbackCount;
    if (file->file_xbmc->Seek(offset, origin) < 0)
      return -1;
    file->pushbackCount = 0;
    return 0;
  }

  int dll_fseek(FILE* stream, long offset, int origin)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
      return SeekStream(file, offset, origin);
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return fseeko64(stream, offset, origin);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dll_ungetc(int c, FILE* stream)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
    {
      if (c == EOF || file->pushbackCount == sizeof(file->pushback))
        return EOF;

      const unsigned char value = static_cast<unsigned char>(c);
      file->pushback[file->pushbackCount++] = value;
      return value;
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return ungetc(c, stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EOF;
  }

  long dll_ftell(FILE *stream)
  {
    return (long)dll_ftell64(stream);
  }

  off64_t dll_ftell64(FILE *stream)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
    {
      const off64_t pos = file->file_xbmc->GetPosition();
      return pos < file->pushbackCount ? -1 : pos - file->pushbackCount;
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return ftello64(stream);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  long dll_tell(int fd)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
       return (long)pFile->GetPosition();
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return tell(fd);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  __int64 dll_telli64(int fd)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
       return (__int64)pFile->GetPosition();
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      // not supported return telli64(fd);
      CLog::Log(LOGWARNING, "msvcrt.dll: dll_telli64 called, TODO: add 'int64 -> long' type checking");      //warning
      return (__int64)tell(fd);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  size_t dll_fwrite(const void * buffer, size_t size, size_t count, FILE* stream)
  {
    if (IS_STDOUT_STREAM(stream) || IS_STDERR_STREAM(stream))
    {
      char* buf = (char*)malloc(size * count + 1);
      if (buf)
      {
        memcpy(buf, buffer, size * count);
        buf[size * count] = 0; // string termination

        CLog::Log(LOGDEBUG, "%s", buf);

        free(buf);
        return count;
      }
    }
    else
    {
      int fd = g_emuFileWrapper.GetDescriptorByStream(stream);
      if (fd >= 0)
      {
        int iItemsWritten = dll_write(fd, buffer, count * size);
        if (iItemsWritten >= 0)
        {
          iItemsWritten /= size;
          return iItemsWritten;
        }
      }
      else if (!IS_STD_STREAM(stream))
      {
        // it might be something else than a file, or the file is not emulated
        // let the operating system handle it
        return fwrite(buffer, size, count, stream);
      }
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dll_fflush(FILE* stream)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByStream(stream);
    if (pFile != NULL)
    {
      pFile->Flush();
      return 0;
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return fflush(stream);
    }

    // std stream, no need to flush
    return 0;
  }

  int dll_ferror(FILE* stream)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByStream(stream);
    if (pFile != NULL)
    {
      // unimplemented
      return 0;
    }
    else if (IS_STD_STREAM(stream))
      return 0;
    else
      return ferror(stream);

    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return -1;
  }

  int dllvprintf(const char *format, va_list va)
  {
    std::string buffer = StringUtils::FormatV(format, va);
    CLog::Log(LOGDEBUG, "  msg: %s", buffer.c_str());
    return buffer.length();
  }

  int dll_vfprintf(FILE *stream, const char *format, va_list va)
  {
    static char tmp[2048];

    if (_vsnprintf(tmp, 2048, format, va) == -1)
    {
      CLog::Log(LOGWARNING, "dll_vfprintf: Data lost due to undersized buffer");
    }
    tmp[2048 - 1] = 0;

    if (IS_STDOUT_STREAM(stream) || IS_STDERR_STREAM(stream))
    {
      CLog::Log(LOGINFO, "  msg: %s", tmp);
      return strlen(tmp);
    }
    else
    {
      CFile* pFile = g_emuFileWrapper.GetFileXbmcByStream(stream);
      if (pFile != NULL)
      {
        int len = strlen(tmp);
        // replace all '\n' occurences with '\r\n'...
        char tmp2[2048];
        int j = 0;
        for (int i = 0; i < len; i++)
        {
          if (j == 2047)
          { // out of space
            if (i != len-1)
              CLog::Log(LOGWARNING, "dll_fprintf: Data lost due to undersized buffer");
            break;
          }
          if (tmp[i] == '\n' && ((i > 0 && tmp[i-1] != '\r') || i == 0) && j < 2047 - 2)
          { // need to add a \r
            tmp2[j++] = '\r';
            tmp2[j++] = '\n';
          }
          else
          { // just add the character as-is
            tmp2[j++] = tmp[i];
          }
        }
        // terminate string
        tmp2[j] = 0;
        len = strlen(tmp2);
        pFile->Write(tmp2, len);
        return len;
      }
      else if (!IS_STD_STREAM(stream))
      {
        // it might be something else than a file, or the file is not emulated
        // let the operating system handle it
        return vfprintf(stream, format, va);
      }
    }

    OutputDebugString(tmp);
    OutputDebugString("\n");
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return strlen(tmp);
  }

  int dll_fprintf(FILE* stream, const char* format, ...)
  {
    int res;
    va_list va;
    va_start(va, format);
    res = dll_vfprintf(stream, format, va);
    va_end(va);
    return res;
  }

  int dll_fgetpos(FILE* stream, fpos_t* pos)
  {
    fpos64_t tmpPos;
    int ret = dll_fgetpos64(stream, &tmpPos);
    if (ret != 0)
      return ret;
#if !defined(_LINUX) || defined(__APPLE__)
    *pos = (fpos_t)tmpPos;
#else
    pos->__pos = (off_t)tmpPos.__pos;
#endif
    return 0;
  }

  int dll_fgetpos64(FILE *stream, fpos64_t *pos)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
    {
      *pos = dll_ftell64(stream);
      return *pos == -1 ? EINVAL : 0;
    }
    else if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return fgetpos(stream, pos);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EINVAL;
  }

  int dll_fsetpos(FILE* stream, const fpos_t* pos)
  {
    EmuFileObject* file = g_emuFileWrapper.GetFileObjectByStream(stream);
    if (file != NULL)
      return SeekStream(file, *pos, SEEK_SET) == 0 ? 0 : EINVAL;

    if (!IS_STD_STREAM(stream))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return fsetpos(stream, (fpos_t*)pos);
    }
    CLog::Log(LOGERROR, "%s emulated function failed",  __FUNCTION__);
    return EINVAL;
  }

  int dll_fileno(FILE* stream)
  {
    int fd = g_emuFileWrapper.GetDescriptorByStream(stream);
    if (fd >= 0)
    {
      return fd;
    }
    else if (IS_STDIN_STREAM(stream))
    {
      return 0;
    }
    else if (IS_STDOUT_STREAM(stream))
    {
      return 1;
    }
    else if (IS_STDERR_STREAM(stream))
    {
      return 2;
    }
    else
    {
      return fileno(stream);
    }

    return -1;
  }

  int dll_isatty(int fd)
  {
    if (fd < 0 || IS_STD_DESCRIPTOR(fd) || g_emuFileWrapper.DescriptorIsEmulatedFile(fd))
      return 0;

    return _isatty(fd);
  }

  void dll_clearerr(FILE* stream)
  {
    if (g_emuFileWrapper.StreamIsEmulatedFile(stream))
    {
      // not implemented
    }
    else if (!IS_STD_STREAM(stream))
    {
      return clearerr(stream);
    }
  }

  char* dll_strdup( const char* str)
  {
    char* pdup;
    pdup = strdup(str);
    return pdup;
  }


  //Critical Section has been fixed in EMUkernel32.cpp

  int dll_initterm(PFV * start, PFV * end)        //pncrt.dll
  {
    PFV * temp;
    for (temp = start; temp < end; temp ++)
      if (*temp)
        (*temp)(); //call initial function table.
    return 0;
  }

  HANDLE dll_beginthreadex(LPSECURITY_ATTRIBUTES lpThreadAttributes, DWORD dwStackSize,
                           LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags,
                           LPDWORD lpThreadId)
  {
    return dllCreateThread(lpThreadAttributes, dwStackSize, lpStartAddress, lpParameter, dwCreationFlags, lpThreadId);
  }

  void dll_endthreadex(DWORD dwRetval)
  {
    ExitThread(dwRetval);
  }

  //SLOW CODE SHOULD BE REVISED
  int dll_stat(const char *path, struct _stat *buffer)
  {
    //stating a root, for example C:\\, failes on the xbox
    if (emu_is_root_drive(path))
    {
        buffer->st_dev = 4294967280;
        buffer->st_ino = 0;
        buffer->st_mode = 16895;
        buffer->st_nlink = 1;
        buffer->st_uid = 0;
        buffer->st_gid = 0;
        buffer->st_rdev = 4294967280;
        buffer->st_size = 0;
        buffer->st_atime = 1000000000;
        buffer->st_mtime = 1000000000;
        buffer->st_ctime = 1000000000;
        return 0;
    }

    if (!strnicmp(path, "shout://", 8)) // don't stat shoutcast
      return -1;
    if (!strnicmp(path, "http://", 7)
    ||  !strnicmp(path, "https://", 8)) // don't stat http
      return -1;
    if (!strnicmp(path, "mms://", 6)) // don't stat mms
      return -1;

#ifndef _LINUX
    // check for remaining letter drives
    if (path && isalpha(path[0]) && path[1] == ':' && ( strlen(path) == 2 || strlen(path) == 3 ) )
#else
    if (!_stricmp(path, "D:") || !_stricmp(path, "D:\\"))
#endif
    {
      buffer->st_mode = S_IFDIR;
      return 0;
    }
    if (!stricmp(path, "\\Device\\Cdrom0") || !stricmp(path, "\\Device\\Cdrom0\\"))
    {
      buffer->st_mode = _S_IFDIR;
      return 0;
    }

    struct __stat64 tStat;
    if (CFile::Stat(path, &tStat) == 0)
    {
      CUtil::Stat64ToStat(buffer, &tStat);
      return 0;
    }
    // errno is set by file.Stat(...)
    return -1;
  }

  int dll_wstat(const wchar_t *path, struct _stat *buffer)
  {
    DWORD ret;
    char* path2;

    ret = WideCharToMultiByte(65001, 0x0, path, -1, NULL, 0, NULL, NULL);
    path2 = (char*)malloc(ret);
    ret = WideCharToMultiByte(65001, 0x0, path, -1, path2, ret, NULL, NULL);

    ret = dll_stat(path2, buffer);

    free(path2);
    return ret;
  }

  int dll_stati64(const char *path, struct _stati64 *buffer)
  {
    struct __stat64 a;
    if(dll_stat64(path, &a) == 0)
    {
      CUtil::Stat64ToStatI64(buffer, &a);
      return 0;
    }
    return -1;
  }

  int dll_stat64(const char *path, struct __stat64 *buffer)
  {
    //stating a root, for example C:\\, failes on the xbox
    if (emu_is_root_drive(path))
    {
        buffer->st_dev = 4294967280;
        buffer->st_ino = 0;
        buffer->st_mode = 16895;
        buffer->st_nlink = 1;
        buffer->st_uid = 0;
        buffer->st_gid = 0;
        buffer->st_rdev = 4294967280;
        buffer->st_size = 0;
        buffer->st_atime = 1000000000;
        buffer->st_mtime = 1000000000;
        buffer->st_ctime = 1000000000;
        return 0;
    }

    if (!strnicmp(path, "shout://", 8)) // don't stat shoutcast
      return -1;
    if (!strnicmp(path, "http://", 7)
    ||  !strnicmp(path, "https://", 8)) // don't stat http
      return -1;
    if (!strnicmp(path, "mms://", 6)) // don't stat mms
      return -1;

#ifndef _LINUX
    // check for remaining letter drives
    if (path && isalpha(path[0]) && path[1] == ':' && ( strlen(path) == 2 || strlen(path) == 3 ) )
#else
    if (!_stricmp(path, "D:") || !_stricmp(path, "D:\\"))
#endif
    {
      buffer->st_mode = _S_IFDIR;
      return 0;
    }
    if (!stricmp(path, "\\Device\\Cdrom0") || !stricmp(path, "\\Device\\Cdrom0\\"))
    {
      buffer->st_mode = _S_IFDIR;
      return 0;
    }

    return CFile::Stat(path, buffer);
  }


  int dll_fstat(int fd, struct stat* buffer)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
      CLog::Log(LOGINFO, "Stating open file");

      __int64 size = pFile->GetLength();
      if (size <= LONG_MAX)
        buffer->st_size = (_off_t)size;
      else
      {
        buffer->st_size = 0;
        CLog::Log(LOGWARNING, "WARNING: File is larger than 32bit stat can handle, file size will be reported as 0 bytes");
      }
      buffer->st_mode = _S_IFREG;

      return 0;
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      return fstat(fd, buffer);
    }

    // fstat on stdin, stdout or stderr should fail
    // this is what python expects
    return -1;
  }

  int dll_fstati64(int fd, struct _stati64 *buffer)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
      CLog::Log(LOGINFO, "Stating open file");

      buffer->st_size = pFile->GetLength();
      buffer->st_mode = _S_IFREG;
      return 0;
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      CLog::Log(LOGWARNING, "msvcrt.dll: dll_fstati64 called, TODO: add 'int64 <-> long' type checking");      //warning
      // need to use fstat and convert everything
      struct stat temp;
      int res = fstat(fd, &temp);
      if (res == 0)
      {
        CUtil::StatToStatI64(buffer, &temp);
      }
      return res;
    }

    // fstat on stdin, stdout or stderr should fail
    // this is what python expects
    return -1;
  }

  int dll_setmode ( int handle, int mode )
  {
    not_implement("msvcrt.dll fake function dll_setmode() called\n");
    return -1;
  }

  void dllperror(const char* s)
  {
    if (s)
    {
      CLog::Log(LOGERROR, "perror: %s", s);
    }
  }

  char* dllstrerror(int iErr)
  {
    static char szError[32];
    sprintf(szError, "err:%i", iErr);
    return (char*)szError;
  }

  int dll_mkdir(const char* dir)
  {
    if (!dir) return -1;
    // Make sure the slashes are correct & translate the path
    return mkdir( CUtil::ValidatePath(CSpecialProtocol::TranslatePath(dir), true).c_str() );
  }

  char* dll_getcwd(char *buffer, int maxlen)
  {
    not_implement("msvcrt.dll fake function dll_getcwd() called\n");
    return strcpy(buffer, "Q:\\");
  }

  wchar_t* dll_wgetcwd(wchar_t *buffer, int maxlen)
  {
    not_implement("msvcrt.dll fake function dll_wgetcwd() called\n");
    return wcscpy(buffer, L"Q:\\");
  }

  int dll_putenv(const char* envstring)
  {
    bool added = false;

    if (envstring != NULL)
    {
      const char *value_start = strchr(envstring, '=');

      if (value_start != NULL)
      {
        char var[64];
        int size = strlen(envstring) + 1;
        char *value = (char*)malloc(size);

        if (!value)
          return -1;
        value[0] = 0;

        memcpy(var, envstring, value_start - envstring);
        var[value_start - envstring] = 0;
        strupr(var);

        strncpy(value, value_start + 1, size);
        if (size)
          value[size - 1] = '\0';

        {
          CSingleLock lock(dll_cs_environ);

          char** free_position = NULL;
          for (int i = 0; i < EMU_MAX_ENVIRONMENT_ITEMS && free_position == NULL; i++)
          {
            if (dll__environ[i] != NULL)
            {
              // we only support overwriting the old values
              if (strnicmp(dll__environ[i], var, strlen(var)) == 0)
              {
                // free it first
                free(dll__environ[i]);
                dll__environ[i] = NULL;
                free_position = &dll__environ[i];
              }
            }
            else
            {
              free_position = &dll__environ[i];
            }
          }

          if (free_position != NULL)
          {
            // free position, copy value
            size = strlen(var) + strlen(value) + 2;
            *free_position = (char*)malloc(size); // for '=' and 0 termination
            if ((*free_position))
            {
              strncpy(*free_position, var, size);
              (*free_position)[size - 1] = '\0';
              strncat(*free_position, "=", size - strlen(*free_position));
              strncat(*free_position, value, size - strlen(*free_position));
              added = true;
            }
          }

        }

        free(value);
      }
    }

    return added ? 0 : -1;
  }

  int dll_wputenv(const wchar_t* envstring)
  {
    if (!envstring)
      return -1;

    DWORD ret;
    char* value;

    ret = WideCharToMultiByte(65001, 0x0, envstring, -1, NULL, 0, NULL, NULL);
    value = (char*)malloc(ret);
    ret = WideCharToMultiByte(65001, 0x0, envstring, -1, value, ret, NULL, NULL);

    int result = dll_putenv(value);
    free(value);
    return result;
  }

#ifdef _XBOX
  char *getenv(const char *s)
  {
    // some libs in the solution linked to getenv which was exported in python.lib
    // now python is in a dll this needs the be fixed, or not
    CLog::Log(LOGWARNING, "old getenv from python.lib called, library check needed");
    return NULL;
  }
#endif

  char* dll_getenv(const char* szKey)
  {
    char* value = NULL;

    {
      CSingleLock lock(dll_cs_environ);

      update_emu_environ();//apply any changes

      for (int i = 0; i < EMU_MAX_ENVIRONMENT_ITEMS && value == NULL; i++)
      {
        if (dll__environ[i])
        {
          if (strnicmp(dll__environ[i], szKey, strlen(szKey)) == 0)
          {
            // found it
            value = dll__environ[i] + strlen(szKey) + 1;
          }
        }
      }
    }

    if (value != NULL)
    {
      return value;
    }

    return NULL;
  }

  wchar_t* dll__wgetenv(const wchar_t* szKey)
  {
    wchar_t* value = NULL;

    DWORD ret;
    char* szKey2;
    char* value2 = NULL;

    ret = WideCharToMultiByte(65001, 0x0, szKey, -1, NULL, 0, NULL, NULL);
    szKey2 = (char*)malloc(ret);
    ret = WideCharToMultiByte(65001, 0x0, szKey, -1, szKey2, ret, NULL, NULL);

    value2 = dll_getenv(szKey2);
    if (value2 != NULL)
    {
      ret = MultiByteToWideChar(65001, 0x0, value2, -1, NULL, 0);
      value = (wchar_t*)malloc(ret * sizeof(wchar_t));
      ret = MultiByteToWideChar(65001, 0x0, value2, -1, value, ret);

      free(szKey2);
      return value;
    }

    free(szKey2);
    return NULL;
  }

  int dll_ctype(int i)
  {
    not_implement("msvcrt.dll fake function dll_ctype() called\n");
    return 0;
  }

  int dll_system(const char *command)
  {
    not_implement("msvcrt.dll fake function dll_system() called\n");
    return 0; //system(command);
  }

  void (__cdecl * dll_signal(int sig, void (__cdecl *func)(int)))(int)
  {
    // the xbox has a NSIG of 23 (+1), problem is when calling signal with
    // one of the signals below the xbox wil crash. Just return SIG_ERR
    if (sig == SIGILL || sig == SIGFPE || sig == SIGSEGV) return SIG_ERR;

    return signal(sig, func);
  }

  int dll_getpid()
  {
    return 1;
  }

  int dll__commit(int fd)
  {
    CFile* pFile = g_emuFileWrapper.GetFileXbmcByDescriptor(fd);
    if (pFile != NULL)
    {
      pFile->Flush();
      return 0;
    }
    else if (!IS_STD_DESCRIPTOR(fd))
    {
      // it might be something else than a file, or the file is not emulated
      // let the operating system handle it
      return _commit(fd);
    }

    // std stream, no need to flush
    return 0;
  }

  char*** dll___p__environ()
  {
    static char*** t = (char***)&dll__environ;
    return (char***)&t;
  }

  int dll_setvbuf(FILE *stream, char *buf, int type, size_t size)
  {
    CLog::Log(LOGWARNING, "%s - May not be implemented correctly",
              __FUNCTION__);
    return 0;
  }

  double dll_CIatan2(double y, double x)
  {
    return atan2(y, x);
  }
}


