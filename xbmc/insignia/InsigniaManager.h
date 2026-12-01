/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "threads/CriticalSection.h"
#include "utils/InfoLoader.h"

#include <string>
#include <vector>

#define INSIGNIA_LABEL_GAMES_SUPPORTED  10
#define INSIGNIA_LABEL_REGISTERED_USERS 11
#define INSIGNIA_LABEL_ONLINE_USERS     12

struct game_info
{
  std::string code;
  std::string name;
  std::string serial;
  std::string url;
  std::string thumbnail;
  int last_active_sessions;
  int last_active_users;
  int active_users;
  int active_sessions;
  int online_users;
  bool has_live_aware_feature;
  bool has_matchmaking_feature;
  bool has_leaderboards_feature;
  bool has_user_generated_content_feature;
};

class CInsigniaInfo
{
public:
  std::vector<game_info> m_games;

  void Reset()
  {
    m_games.clear();
    lastUpdateTime.clear();
    games_supported.clear();
    registered_users.clear();
    users_online_now.clear();
  };

  std::string lastUpdateTime;
  std::string games_supported;
  std::string registered_users;
  std::string users_online_now;
};

class CInsigniaManager : public CInfoLoader
{
public:
  CInsigniaManager(void);
  std::string GetInfo(int info);

  CInsigniaInfo GetSnapshot() const;
  bool IsFetched();
  void Reset();

protected:
  virtual CJob *GetJob() const;
  virtual std::string TranslateInfo(int info) const;
  virtual void OnJobComplete(unsigned int jobID, bool success, CJob *job);

private:
  mutable CCriticalSection m_lock;
  CInsigniaInfo m_info;
};
