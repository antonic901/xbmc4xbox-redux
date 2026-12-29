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
 
#include "dll_tracker_file.h"
#include "dll_tracker.h"
#include "DllLoader.h"
#include "threads/SingleLock.h"
#include "utils/log.h"

#include "exports/emu_msvcrt.h"
#include <io.h>

extern "C" void tracker_file_track(uintptr_t caller, unsigned handle, TrackedFileType type, const char* sFile)
{
  DllTrackInfo* pInfo = tracker_get_dlltrackinfo(caller);
  if (pInfo)
  {
    CSingleLock lock(g_trackerLock);
    TrackedFile* file = new TrackedFile;
    file->handle = handle;
    file->type = type;
    file->name = strdup(sFile);
    pInfo->fileList.push_back(file);
  }
}

static bool RemoveTrackedFile(DllTrackInfo* pInfo, unsigned handle, TrackedFileType type)
{
  for (FileListIter it = pInfo->fileList.begin(); it != pInfo->fileList.end(); ++it)
  {
    TrackedFile* file = *it;
    if (file->handle == handle && file->type == type)
    {
      free(file->name);
      delete file;
      pInfo->fileList.erase(it);
      return true;
    }
  }
  return false;
}

extern "C" void tracker_file_free(uintptr_t caller, unsigned handle, TrackedFileType type)
{
  DllTrackInfo* pInfo = tracker_get_dlltrackinfo(caller);
  if (pInfo)
  {
    CSingleLock lock(g_trackerLock);
    if (RemoveTrackedFile(pInfo, handle, type))
      return;
  }
  CLog::Log(LOGWARNING, "unable to remove tracked file from tracker");
}

extern "C" void tracker_file_free_all(DllTrackInfo* pInfo)
{
  if (!pInfo->fileList.empty())
  {
    CSingleLock lock(g_trackerLock);
    TrackedFile* file;
    CLog::Log(LOGDEBUG, "%s: Detected open files: %"PRIdS"", pInfo->pDll->GetFileName(), pInfo->fileList.size());
    for (FileListIter it = pInfo->fileList.begin(); it != pInfo->fileList.end(); ++it)
    {
      file = *it;
      CLog::Log(LOGDEBUG, "%s", file->name);
      free(file->name);
      
      if (file->type == FILE_XBMC_OPEN) dll_close(file->handle);
      else if (file->type == FILE_XBMC_FOPEN) dll_fclose((FILE*)file->handle);
      else if (file->type == FILE_OPEN) close(file->handle);
      else if (file->type == FILE_FOPEN) fclose((FILE*)file->handle);
      
      delete file;
    }
  }
  pInfo->fileList.erase(pInfo->fileList.begin(), pInfo->fileList.end());
}

extern "C"
{
  int track_open(const char* sFileName, int iMode)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();
    
    int fd = dll_open(sFileName, iMode);
    if (fd >= 0) tracker_file_track(loc, fd, FILE_XBMC_OPEN, sFileName);
    return fd;
  }

  int __cdecl track_wopen(const wchar_t* sFileName, int iMode)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();

    int fd = dll_wopen(sFileName, iMode);
    if (fd >= 0) tracker_file_track(loc, fd, FILE_XBMC_OPEN, "_wopen");
    return fd;
  }

  int track_open_osfhandle(intptr_t handle, int flags)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();

    int fd = dll_open_osfhandle(handle, flags);
    if (fd >= 0) tracker_file_track(loc, fd, FILE_XBMC_OPEN, "_open_osfhandle");
    return fd;
  }

  int track_dup(int fd)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();

    int duplicate = dll_dup(fd);
    if (duplicate >= 0) tracker_file_track(loc, duplicate, FILE_XBMC_OPEN, "_dup");
    return duplicate;
  }

  int track_dup2(int fd, int fd2)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();

    CSingleLock lock(g_trackerLock);
    int result = dll_dup2(fd, fd2);
    if (result != 0 || fd == fd2)
      return result;

    for (TrackedDllsIter it = g_trackedDlls.begin(); it != g_trackedDlls.end(); ++it)
    {
      if (RemoveTrackedFile(*it, fd2, FILE_XBMC_OPEN))
        break;
    }

    tracker_file_track(loc, fd2, FILE_XBMC_OPEN, "_dup2");
    return 0;
  }

  int track_close(int fd)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();
    
    tracker_file_free(loc, fd, FILE_XBMC_OPEN);
    return dll_close(fd);
  }

  FILE* track_fopen(const char* sFileName, const char* mode)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();
    
    FILE* fd = dll_fopen(sFileName, mode);
    if (fd) tracker_file_track(loc, (unsigned)fd, FILE_XBMC_FOPEN, sFileName);
    return fd;
  }
  
  FILE* track_wfopen(const wchar_t* sFileName, const wchar_t* mode)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();

    FILE* fd = dll_wfopen(sFileName, mode);
    if (fd) tracker_file_track(loc, (unsigned)fd, FILE_XBMC_FOPEN, "_wfopen");
    return fd;
  }

  int track_fclose(FILE* stream)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();
    
    tracker_file_free(loc, (unsigned)stream, FILE_XBMC_FOPEN);
    return dll_fclose(stream);
  }
  
  FILE* track_freopen(const char *path, const char *mode, FILE *stream)
  {
    uintptr_t loc = (uintptr_t)_ReturnAddress();
    
    tracker_file_free(loc, (unsigned)stream, FILE_XBMC_FOPEN);
    stream = dll_freopen(path, mode, stream);
    if (stream) tracker_file_track(loc, (unsigned)stream, FILE_XBMC_FOPEN, path);
    return stream;
  }

}
