/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "ProgramGUIInfo.h"

#include "FileItem.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "guilib/guiinfo/GUIInfo.h"
#include "guilib/guiinfo/GUIInfoLabels.h"
#include "programs/ProgramInfoTag.h"
#include "settings/AdvancedSettings.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

using namespace KODI::GUILIB::GUIINFO;

bool CProgramGUIInfo::GetLabel(std::string& value, const CFileItem *item, int contextWindow, const CGUIInfo &info, std::string *fallback) const
{
  const CProgramInfoTag* tag = item ? item->GetProgramInfoTag() : NULL;
  if (!tag)
    return false;

  switch (info.m_info)
  {
    case LISTITEM_TITLE:
      value = tag->m_strTitle;
      return true;
    case LISTITEM_PLOT:
      value = tag->m_strPlot;
      return true;
    case LISTITEM_GENRE:
      value = StringUtils::Join(tag->m_genre, CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_programItemSeparator);
      return true;
    case LISTITEM_DEVELOPER:
      value = StringUtils::Join(tag->m_developer, CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_programItemSeparator);
      return true;
    case LISTITEM_PUBLISHER:
      value = StringUtils::Join(tag->m_publisher, CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_programItemSeparator);
      return true;
    case LISTITEM_GENERALFEATURE:
      value = StringUtils::Join(tag->m_generalFeature, CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_programItemSeparator);
      return true;
    case LISTITEM_ONLINEFEATURE:
      value = StringUtils::Join(tag->m_onlineFeature, CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_programItemSeparator);
      return true;
    case LISTITEM_PLATFORM:
      value = StringUtils::Join(tag->m_platform, CServiceBroker::GetSettingsComponent()->GetAdvancedSettings()->m_programItemSeparator);
      return true;
    case LISTITEM_YEAR:
      if (!tag->HasYear())
        return false;
      value = std::to_string(tag->GetYear());
      return true;
    case LISTITEM_PREMIERED:
      if (!tag->HasReleaseDate())
        return false;
      value = tag->GetReleaseDate().GetAsLocalizedDate();
      return true;
    case LISTITEM_PLAYCOUNT:
      if (tag->m_playCount <= 0)
        return false;
      value = std::to_string(tag->m_playCount);
      return true;
    case LISTITEM_LASTPLAYED:
      if (!tag->m_lastPlayed.IsValid())
        return false;
      value = tag->m_lastPlayed.GetAsLocalizedDate();
      return true;
    case LISTITEM_DATE_ADDED:
      if (!tag->m_dateAdded.IsValid())
        return false;
      value = tag->m_dateAdded.GetAsLocalizedDate();
      return true;
    case LISTITEM_RATING:
    case LISTITEM_RATING_AND_VOTES:
      if (tag->m_rating <= 0.f || !info.GetData3().empty())
        return false;
      value = StringUtils::FormatNumber(tag->m_rating);
      return true;
    case LISTITEM_MPAA:
      value = tag->m_strESRB;
      return true;
    case LISTITEM_TRAILER:
      value = tag->m_strTrailer;
      return true;
    case LISTITEM_DBTYPE:
      value = tag->m_type;
      return true;
    case LISTITEM_DBID:
      if (tag->m_iDbId < 0)
        return false;
      value = std::to_string(tag->m_iDbId);
      return true;
    case LISTITEM_FILENAME:
    case LISTITEM_FILE_EXTENSION:
      if (item->IsProgramDb())
        value = URIUtils::GetFileName(tag->m_strFileNameAndPath);
      else
        value = URIUtils::GetFileName(item->GetPath());

      if (info.m_info == LISTITEM_FILE_EXTENSION)
      {
        std::string strExtension = URIUtils::GetExtension(value);
        value = StringUtils::TrimLeft(strExtension, ".");
      }
      return true;
    case LISTITEM_FILENAME_AND_PATH:
      if (item->IsVideoDb())
        value = tag->m_strFileNameAndPath;
      else
        value = item->GetPath();
      return true;
  }

  return false;
}
