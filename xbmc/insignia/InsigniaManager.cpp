/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "InsigniaManager.h"

#include "GUIUserMessages.h"
#include "InsigniaJob.h"
#include "ServiceBroker.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIMessage.h"
#include "guilib/GUIWindowManager.h"
#include "threads/SingleLock.h"

CInsigniaManager::CInsigniaManager(void) : CInfoLoader(30 * 60 * 1000) // 30 minutes
{
}

CInsigniaInfo CInsigniaManager::GetSnapshot() const
{
  CSingleLock lock(m_lock);
  return m_info;
}

std::string CInsigniaManager::GetInfo(int info)
{
  CSingleLock lock(m_lock);
  return CInfoLoader::GetInfo(info);
}

std::string CInsigniaManager::TranslateInfo(int info) const
{
  if (info == INSIGNIA_LABEL_GAMES_SUPPORTED) return m_info.games_supported;
  else if (info == INSIGNIA_LABEL_REGISTERED_USERS) return m_info.registered_users;
  else if (info == INSIGNIA_LABEL_ONLINE_USERS) return m_info.users_online_now;
  return "";
}

void CInsigniaManager::Reset()
{
  CSingleLock lock(m_lock);
  m_info.Reset();
  Refresh();
}

bool CInsigniaManager::IsFetched()
{
  // call GetInfo() to make sure that we actually start up
  CSingleLock lock(m_lock);
  CInfoLoader::GetInfo(0);
  return !m_info.lastUpdateTime.empty();
}

CJob *CInsigniaManager::GetJob() const
{
  return new CInsigniaJob();
}

void CInsigniaManager::OnJobComplete(unsigned int jobID, bool success, CJob *job)
{
  {
    CSingleLock lock(m_lock);
    if (success)
      m_info = static_cast<CInsigniaJob*>(job)->GetInfo();
    CInfoLoader::OnJobComplete(jobID, success, job);
  }

  if (success && CServiceBroker::GetGUI())
  {
    CGUIMessage message(GUI_MSG_NOTIFY_ALL, 0, 0, GUI_MSG_INSIGNIA_FETCHED);
    CServiceBroker::GetGUI()->GetWindowManager().SendThreadMessage(message);
  }
}
