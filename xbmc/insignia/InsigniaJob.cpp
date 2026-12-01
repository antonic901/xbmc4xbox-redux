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

#define INSIGNIA_API "https://insignia-notify-job-app.fly.dev/api/"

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
  std::string strURL = StringUtils::Format("%sgames", INSIGNIA_API);
  if (!MakeRequest(strURL, strResponse))
    return false;

  CVariant body = CJSONVariantParser::Parse(strResponse);
  if (!body.isMember("games") || !body["games"].isArray())
    return false;

  const CVariant &value = body["games"];
  for (CVariant::const_iterator_array it = value.begin_array(); it != value.end_array(); it++)
  {
    const CVariant &val = *it;
    game_info game = game_info();
    if (val.isMember("code") && val["code"].isString())
      game.code = val["code"].asString();

    if (val.isMember("name") && val["name"].isString())
      game.name = val["name"].asString();

    if (val.isMember("serial") && val["serial"].isString())
      game.serial = val["serial"].asString();

    if (val.isMember("url") && val["url"].isString())
      game.url = val["url"].asString();

    if (val.isMember("last_active_sessions") && val["last_active_sessions"].isInteger())
      game.last_active_sessions = val["last_active_sessions"].asInteger();

    if (val.isMember("last_active_users") && val["last_active_users"].isInteger())
      game.last_active_users = val["last_active_users"].asInteger();

    if (val.isMember("active_users") && val["active_users"].isInteger())
      game.active_users = val["active_users"].asInteger();

    if (val.isMember("active_sessions") && val["active_sessions"].isInteger())
      game.active_sessions = val["active_sessions"].asInteger();

    if (val.isMember("thumbnail") && val["thumbnail"].isString())
      game.thumbnail = val["thumbnail"].asString();

    if (val.isMember("online_users") && val["online_users"].isInteger())
      game.online_users = val["online_users"].asInteger();

    if (val.isMember("has_live_aware_feature") && val["has_live_aware_feature"].isBoolean())
      game.has_live_aware_feature = val["has_live_aware_feature"].asBoolean();

    if (val.isMember("has_matchmaking_feature") && val["has_matchmaking_feature"].isBoolean())
      game.has_matchmaking_feature = val["has_matchmaking_feature"].asBoolean();

    if (val.isMember("has_leaderboards_feature") && val["has_leaderboards_feature"].isBoolean())
      game.has_leaderboards_feature = val["has_leaderboards_feature"].asBoolean();

    if (val.isMember("has_user_generated_content_feature") && val["has_user_generated_content_feature"].isBoolean())
      game.has_user_generated_content_feature = val["has_user_generated_content_feature"].asBoolean();

    m_info.m_games.push_back(game);
  }

  strURL = StringUtils::Format("%sstats", INSIGNIA_API);
  if (!MakeRequest(strURL, strResponse))
    return false;

  body = CJSONVariantParser::Parse(strResponse);
  if (!body.isMember("stats") || !body["stats"].isObject())
    return false;

  const CVariant &obj = body["stats"];
  if (obj.isMember("games_supported") && obj["games_supported"].isString())
    m_info.games_supported = obj["games_supported"].asString();

  if (obj.isMember("registered_users") && obj["registered_users"].isString())
    m_info.registered_users = obj["registered_users"].asString();

  if (obj.isMember("users_online_now") && obj["users_online_now"].isString())
    m_info.users_online_now = obj["users_online_now"].asString();

  CDateTime time = CDateTime::GetCurrentDateTime();
  m_info.lastUpdateTime = time.GetAsLocalizedDateTime(false, false);

  return true;
}

const CInsigniaInfo &CInsigniaJob::GetInfo() const
{
  return m_info;
}
