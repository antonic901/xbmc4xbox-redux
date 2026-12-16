/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "DiscordPresence.h"

#include "ServiceBroker.h"
#include "Util.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"
#include "utils/log.h"

static const char* IDLE_TITLE_ID = "FFFFFFFF"; // not a retail game; server shows idle/unknown

void CDiscordPresence::OnLaunchXBE(const std::string& strXbePath)
{
  const unsigned int titleId = CUtil::GetXbeID(strXbePath);
  if (titleId > 0)
    Send(StringUtils::Format("%08X", titleId));
}

void CDiscordPresence::SendIdle()
{
  Send(IDLE_TITLE_ID);
}

bool CDiscordPresence::Send(const std::string& strTitleId)
{
  boost::shared_ptr<CSettings> settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (!settings->GetBool(CSettings::SETTING_SERVICES_DISCORD))
    return true;

  const std::string server = settings->GetString(CSettings::SETTING_SERVICES_DISCORD_SERVER);
  const int port = settings->GetInt(CSettings::SETTING_SERVICES_DISCORD_PORT);

  SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == INVALID_SOCKET)
    return false;

  bool result = false;
  sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<unsigned short>(port));
  addr.sin_addr.s_addr = inet_addr(server.c_str());
  if (addr.sin_addr.s_addr != INADDR_NONE)
  {
    std::string json;
    if (settings->GetBool(CSettings::SETTING_SERVICES_DISCORD_IDENTIFIER))
      json = StringUtils::Format("{\"xbox\": true, \"id\": \"%s\"}", strTitleId.c_str());
    else
      json = StringUtils::Format("{\"id\":\"%s\"}", strTitleId.c_str());

    int status = sendto(s, json.c_str(), static_cast<int>(json.size()), 0, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) > 0;
    if (status > 0)
    {
      result = true;
      CLog::Log(LOGINFO, "DiscordPresence: sent %s to %s:%i (%i)", json.c_str(), server.c_str(), port, status);
    }
    else
      CLog::Log(LOGERROR, "DiscordPresence: sent %s to %s:%i failed (%i)", json.c_str(), server.c_str(), port, status);
  }

  closesocket(s);
  return result;
}
