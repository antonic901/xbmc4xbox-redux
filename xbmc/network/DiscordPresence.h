/*
 *  Copyright (C) 2023-2026 Team Xodi
 *  This file is part of Xodi - https://xodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <string>

/*!
 \brief Report Xbox activity for Discord Rich Presence.

 Sends the title ID of the game being launched or an idle title ID for the
 dashboard to the configured server over UDP.
 */
class CDiscordPresence
{
public:
  /*! \brief Report a game launch from CUtil::RunXBE.

   Reads the title ID from the XBE certificate when Discord Rich Presence is
   enabled. Skips titles with a missing or zero ID.

   \param strXbePath path to the Xbox executable being launched.
   */
  static void OnLaunchXBE(const std::string& strXbePath);

  /*! \brief Report the dashboard as idle at startup.

   Sends the idle title ID (FFFFFFFF) when Discord Rich Presence is enabled.
   If the dashboard option is enabled, sends the dashboard message
   instead.
   */
  static void SendIdle();

  /*! \brief Report the console as idle on system shutdown.

   Sends the plain idle title ID (FFFFFFFF) when Discord Rich Presence
   is enabled, regardless of the dashboard option.
   */
  static void SendClear();

private:
  /*! \brief Send a title ID as JSON to the configured server over UDP.

   \param strTitleId title ID formatted as eight uppercase hexadecimal digits.
   \return true if sendto reports a positive byte count, false otherwise.
           A successful send does not confirm delivery.
   */
  static bool Send(const std::string& strTitleId);

  /*! \brief Send a ready-made JSON payload to the configured server over UDP.

   Does nothing and returns true when Discord Rich Presence is disabled.

   \param strJson complete JSON object to send.
   \return true if sendto reports a positive byte count, false otherwise.
           A successful send does not confirm delivery.
   */
  static bool SendJson(const std::string& strJson);
};
