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
#include "filesystem/SpecialProtocol.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "system.h"
#include "utils/JSONVariantWriter.h"
#include "utils/StringUtils.h"
#include "utils/Variant.h"
#include "utils/log.h"

static const char* IDLE_TITLE_ID = "FFFFFFFF"; // not a retail game; server shows idle/unknown

void CDiscordPresence::OnLaunchXBE(const std::string& strXbePath, bool bSystemLaunch)
{
  boost::shared_ptr<CSettings> settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (bSystemLaunch || !settings->GetBool(CSettings::SETTING_SERVICES_DISCORD))
    return;

  // GetXbeID reads the title ID from the XBE certificate.
  const unsigned int titleId =
      CUtil::GetXbeID(CSpecialProtocol::TranslatePath(strXbePath));
  if (titleId == 0)
    return;

  Send(StringUtils::Format("%08X", titleId));
}

void CDiscordPresence::SendIdle()
{
  boost::shared_ptr<CSettings> settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (settings->GetBool(CSettings::SETTING_SERVICES_DISCORD) &&
      settings->GetBool(CSettings::SETTING_SERVICES_DISCORD_CLEAR))
    Send(IDLE_TITLE_ID);
}

bool CDiscordPresence::Send(const std::string& strTitleId)
{
  boost::shared_ptr<CSettings> settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  const std::string server = settings->GetString(CSettings::SETTING_SERVICES_DISCORD_SERVER);
  const int port = settings->GetInt(CSettings::SETTING_SERVICES_DISCORD_PORT);
  if (server.empty() || port <= 0 || port > 65535)
    return false;

  CVariant payload(CVariant::VariantTypeObject);
  payload["id"] = strTitleId;
  const std::string json = CJSONVariantWriter::Write(payload, true);

  SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == INVALID_SOCKET)
    return false;

  sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<unsigned short>(port));
  addr.sin_addr.s_addr = inet_addr(server.c_str());
  if (addr.sin_addr.s_addr == INADDR_NONE)
  {
    closesocket(s);
    return false;
  }

  const int sent = sendto(s, json.c_str(), static_cast<int>(json.size()), 0,
                          reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
  closesocket(s);
  CLog::Log(LOGINFO, "DiscordPresence: sent %s to %s:%d (%d)", json.c_str(), server.c_str(), port, sent);
  return sent > 0;
}
