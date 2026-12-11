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

#include "music/tags/OggTag.h"
#include "Util.h"
#include "utils/URIUtils.h"


using namespace MUSIC_INFO;

#if 0
//  From EMUmsvcrt.cpp to open a file for a dll
extern "C" FILE * dll_fopen (const char * filename, const char * mode);
#endif

COggTag::COggTag()
{

}

COggTag::~COggTag()
{
}

bool COggTag::Read(const std::string& strFile1)
{
#if 0
  if (!m_dll.Load())
    return false;

  CVorbisTag::Read(strFile1);

  std::string strFile=strFile1;
  int currentStream=0;

  m_musicInfoTag.SetURL(strFile);

  if (URIUtils::HasExtension(strFile, ".oggstream"))
  {
    std::string strFileName=URIUtils::GetFileName(strFile);
    int iStart=strFileName.rfind("-")+1;
    currentStream = atoi(strFileName.substr(iStart, strFileName.size()-iStart-10).c_str())-1;
    std::string strPath=strFile;
    strFile = URIUtils::GetDirectory(strPath);
    URIUtils::RemoveSlashAtEnd(strFile);   // we want the filename
  }

  //Use the emulated fopen() as its only used inside the dll
  FILE* file=dll_fopen (strFile.c_str(), "r");
  if (!file)
    return false;

  OggVorbis_File vf;
  //  open ogg file with decoder
  if (m_dll.ov_open(file, &vf, NULL, 0)!=0)
    return false;

  int iStreams=m_dll.ov_streams(&vf);
  if (iStreams>1)
  {
    if (currentStream > iStreams)
    {
      m_dll.ov_clear(&vf);
      return false;
    }
  }

  m_musicInfoTag.SetDuration((int)m_dll.ov_time_total(&vf, currentStream));

  vorbis_comment* pComments=m_dll.ov_comment(&vf, currentStream);
  if (pComments)
  {
    for (int i=0; i<pComments->comments; ++i)
    {
      std::string strEntry=pComments->user_comments[i];
      ParseTagEntry(strEntry);
    }
  }
  m_dll.ov_clear(&vf);
  return true;
#endif
  return false;
}

int COggTag::GetStreamCount(const std::string& strFile)
{
#if 0
  if (!m_dll.Load())
    return 0;

  FILE* file=dll_fopen (strFile.c_str(), "r");
  if (!file)
    return 0;

  OggVorbis_File vf;
  //  open ogg file with decoder
  if (m_dll.ov_open(file, &vf, NULL, 0)!=0)
    return 0;

  int iStreams=m_dll.ov_streams(&vf);

  m_dll.ov_clear(&vf);

  return iStreams;
#endif
  return 0;
}

