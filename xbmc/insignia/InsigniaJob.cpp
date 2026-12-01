/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "InsigniaJob.h"

#include "ServiceBroker.h"
#include "XBDateTime.h"
#include "filesystem/CurlFile.h"
#include "network/Network.h"
#include "utils/JSONVariantParser.h"
#include "utils/StringUtils.h"
#include "utils/log.h"

#include <algorithm>

namespace
{
const std::string INSIGNIA_API = "https://insignia.live/api/v2/titles";
}

static bool MakeRequest(const std::string& strURL, std::string& strResponse)
{
  XFILE::CCurlFile httpUtil;
  bool result = httpUtil.Get(strURL, strResponse);
  httpUtil.Close();
  if (!result)
    CLog::Log(LOGWARNING, "Querying insignia data from %s failed", strURL.c_str());
  return result;
}

bool CInsigniaJob::DoWork()
{
  // wait for the network
  if (!CServiceBroker::GetNetwork().IsAvailable())
    return false;

  std::string strResponse;
  if (!MakeRequest(INSIGNIA_API + "?sort=active_user_count", strResponse))
    return false;

  const CVariant titles = CJSONVariantParser::Parse(strResponse);
  if (!titles.isArray())
    return false;

  unsigned int activeUserCount = 0;
  std::vector<game_info> games;
  for (unsigned int i = 0; i < titles.size() && i < 11; ++i)
  {
    const CVariant& title = titles[i];
    if (!title["hex_id"].isString() || !title["name"].isString() ||
        !title["active_user_count"].isInteger())
      continue;

    const std::string hexId = StringUtils::ToUpper(title["hex_id"].asString());
    if (hexId != "FFFE07D1")
    {
      game_info game = game_info();
      game.code = hexId;
      game.name = title["name"].asString();
      game.serial = StringUtils::ToUpper(title["id"].asString());
      game.active_users = title["active_user_count"].asInteger();
      games.push_back(game);

      activeUserCount += game.active_users;
    }
  }

  for (std::vector<game_info>::iterator it = games.begin(); it != games.end(); ++it)
  {
    game_info& game = *it;
    strResponse.clear();
    if (!MakeRequest(INSIGNIA_API + "/" + game.code, strResponse))
      continue;

    const CVariant details = CJSONVariantParser::Parse(strResponse);
    if (!details.isObject())
      continue;

    game.thumbnail = details["icon_url"].asString();
    game.online_users = details["online_count"].asInteger();
    game.active_sessions = details["match_sessions_count"].asInteger();
    const CVariant& features = details["features"];
    if (!features.isArray())
      continue;

    for (CVariant::const_iterator_array feature = features.begin_array(); feature != features.end_array(); ++feature)
    {
      const std::string name = feature->asString();
      if (StringUtils::EqualsNoCase(name, "Live Aware"))
        game.has_live_aware_feature = true;
      else if (StringUtils::EqualsNoCase(name, "Matchmaking"))
        game.has_matchmaking_feature = true;
      else if (StringUtils::EqualsNoCase(name, "Leaderboards") || StringUtils::EqualsNoCase(name, "Stats"))
        game.has_leaderboards_feature = true;
      else if (StringUtils::EqualsNoCase(name, "User Generated Content"))
        game.has_user_generated_content_feature = true;
    }
  }

  m_info.m_games.swap(games);
  m_info.games_supported = StringUtils::Format("%u", titles.size());
  m_info.registered_users = "N/A";
  m_info.users_online_now = StringUtils::Format("%u", activeUserCount);
  m_info.lastUpdateTime = CDateTime::GetCurrentDateTime().GetAsLocalizedDateTime(false, false);

  return true;
}

const CInsigniaInfo &CInsigniaJob::GetInfo() const
{
  return m_info;
}
