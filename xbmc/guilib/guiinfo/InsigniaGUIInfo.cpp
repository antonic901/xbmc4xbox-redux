/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "guilib/guiinfo/InsigniaGUIInfo.h"

#include "ServiceBroker.h"
#include "guilib/guiinfo/GUIInfo.h"
#include "guilib/guiinfo/GUIInfoLabels.h"
#include "insignia/InsigniaManager.h"

using namespace KODI::GUILIB::GUIINFO;

bool CInsigniaGUIInfo::InitCurrentItem(CFileItem *item)
{
  return false;
}

bool CInsigniaGUIInfo::GetLabel(std::string& value, const CFileItem *item, int contextWindow, const CGUIInfo &info, std::string *fallback) const
{
  switch (info.m_info)
  {
    case INSIGNIA_GAMES_SUPPORTED:
      value = CServiceBroker::GetInsigniaManager().GetInfo(INSIGNIA_LABEL_GAMES_SUPPORTED);
      return true;
    case INSIGNIA_REGISTERED_USERS:
      value = CServiceBroker::GetInsigniaManager().GetInfo(INSIGNIA_LABEL_REGISTERED_USERS);
      return true;
    case INSIGNIA_ONLINE_USERS:
      value = CServiceBroker::GetInsigniaManager().GetInfo(INSIGNIA_LABEL_ONLINE_USERS);
      return true;
  }

  return false;
}

bool CInsigniaGUIInfo::GetInt(int& value, const CGUIListItem *gitem, int contextWindow, const CGUIInfo &info) const
{
  return false;
}

bool CInsigniaGUIInfo::GetBool(bool& value, const CGUIListItem *gitem, int contextWindow, const CGUIInfo &info) const
{
  if (info.m_info != INSIGNIA_IS_FETCHED)
    return false;

  value = CServiceBroker::GetInsigniaManager().IsFetched();
  return true;
}
