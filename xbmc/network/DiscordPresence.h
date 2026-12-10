/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once
#include <string>

// Sends the launched game's title ID to an xbdStats compatible server (UDP, JSON: {"id":"4D530064"}).
class CDiscordPresence
{
public:
  // Called from CUtil::RunXBE. pData != NULL means a system launch (e.g. updater): ignored.
  static void OnLaunchXBE(const std::string& strXbePath, bool bSystemLaunch);
  // Sends the idle/dashboard title ID (call at startup if services.discordclear is on).
  static void SendIdle();

private:
  static bool Send(const std::string& strTitleId);
};
